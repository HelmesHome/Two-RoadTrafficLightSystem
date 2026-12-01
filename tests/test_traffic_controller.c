#include "traffic_controller.h"
#include "device/mock_device_bus.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
void uart_log(const char *format,...) { (void)format; }
typedef struct { MockDeviceBus bus;bool levels[4];unsigned outputs;uint8_t first,second;TrafficController *reenter;bool nested_transition,attempted; } Board;
static bool input_level(void *context) { return *(bool *)context; }
static void output_pair(void *context,uint8_t first,uint8_t second) {
    Board *b=context;assert(!(first==2 && second==2));b->outputs++;b->first=first;b->second=second;
    if(b->reenter && !b->attempted) {
        b->attempted=true;
        if(b->nested_transition)assert(!TrafficController_Transition(b->reenter,3,MODE_ADVANCE));
        else assert(TrafficController_Update(b->reenter)==TC_FAULT);
    }
}
static uintptr_t enter(void *context) { (void)context;return 0; }
static void leave(void *context,uintptr_t previous) { (void)context;assert(previous==0); }
static void noop(void *context) { (void)context; }
static void sample_frame(Board *b,uint32_t humidity,uint32_t temperature) {
    uint8_t *f=b->bus.frame;f[0]=0x18;f[1]=(uint8_t)(humidity>>12);f[2]=(uint8_t)(humidity>>4);
    f[3]=(uint8_t)((humidity<<4)|(temperature>>16));f[4]=(uint8_t)(temperature>>8);f[5]=(uint8_t)temperature;f[6]=DHT20_CRC8(f,6);
}
static TrafficControllerConfig config(Board *b,Scheduler *s,SchedulerTask *slots,uint32_t capacity) {
    *b=(Board){0};b->bus.status=0x18;sample_frame(b,524288,393216);
    assert(Scheduler_Init(s,slots,capacity,(SchedulerCritical){enter,leave,NULL}));
    TrafficControllerConfig c=TrafficController_DefaultConfig();c.bus=mock_bus(&b->bus);
    c.clock=mock_clock(&b->bus);c.init_delay=mock_delays(&b->bus);
    c.scheduler=s;c.output=(TrafficPairOutput){b,output_pair};
    for(unsigned i=0;i<4;i++) { b->levels[i]=true;c.inputs[i]=(DigitalInput){&b->levels[i],input_level}; }
    return c;
}
typedef struct { TrafficController *self;TrafficControllerConfig *config;I2CBus underlying;bool attempted; } InitProbe;
static IOResult init_probe_write(void *context,uint8_t address,const uint8_t *data,uint16_t length,uint32_t timeout) {
    InitProbe *probe=context;
    if(!probe->attempted) { probe->attempted=true;assert(TrafficController_Init(probe->self,probe->config)==TC_ALREADY_INITIALIZED); }
    return probe->underlying.write(probe->underlying.context,address,data,length,timeout);
}
static IOResult init_probe_read(void *context,uint8_t address,uint8_t *data,uint16_t length,uint32_t timeout) {
    InitProbe *probe=context;return probe->underlying.read(probe->underlying.context,address,data,length,timeout);
}
static void ticks(Board *b,Scheduler *s,unsigned count) {
    while(count--) { b->bus.now+=10;Scheduler_UpdateISR(s);assert(Scheduler_Dispatch(s)==SCHEDULER_OK); }
}
static void press(Board *b,Scheduler *s,unsigned button) {
    b->levels[button]=false;ticks(b,s,3);b->levels[button]=true;ticks(b,s,3);
}
int main(void) {
    Board a,b;Scheduler sa,sb;SchedulerTask tasks_a[10],tasks_b[10];
    TrafficController one=TRAFFIC_CONTROLLER_INITIALIZER,two=TRAFFIC_CONTROLLER_INITIALIZER;
    TrafficControllerConfig ca=config(&a,&sa,tasks_a,10),cb=config(&b,&sb,tasks_b,10);
    cb.timing=(TrafficTiming){9,6,3};sample_frame(&b,262144,445644);
    assert(!TrafficController_GetMode(NULL) && !TrafficController_GetTiming(NULL));
    for(unsigned invalid=0;invalid<8;invalid++) {
        TrafficControllerConfig bad=ca;
        switch(invalid) {
            case 0:bad.clock.now_ms=NULL;break;
            case 1:bad.init_delay.wait_ms=NULL;break;
            case 2:bad.bus.read=NULL;break;
            case 3:bad.output.write=NULL;break;
            case 4:bad.scheduler=NULL;break;
            case 5:bad.timing.red=99;break;
            case 6:bad.display_address=128;break;
            default:bad.hold_samples=0;break;
        }
        assert(TrafficController_Init(&one,&bad)==TC_INVALID && !one.initialized && !a.outputs && !a.bus.calls);
    }
    assert(TrafficController_Update(&one)==TC_NOT_INITIALIZED && TrafficController_Start(&one)==TC_NOT_INITIALIZED);
    ca.inputs[0].read=NULL;assert(TrafficController_Init(&one,&ca)==TC_INVALID && !a.outputs);ca.inputs[0].read=input_level;
    assert(TrafficController_Init(&one,&ca)==TC_OK && TrafficController_Init(&two,&cb)==TC_OK);
    assert(a.bus.now==104 && b.bus.now==104 && a.outputs==2 && b.outputs==2);
    assert(one.sensor_init_result==DHT20_OK && one.display_init_result==IO_OK);
    unsigned writes=a.bus.calls;assert(TrafficController_Init(&one,&ca)==TC_ALREADY_INITIALIZED && a.bus.calls==writes);
    assert(one.mode_fsm.current==two.mode_fsm.current && one.mode_fsm.context==&one && two.mode_fsm.context==&two);
    assert(TrafficController_GetMode(&one)==1 && TrafficController_GetMode(&two)==1);
    assert(TrafficController_GetTiming(&one)->red==5 && TrafficController_GetTiming(&two)->red==9);
    assert(TrafficController_Start(&one)==TC_OK && TrafficController_Start(&two)==TC_OK);
    assert(TrafficController_Start(&one)==TC_ALREADY_STARTED && sa.count==2);
    assert(Scheduler_Dispatch(&sa)==SCHEDULER_OK && Scheduler_Dispatch(&sb)==SCHEDULER_OK);
    ticks(&a,&sa,4);assert(!one.sensor.pending && !one.sensor.measurement.valid);
    ticks(&a,&sa,1);assert(one.sensor.pending && one.fetch_task && !one.sensor.measurement.valid);
    ticks(&a,&sa,9);assert(one.sensor.pending && !one.sensor.measurement.valid);
    ticks(&a,&sa,1);assert(!one.sensor.pending && !one.fetch_task);
    ticks(&b,&sb,15);
    assert(one.sensor.measurement.valid && two.sensor.measurement.valid);
    assert(one.sensor.measurement.Humidity==50 && two.sensor.measurement.Humidity==25);
    assert(strcmp(one.display.desired[1],two.display.desired[1]));
    TrafficController untouched=two;unsigned b_calls=b.bus.calls,b_outputs=b.outputs;
    ticks(&a,&sa,285);assert(one.automatic.state==AUTO_RED_AMBER && two.automatic.state==AUTO_RED_GREEN);
    press(&a,&sa,0);assert(TrafficController_GetMode(&one)==2 && one.manual.state==MAN_RED_AMBER);
    press(&a,&sa,1);assert(one.manual.state==MAN_GREEN_RED);
    press(&a,&sa,0);assert(TrafficController_GetMode(&one)==3 && one.tuning.draft_red==5);
    press(&a,&sa,1);assert(one.tuning.edit_val==6 && one.tuning.draft_red==5);
    press(&a,&sa,3);assert(one.tuning.draft_red==6);
    assert(TrafficController_Transition(&one,3,MODE_REENTER) && one.tuning.draft_red==6 && one.tuning.edit_val==6);
    ticks(&a,&sa,3); /* Reentry blocks actions until a released sample. */
    press(&a,&sa,0);press(&a,&sa,0);assert(TrafficController_GetMode(&one)==5);
    press(&a,&sa,3);assert(one.tuning.substate==TUNE_STATE_ERROR_WAIT && a.first==3 && a.second==3);
    assert(strstr(one.display.desired[1],"FIX:"));
    ticks(&a,&sa,1000);assert(one.tuning.substate==TUNE_STATE_SAVED && one.timing.red==6 && one.timing.green==4 && one.timing.amber==2);
    press(&a,&sa,0);assert(TrafficController_GetMode(&one)==6 && a.first==1 && a.second==1);
    press(&a,&sa,1);assert(one.night.submode==NIGHT_SUB_WARN_RED && a.first==3 && a.second==3 && !one.timers[TC_TIMER_NIGHT_BLINK].active);
    press(&a,&sa,1);assert(one.night.submode==NIGHT_SUB_BLINK_AMBER);
    ticks(&a,&sa,50);assert(a.first==0 && a.second==0);
    press(&a,&sa,0);assert(TrafficController_GetMode(&one)==1 && one.automatic.count1==6);
    assert(!memcmp(&two,&untouched,sizeof two) && b.bus.calls==b_calls && b.outputs==b_outputs);
    /* Native fetch registration failure: leave no pending state and recover. */
    if(one.sensor.pending)ticks(&a,&sa,10);
    uint32_t fillers[10];unsigned count=0;
    while(count<10 && (fillers[count]=Scheduler_AddTask(&sa,noop,NULL,1000,0)))count++;
    TrafficController_SensorTrigger(&one);assert(!one.sensor.pending && !one.fetch_task && one.sensor.measurement.error_count==1);
    assert(count && Scheduler_DeleteTask(&sa,fillers[--count]));
    TrafficController_SensorTrigger(&one);assert(one.sensor.pending && one.fetch_task);
    ticks(&a,&sa,10);assert(one.sensor.measurement.valid && !one.sensor.measurement.error_count && !one.fetch_task);
    while(count)assert(Scheduler_DeleteTask(&sa,fillers[--count]));
    TrafficController_SensorTrigger(&one);assert(one.sensor.pending);
    TrafficController_Stop(&one);assert(!one.sensor.pending && !one.fetch_task && sa.count==0 && a.first==3 && a.second==3);
    TrafficController_Stop(&one);assert(sa.count==0);
    assert(TrafficController_Start(&one)==TC_OK);
    assert(!TrafficController_Transition(&one,6,MODE_ADVANCE) && one.faulted && a.first==3 && a.second==3);
    assert(TrafficController_Update(&one)==TC_FAULT);TrafficController_Stop(&one);TrafficController_Stop(&two);
    /* Roll back partial registration; retry on the same initialized lifetime. */
    one=(TrafficController)TRAFFIC_CONTROLLER_INITIALIZER;ca=config(&a,&sa,tasks_a,1);
    assert(TrafficController_Init(&one,&ca)==TC_OK);
    uint32_t existing=Scheduler_AddTask(&sa,noop,NULL,100,0);assert(existing);
    assert(TrafficController_Start(&one)==TC_TASK_FAILURE && sa.count==1);
    assert(Scheduler_DeleteTask(&sa,existing));
    assert(TrafficController_Start(&one)==TC_TASK_FAILURE);
    assert(sa.count==0 && !one.started && !one.app_task && !one.trigger_task && a.first==3 && a.second==3);
    assert(Scheduler_Init(&sa,tasks_a,10,(SchedulerCritical){enter,leave,NULL}));
    assert(TrafficController_Start(&one)==TC_OK);TrafficController_Stop(&one);
    one=(TrafficController)TRAFFIC_CONTROLLER_INITIALIZER;ca=config(&a,&sa,tasks_a,10);
    a.bus.tx_result=IO_ERROR;
    assert(TrafficController_Init(&one,&ca)==TC_OK && one.sensor_init_result==DHT20_IO_ERROR && one.display_init_result==IO_ERROR);
    a.bus.tx_result=IO_OK;assert(TrafficController_Update(&one)==TC_OK && a.first==3 && a.second==2);
    one.updating=true;assert(TrafficController_Update(&one)==TC_FAULT && one.faulted && a.first==3 && a.second==3);
    assert(TrafficController_Stop(&one)==TC_BUSY);one.updating=false; /* End synthetic busy fault injection. */
    assert(TrafficController_Stop(&one)==TC_OK);
    for(unsigned nested=0;nested<2;nested++) {
        one=(TrafficController)TRAFFIC_CONTROLLER_INITIALIZER;ca=config(&a,&sa,tasks_a,10);
        assert(TrafficController_Init(&one,&ca)==TC_OK);
        a.reenter=&one;a.nested_transition=nested!=0;
        if(nested)assert(!TrafficController_Transition(&one,2,MODE_ADVANCE));
        else assert(TrafficController_Update(&one)==TC_FAULT);
        assert(a.attempted && one.faulted && a.first==3 && a.second==3 && one.traffic.road1==3 && one.traffic.road2==3);
        TrafficController_Stop(&one);
    }
    one=(TrafficController)TRAFFIC_CONTROLLER_INITIALIZER;ca=config(&a,&sa,tasks_a,10);
    assert(TrafficController_Init(&one,&ca)==TC_OK);
    TrafficController_Stop(&one);
    one=(TrafficController)TRAFFIC_CONTROLLER_INITIALIZER;ca=config(&a,&sa,tasks_a,10);
    InitProbe probe={&one,&ca,ca.bus,false};ca.bus=(I2CBus){&probe,init_probe_write,init_probe_read};
    assert(TrafficController_Init(&one,&ca)==TC_OK && probe.attempted && a.outputs==2 && !one.updating);
    const FSMState unknown={0};one.mode_fsm.current=&unknown; /* Fault injection only. */
    unsigned before_recovery=a.outputs;a.bus.now+=20000;
    assert(TrafficController_Update(&one)==TC_OK && TrafficController_GetMode(&one)==1);
    assert(one.automatic.state==AUTO_RED_GREEN && one.automatic.count1==5 && one.automatic.started_ms==a.bus.now);
    assert(a.outputs==before_recovery+2); /* All-red then one Init, no destination Update. */
    puts("M6 public API/init/six modes/native scheduling/failures/two-controller isolation PASS");
    return 0;
}
