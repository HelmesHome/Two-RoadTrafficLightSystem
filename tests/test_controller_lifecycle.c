#define main retained_m6_tests
#include "test_traffic_controller.c"
#undef main

typedef struct { Board *board;TrafficController *controller;bool active,attempted;I2CBus bus;bool recurse; } Probe;
static void try_lifecycle(Probe *p) {
    if(!p->active || p->attempted)return;
    p->attempted=true;
    assert(TrafficController_Stop(p->controller)==TC_BUSY);
    assert(TrafficController_Start(p->controller)==TC_BUSY);
    if(p->recurse)assert(TrafficController_Update(p->controller)==TC_FAULT);
}
static void probe_output(void *context,uint8_t first,uint8_t second) {
    Probe *p=context;output_pair(p->board,first,second);try_lifecycle(p);
}
static IOResult probe_write(void *context,uint8_t address,const uint8_t *data,uint16_t length,uint32_t timeout) {
    Probe *p=context;if(address==0x38)try_lifecycle(p);
    return p->bus.write(p->bus.context,address,data,length,timeout);
}
static IOResult probe_read(void *context,uint8_t address,uint8_t *data,uint16_t length,uint32_t timeout) {
    Probe *p=context;try_lifecycle(p);return p->bus.read(p->bus.context,address,data,length,timeout);
}
static void to_mode(TrafficController *c,unsigned destination) {
    for(unsigned mode=2;mode<=destination;mode++)assert(TrafficController_Transition(c,(uint8_t)mode,MODE_ADVANCE));
}
static void restart_same(Board *b,Scheduler *s,TrafficController *c) {
    uint8_t first=b->first,second=b->second,mode=TrafficController_GetMode(c);
    SoftwareTimer timers[TC_TIMER_COUNT];memcpy(timers,c->timers,sizeof timers);
    AutomaticContext automatic=c->automatic;TuningContext tuning=c->tuning;
    assert(TrafficController_Stop(c)==TC_OK && b->first==3 && b->second==3 && !c->sensor.pending);
    ticks(b,s,10);b->bus.now+=23; /* Stop does not pause the clock or timers. */
    assert(TrafficController_Start(c)==TC_OK);
    assert(b->first==first && b->second==second && TrafficController_GetMode(c)==mode);
    assert(!memcmp(timers,c->timers,sizeof timers) && !memcmp(&automatic,&c->automatic,sizeof automatic) && !memcmp(&tuning,&c->tuning,sizeof tuning));
    assert(Scheduler_Dispatch(s)==SCHEDULER_OK); /* elapsed time accounted here */
    assert(TrafficController_Stop(c)==TC_OK);
}
int main(void) {
    Board b;Scheduler scheduler;SchedulerTask slots[10];TrafficController c;
    assert(TrafficController_Stop(NULL)==TC_NOT_INITIALIZED);
    for(unsigned mode=1;mode<=6;mode++)for(unsigned variant=0;variant<2;variant++) {
        c=(TrafficController)TRAFFIC_CONTROLLER_INITIALIZER;
        TrafficControllerConfig cfg=config(&b,&scheduler,slots,10);
        assert(TrafficController_Init(&c,&cfg)==TC_OK && TrafficController_Start(&c)==TC_OK);to_mode(&c,mode);
        if(variant) {
            if(mode==1)ticks(&b,&scheduler,300);
            else if(mode==2)press(&b,&scheduler,1);
            else ticks(&b,&scheduler,mode==6?50:25);
        }
        restart_same(&b,&scheduler,&c);
    }
    /* Saved/Error Wait and Warning keep their exact timers/drafts on restart. */
    for(unsigned scenario=0;scenario<3;scenario++) {
        c=(TrafficController)TRAFFIC_CONTROLLER_INITIALIZER;TrafficControllerConfig cfg=config(&b,&scheduler,slots,10);
        assert(TrafficController_Init(&c,&cfg)==TC_OK && TrafficController_Start(&c)==TC_OK);
        if(scenario==2) { to_mode(&c,6);ticks(&b,&scheduler,3);press(&b,&scheduler,1);assert(c.night.submode==NIGHT_SUB_WARN_RED); }
        else {
            to_mode(&c,3);ticks(&b,&scheduler,3);press(&b,&scheduler,1);press(&b,&scheduler,3);
            assert(c.tuning.substate==TUNE_STATE_SAVED);
            if(scenario==1) {
                assert(TrafficController_Transition(&c,4,MODE_ADVANCE));assert(TrafficController_Transition(&c,5,MODE_ADVANCE));
                ticks(&b,&scheduler,3);press(&b,&scheduler,3);assert(c.tuning.substate==TUNE_STATE_ERROR_WAIT);
            }
        }
        restart_same(&b,&scheduler,&c);
    }
    /* Stop/Start from Update, entry, Stop itself and Start restoration are busy. */
    for(unsigned operation=0;operation<4;operation++) {
        c=(TrafficController)TRAFFIC_CONTROLLER_INITIALIZER;TrafficControllerConfig cfg=config(&b,&scheduler,slots,10);
        Probe p={&b,&c,false,false,{0},false};cfg.output=(TrafficPairOutput){&p,probe_output};
        assert(TrafficController_Init(&c,&cfg)==TC_OK && TrafficController_Start(&c)==TC_OK);
        if(operation==3)assert(TrafficController_Stop(&c)==TC_OK);
        p.active=true;
        if(operation==0)assert(TrafficController_Update(&c)==TC_OK);
        else if(operation==1)assert(TrafficController_Transition(&c,2,MODE_ADVANCE));
        else if(operation==2)assert(TrafficController_Stop(&c)==TC_OK);
        else assert(TrafficController_Start(&c)==TC_OK);
        assert(p.attempted && !c.faulted);p.active=false;assert(TrafficController_Stop(&c)==TC_OK);
    }
    /* Native sensor callback lifetimes: no Stop midway through I/O; recursive
     * Update faults/cancels rather than leaving an orphaned conversion. */
    for(unsigned recurse=0;recurse<2;recurse++) {
        c=(TrafficController)TRAFFIC_CONTROLLER_INITIALIZER;TrafficControllerConfig cfg=config(&b,&scheduler,slots,10);
        Probe p={&b,&c,false,false,cfg.bus,recurse!=0};cfg.bus=(I2CBus){&p,probe_write,probe_read};
        assert(TrafficController_Init(&c,&cfg)==TC_OK && TrafficController_Start(&c)==TC_OK);p.active=true;
        TrafficController_SensorTrigger(&c);assert(p.attempted);
        if(recurse)assert(c.faulted && !c.sensor.pending && !c.fetch_task && b.first==3 && b.second==3);
        else { p.attempted=false;ticks(&b,&scheduler,10);assert(p.attempted && c.sensor.measurement.valid && !c.fetch_task); }
        p.active=false;assert(TrafficController_Stop(&c)==TC_OK);
    }
    puts("M7 lifecycle PASS: 12 mode/blink/phase resumes, Saved/Error Wait/Warning, busy callback boundaries and sensor cancellation");return 0;
}
