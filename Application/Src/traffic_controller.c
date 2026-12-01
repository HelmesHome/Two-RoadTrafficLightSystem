#include "traffic_internal.h"
#include "uart_log.h"
#include <stddef.h>
#include <string.h>

TrafficControllerConfig TrafficController_DefaultConfig(void) {
    TrafficControllerConfig config={0};
    config.timing=(TrafficTiming){5,3,2};
    config.sensor_address=0x38;config.display_address=0x21;
    config.sensor_timeout_ms=3;config.display_timeout_ms=2;config.display_retry_ms=500;
    config.debounce_samples=3;config.hold_samples=101;config.repeat_samples=51;
    config.active_low=true;config.repeat_enabled=true;config.poll_ms=10;
    return config;
}
static bool valid_config(const TrafficControllerConfig *c) {
    if(!c || !c->clock.now_ms || !c->init_delay.wait_ms || !c->bus.write || !c->bus.read || !c->output.write)return false;
    if(!c->scheduler || !c->scheduler->tasks || !c->scheduler->capacity || !c->scheduler->critical.enter || !c->scheduler->critical.exit)return false;
    if(c->poll_ms!=10 || !c->debounce_samples || (c->repeat_enabled && (!c->hold_samples || !c->repeat_samples)))return false;
    if(c->sensor_address>127 || c->display_address>127 || c->display_retry_ms>INT32_MAX)return false;
    if(c->timing.red<1 || c->timing.red>99 || c->timing.green<1 || c->timing.green>99 || c->timing.amber<1 || c->timing.amber>99 || c->timing.red!=c->timing.green+c->timing.amber)return false;
    for(unsigned i=0;i<4;i++)if(!c->inputs[i].read)return false;
    return true;
}
void tc_clear_buttons(TrafficController *self) {
    for(unsigned i=0;i<4;i++)Button_BlockUntilRelease(&self->buttons[i]);
}
void tc_row(TrafficController *self,uint8_t row,const char *text) { (void)LCD1602_SetRow(&self->display,row,text); }
void tc_set_pair(TrafficController *self,Traffic_Pair_State state) {
    if(self->faulted)state=TL_PAIR_ALL_RED;
    switch(state) {
        case TL_PAIR_RED_GREEN: (void)TrafficPair_SetPair(&self->traffic,3,2);break;
        case TL_PAIR_RED_AMBER: (void)TrafficPair_SetPair(&self->traffic,3,1);break;
        case TL_PAIR_GREEN_RED:
        case TL_PAIR_TUNE_GREEN_ON: (void)TrafficPair_SetPair(&self->traffic,2,3);break;
        case TL_PAIR_AMBER_RED: (void)TrafficPair_SetPair(&self->traffic,1,3);break;
        case TL_PAIR_ALL_AMBER: (void)TrafficPair_SetPair(&self->traffic,1,1);break;
        case TL_PAIR_TUNE_GREEN_OFF: (void)TrafficPair_SetPair(&self->traffic,0,3);break;
        case TL_PAIR_OFF: (void)TrafficPair_SetPair(&self->traffic,0,0);break;
        default: (void)TrafficPair_SetPair(&self->traffic,3,3);break;
    }
    /* A borrowed output callback may attempt prohibited reentry and latch a
     * fault before the native SetPair commits its cached command. Reassert the
     * fail-safe after that callback returns; never leave a stale green cache. */
    if(self->faulted && (self->traffic.road1!=3 || self->traffic.road2!=3))
        (void)TrafficPair_SetPair(&self->traffic,3,3);
}
void tc_fail(TrafficController *self) {
    self->faulted=true;
    if(self->fetch_task)(void)Scheduler_DeleteTask(self->scheduler,self->fetch_task);
    self->fetch_task=0;DHT20_Cancel(&self->sensor);
    tc_set_pair(self,TL_PAIR_ALL_RED);
}
TrafficControllerResult TrafficController_Init(TrafficController *self,const TrafficControllerConfig *config) {
    if(!self || !valid_config(config))return TC_INVALID;
    if(self->initialized || self->updating || self->mode_fsm.current)return TC_ALREADY_INITIALIZED;
    /* Validation above covers every native Configure/Init precondition. No
     * large temporary controller copy, and no I/O before validation succeeds. */
    memset(self,0,sizeof *self);
    self->updating=true; /* Lifecycle busy: reject Init from dependency callbacks. */
    self->clock=config->clock;self->scheduler=config->scheduler;self->timing=config->timing;
    self->manual.state=MAN_RED_GREEN;self->night.blink_on=1;
    self->tuning.draft_red=config->timing.red;self->tuning.draft_green=config->timing.green;
    self->tuning.draft_amber=config->timing.amber;self->tuning.edit_val=config->timing.red;
    self->tuning.led_toggle=1;self->tuning.err_return_mode=5;
    memcpy(self->tuning.err_reason,"ERR: R != G + A",16);
    for(unsigned i=0;i<TC_TIMER_COUNT;i++)SoftwareTimer_Init(&self->timers[i]);
    for(unsigned i=0;i<4;i++) {
        ButtonConfig button={config->inputs[i],config->hold_samples,config->repeat_samples,config->debounce_samples,config->active_low,config->repeat_enabled};
        (void)Button_Init(&self->buttons[i],&button);
    }
    (void)TrafficPair_Configure(&self->traffic,config->output);
    tc_set_pair(self,TL_PAIR_ALL_RED);
    (void)LCD1602_Configure(&self->display,config->bus,config->clock,config->display_address,config->display_timeout_ms,config->display_retry_ms);
    (void)DHT20_Configure(&self->sensor,config->bus,config->sensor_address,config->sensor_timeout_ms);
    self->display_init_result=LCD1602_Initialize(&self->display,config->init_delay);
    IOResult clear=LCD1602_Clear(&self->display,config->init_delay);
    if(self->display_init_result==IO_OK)self->display_init_result=clear;
    self->sensor_init_result=DHT20_Initialize(&self->sensor,config->init_delay);
    if(self->sensor_init_result==DHT20_INIT_INCOMPLETE)uart_log("[DHT20] Calibration reset incomplete\r\n");
    else if(self->sensor_init_result!=DHT20_OK)uart_log("[DHT20] Init probe failed\r\n");
    else if((self->sensor.startup_status&0x18)!=0x18)uart_log("[DHT20] Calibration reset done (status=0x%02X)\r\n",self->sensor.startup_status);
    else uart_log("[DHT20] Ready (status=0x%02X)\r\n",self->sensor.startup_status);
    tc_modes_init(self);tc_present_update_environment(self);
    self->updating=false;
    if(self->faulted) { tc_fail(self);return TC_FAULT; }
    self->initialized=true;return TC_OK;
}
const TrafficTiming *TrafficController_GetTiming(const TrafficController *self) { return self && self->initialized?&self->timing:NULL; }
TrafficControllerResult TrafficController_Update(TrafficController *self) {
    if(!self || !self->initialized)return TC_NOT_INITIALIZED;
    if(self->faulted)return TC_FAULT;
    if(self->updating || self->mode_fsm.updating || self->mode_fsm.transitioning) { tc_fail(self);return TC_FAULT; }
    self->updating=true;
    uint32_t now=tc_now(self);
    if(self->faulted) { self->updating=false;tc_fail(self);return TC_FAULT; }
    for(unsigned i=0;i<TC_TIMER_COUNT;i++)SoftwareTimer_Update(&self->timers[i],now);
    for(unsigned i=0;i<4 && !self->faulted;i++)Button_Update(&self->buttons[i]);
    if(!self->faulted)tc_modes_run(self);
    if(!self->faulted) {
        uint8_t mode=TrafficController_GetMode(self);
        if(!((mode>=3 && mode<=5) && tc_tuning_is_error_wait(self)))tc_present_update_environment(self);
        (void)LCD1602_Service(&self->display);
    }
    self->updating=false;return self->faulted?TC_FAULT:TC_OK;
}
void TrafficController_Task(void *context) { (void)TrafficController_Update(context); }
static bool lifecycle_busy(const TrafficController *self) {
    return self->updating || self->mode_fsm.updating || self->mode_fsm.transitioning || self->scheduler->dispatching;
}
static void resume_outputs(TrafficController *self) {
    uint8_t mode=TrafficController_GetMode(self);
    Traffic_Pair_State pair=TL_PAIR_ALL_RED;
    if(mode==1 || mode==2) {
        unsigned phase=mode==1?(unsigned)self->automatic.state:(unsigned)self->manual.state;
        static const Traffic_Pair_State phases[]={TL_PAIR_ALL_RED,TL_PAIR_RED_GREEN,TL_PAIR_RED_AMBER,TL_PAIR_GREEN_RED,TL_PAIR_AMBER_RED};
        if(phase>=1 && phase<=4)pair=phases[phase];
    } else if(mode>=3 && mode<=5 && self->tuning.substate!=TUNE_STATE_ERROR_WAIT) {
        if(mode==3)pair=self->tuning.led_toggle?TL_PAIR_ALL_RED:TL_PAIR_OFF;
        else if(mode==4)pair=self->tuning.led_toggle?TL_PAIR_ALL_AMBER:TL_PAIR_OFF;
        else pair=self->tuning.led_toggle?TL_PAIR_TUNE_GREEN_ON:TL_PAIR_TUNE_GREEN_OFF;
    } else if(mode==6 && self->night.submode==NIGHT_SUB_BLINK_AMBER) {
        pair=self->night.blink_on?TL_PAIR_ALL_AMBER:TL_PAIR_OFF;
    }
    tc_set_pair(self,pair);
}
TrafficControllerResult TrafficController_Start(TrafficController *self) {
    if(!self || !self->initialized)return TC_NOT_INITIALIZED;
    if(self->faulted)return TC_FAULT;
    if(lifecycle_busy(self))return TC_BUSY;
    if(self->started)return TC_ALREADY_STARTED;
    self->updating=true;
    self->app_task=Scheduler_AddTask(self->scheduler,TrafficController_Task,self,0,1);
    if(self->app_task)self->trigger_task=Scheduler_AddTask(self->scheduler,TrafficController_SensorTrigger,self,5,400);
    if(!self->app_task || !self->trigger_task) {
        if(self->app_task)(void)Scheduler_DeleteTask(self->scheduler,self->app_task);
        self->app_task=self->trigger_task=0;tc_set_pair(self,TL_PAIR_ALL_RED);
        uart_log("[SCH] Essential app registration failed\r\n");
        self->updating=false;return self->faulted?TC_FAULT:TC_TASK_FAILURE;
    }
    self->started=true;resume_outputs(self);self->updating=false;
    if(self->faulted) { (void)TrafficController_Stop(self);return TC_FAULT; }
    return TC_OK;
}
TrafficControllerResult TrafficController_Stop(TrafficController *self) {
    if(!self || !self->initialized)return TC_NOT_INITIALIZED;
    if(lifecycle_busy(self))return TC_BUSY;
    self->updating=true;
    if(self->app_task)(void)Scheduler_DeleteTask(self->scheduler,self->app_task);
    if(self->trigger_task)(void)Scheduler_DeleteTask(self->scheduler,self->trigger_task);
    if(self->fetch_task)(void)Scheduler_DeleteTask(self->scheduler,self->fetch_task);
    self->app_task=self->trigger_task=self->fetch_task=0;self->started=false;
    DHT20_Cancel(&self->sensor);tc_set_pair(self,TL_PAIR_ALL_RED);
    self->updating=false;return TC_OK;
}
static void report_sensor_error(TrafficController *self,const char *reason) {
    if(self->sensor.measurement.error_count==2)uart_log("[DHT20] Sensor stale (%s)\r\n",reason);
}
static void sensor_trigger(TrafficController *self) {
    DHT20Result result=DHT20_Trigger(&self->sensor);
    if(self->faulted) { DHT20_Cancel(&self->sensor);return; }
    if(result==DHT20_ALREADY_PENDING)return;
    if(result!=DHT20_OK) { report_sensor_error(self,result==DHT20_BUS_BUSY?"bus busy":"I2C TX fail");return; }
    self->fetch_task=Scheduler_AddTask(self->scheduler,TrafficController_SensorFetch,self,10,0);
    if(!self->fetch_task) {
        DHT20_Cancel(&self->sensor);DHT20_RecordFailure(&self->sensor);
        report_sensor_error(self,"fetch registration failed");uart_log("[DHT20] Fetch registration failed\r\n");
    }
}
static void sensor_fetch(TrafficController *self) {
    self->fetch_task=0;DHT20Result result=DHT20_Fetch(&self->sensor);
    if(result==DHT20_NO_PENDING)return;
    if(result!=DHT20_OK) {
        const char *reason=result==DHT20_BAD_STATUS?"busy/uncalibrated":result==DHT20_BAD_CRC?"CRC mismatch":result==DHT20_BUS_BUSY?"bus busy":"I2C RX fail";
        report_sensor_error(self,reason);return;
    }
    const DHT20Measurement *data=DHT20_Latest(&self->sensor);
    int32_t t10=(int32_t)(data->Temperature*10.0f+(data->Temperature>=0?0.5f:-0.5f));
    int32_t h10=(int32_t)(data->Humidity*10.0f+0.5f),absolute=t10<0?-t10:t10;
    uart_log("[DHT20] T=%s%ld.%ldC H=%ld.%ld%%\r\n",t10<0?"-":"",(long)(absolute/10),(long)(absolute%10),(long)(h10/10),(long)(h10%10));
}

static void sensor_callback(TrafficController *self,bool fetch) {
    if(!self || !self->started || self->faulted)return;
    if(self->updating || self->mode_fsm.updating || self->mode_fsm.transitioning) { tc_fail(self);return; }
    self->updating=true;
    if(fetch)sensor_fetch(self);else sensor_trigger(self);
    self->updating=false;
}
void TrafficController_SensorTrigger(void *context) { sensor_callback(context,false); }
void TrafficController_SensorFetch(void *context) { sensor_callback(context,true); }
