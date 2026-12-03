/* Non-traffic host application. Every mutable object belongs to main/Monitor.
 * Fake time/transport exercise native APIs; there is no hardware evidence here. */
#include "sw_timer.h"
#include "reusable_scheduler.h"
#include "reusable_button.h"
#include "reusable_fsm.h"
#include "reusable_dht20.h"
#include "reusable_lcd1602.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef enum { FRAME_GOOD, FRAME_CRC_ERROR, FRAME_BUSY } FrameScript;
typedef struct {
    uint32_t now;bool button_high;FrameScript script;
    unsigned lcd_transfers,triggers,reads;
} FakeBoard;
typedef struct {
    FakeBoard board;
    Scheduler scheduler;SchedulerTask slots[6];
    Button button;FSM mode;SoftwareTimer label_timer;
    DHT20Device sensor;LCD1602Device lcd;
    uint32_t fetch_id;DHT20Result last_result;
    unsigned samples,errors,max_lcd_work;bool dot;
} Monitor;
static const FSMState monitoring,paused,error;
static uint32_t clock_ms(void *context) { return ((FakeBoard *)context)->now; }
static void init_wait(void *context,uint32_t ms) { ((FakeBoard *)context)->now+=ms; }
static bool input(void *context) { return ((FakeBoard *)context)->button_high; }
static uintptr_t critical_enter(void *context) { (void)context;return 0; }
static void critical_exit(void *context,uintptr_t saved) { (void)context;assert(saved==0); }
static IOResult write_bus(void *context,uint8_t address,const uint8_t *data,uint16_t length,uint32_t timeout) {
    FakeBoard *board=context;
    if(address==0x21) { assert(length==4 && timeout==2);board->lcd_transfers++; }
    else {
        assert(address==0x38 && timeout==3);
        if(length==3) { assert(!memcmp(data,"\xAC\x33\x00",3));board->triggers++; }
        else assert(length==1 && data[0]==0x71);
    }
    return IO_OK;
}
static IOResult read_bus(void *context,uint8_t address,uint8_t *data,uint16_t length,uint32_t timeout) {
    FakeBoard *board=context;assert(address==0x38 && timeout==3);
    if(length==1)*data=0x18;
    else {
        const uint8_t frame[]={0x18,0x80,0,0x06,0,0,0x23};
        assert(length==7);memcpy(data,frame,7);board->reads++;
        if(board->script==FRAME_CRC_ERROR)data[6]^=1;
        if(board->script==FRAME_BUSY)data[0]|=0x80;
    }
    return IO_OK;
}
static void row(Monitor *self,unsigned index,const char *text) { assert(LCD1602_SetRow(&self->lcd,(uint8_t)index,text)); }
static void show_sample(Monitor *self) {
    const DHT20Measurement *data=DHT20_Latest(&self->sensor);char text[17];
    if(!data->valid)row(self,1,"Waiting sample");
    else { snprintf(text,sizeof text,"%d C / %d %% RH",(int)data->Temperature,(int)data->Humidity);row(self,1,text); }
}
static void enter_monitor(FSM *fsm,void *context) {
    Monitor *self=context;(void)fsm;self->dot=false;
    Button_BlockUntilRelease(&self->button);
    SoftwareTimer_Start(&self->label_timer,250,self->board.now);
    row(self,0,"MONITORING");show_sample(self);
}
static void enter_pause(FSM *fsm,void *context) {
    Monitor *self=context;(void)fsm;Button_BlockUntilRelease(&self->button);
    SoftwareTimer_Stop(&self->label_timer);
    if(self->fetch_id)assert(Scheduler_DeleteTask(&self->scheduler,self->fetch_id));
    self->fetch_id=0;DHT20_Cancel(&self->sensor);
    row(self,0,"PAUSED");row(self,1,"Press to resume");
}
static void enter_error(FSM *fsm,void *context) {
    Monitor *self=context;(void)fsm;
    SoftwareTimer_Start(&self->label_timer,250,self->board.now);
    row(self,0,"SENSOR ERROR");row(self,1,"Retrying");
}
static void update_label(FSM *fsm,void *context) {
    Monitor *self=context;
    if(SoftwareTimer_ConsumeExpiry(&self->label_timer)) {
        self->dot=!self->dot;SoftwareTimer_Start(&self->label_timer,250,self->board.now);
        if(FSM_Current(fsm)==&monitoring)row(self,0,self->dot?"MONITORING .":"MONITORING");
        else row(self,1,self->dot?"Retrying .":"Retrying");
    }
}
static const FSMState monitoring={enter_monitor,update_label,NULL};
static const FSMState paused={enter_pause,NULL,NULL};
static const FSMState error={enter_error,update_label,NULL};
static void fetch(void *context) {
    Monitor *self=context;self->fetch_id=0;
    self->last_result=DHT20_Fetch(&self->sensor);
    if(self->last_result==DHT20_OK) {
        self->samples++;
        if(FSM_Current(&self->mode)==&error)assert(FSM_Transition(&self->mode,&monitoring)==FSM_OK);
        show_sample(self);
    } else {
        self->errors++;
        if(!DHT20_Latest(&self->sensor)->valid && FSM_Current(&self->mode)!=&error)
            assert(FSM_Transition(&self->mode,&error)==FSM_OK);
    }
}
static void trigger(void *context) {
    Monitor *self=context;if(FSM_Current(&self->mode)==&paused)return;
    if(DHT20_Trigger(&self->sensor)==DHT20_OK) {
        self->fetch_id=Scheduler_AddTask(&self->scheduler,fetch,self,10,0);
        if(!self->fetch_id) { DHT20_Cancel(&self->sensor);DHT20_RecordFailure(&self->sensor); }
    }
}
static void poll(void *context) {
    Monitor *self=context;
    SoftwareTimer_Update(&self->label_timer,self->board.now);Button_Update(&self->button);
    if(Button_ConsumeEvent(&self->button,BUTTON_EVENT_PRESS))
        assert(FSM_Transition(&self->mode,FSM_Current(&self->mode)==&paused?&monitoring:&paused)==FSM_OK);
    assert(FSM_Update(&self->mode)==FSM_OK);
    unsigned before=self->board.lcd_transfers;assert(LCD1602_Service(&self->lcd)==IO_OK);
    unsigned work=self->board.lcd_transfers-before;assert(work<=2);
    if(work>self->max_lcd_work)self->max_lcd_work=work;
}
static void tick(Monitor *self,unsigned count) {
    while(count--) { self->board.now+=10;Scheduler_UpdateISR(&self->scheduler);assert(Scheduler_Dispatch(&self->scheduler)==SCHEDULER_OK); }
}
static void press(Monitor *self) { self->board.button_high=false;tick(self,3);self->board.button_high=true;tick(self,3); }
static void next_sample(Monitor *self) {
    unsigned before=self->board.reads;
    for(unsigned i=0;self->board.reads==before;i++) { assert(i<120);tick(self,1); }
}
int main(void) {
    Monitor app={0};app.board.button_high=true;
    I2CBus bus={&app.board,write_bus,read_bus};Clock clock={&app.board,clock_ms};
    DelayProvider delay={&app.board,init_wait};
    assert(Scheduler_Init(&app.scheduler,app.slots,6,(SchedulerCritical){critical_enter,critical_exit,NULL}));
    ButtonConfig button={{&app.board,input},101,51,3,true,false};assert(Button_Init(&app.button,&button));
    SoftwareTimer_Init(&app.label_timer);
    assert(DHT20_Configure(&app.sensor,bus,0x38,3) && DHT20_Initialize(&app.sensor,delay)==DHT20_OK);
    assert(LCD1602_Configure(&app.lcd,bus,clock,0x21,2,500) && LCD1602_Initialize(&app.lcd,delay)==IO_OK);
    assert(FSM_Init(&app.mode,&monitoring,&app)==FSM_OK);
    assert(Scheduler_AddTask(&app.scheduler,poll,&app,0,1));
    assert(Scheduler_AddTask(&app.scheduler,trigger,&app,5,100));
    tick(&app,40);assert(app.samples==1 && app.sensor.measurement.Temperature==25 && app.sensor.measurement.Humidity==50);
    puts("MONITORING: 25 C / 50% RH; native periodic trigger + one-shot fetch");
    press(&app);assert(FSM_Current(&app.mode)==&paused && !app.label_timer.active);
    unsigned samples=app.samples;tick(&app,120);assert(app.samples==samples && !app.sensor.pending);
    puts("PAUSED: button transition; acquisition stopped, no pending fetch");
    press(&app);assert(FSM_Current(&app.mode)==&monitoring);next_sample(&app);
    app.board.script=FRAME_CRC_ERROR;next_sample(&app);assert(app.last_result==DHT20_BAD_CRC && app.sensor.measurement.valid);
    app.board.script=FRAME_BUSY;next_sample(&app);assert(app.last_result==DHT20_BAD_STATUS && !app.sensor.measurement.valid && FSM_Current(&app.mode)==&error);
    puts("ERROR: CRC rejected, then busy status rejected; previous sample retained, retry active");
    app.board.script=FRAME_GOOD;next_sample(&app);assert(FSM_Current(&app.mode)==&monitoring && !app.sensor.measurement.error_count);
    tick(&app,40);assert(app.lcd.confirmed_mask==UINT32_MAX && app.max_lcd_work==2);
    puts("RECOVERED: valid sample restores Monitoring; LCD service <=2 transfers; SoftwareTimer labels active");
    printf("environment_monitor PASS: %u valid samples, %u rejected frames, all contexts owned by application\n",app.samples,app.errors);
    return 0;
}
