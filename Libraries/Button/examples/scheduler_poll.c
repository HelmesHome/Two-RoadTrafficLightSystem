/* Optional M2 integration: one periodic task polls two Button objects.
 * No-op locking is valid here only because this host example is single-threaded. */
#include "reusable_button.h"
#include "reusable_scheduler.h"
#include <assert.h>
#include <stdio.h>
static bool level(void *p) { return *(bool *)p; }
static uintptr_t enter(void *p) { (void)p;return 0; }
static void leave(void *p,uintptr_t old) { (void)p;(void)old; }
typedef struct { Button *first,*second; } Inputs;
static void poll(void *p) { Inputs *inputs=p;Button_Update(inputs->first);Button_Update(inputs->second); }
int main(void) {
    bool low=false,high=true;Button first,second;
    ButtonConfig a={{&low,level},3,2,2,true,true},b={{&high,level},4,3,3,false,true};
    assert(Button_Init(&first,&a) && Button_Init(&second,&b));
    Inputs inputs={&first,&second};Scheduler scheduler;SchedulerTask storage[1];
    assert(Scheduler_Init(&scheduler,storage,1,(SchedulerCritical){enter,leave,0}));
    assert(Scheduler_AddTask(&scheduler,poll,&inputs,0,1));
    for(unsigned i=0;i<3;i++) {Scheduler_Dispatch(&scheduler);Scheduler_UpdateISR(&scheduler);}
    assert(Button_ConsumeEvent(&first,BUTTON_EVENT_PRESS) && Button_ConsumeEvent(&second,BUTTON_EVENT_PRESS));
    low=true;high=false;
    for(unsigned i=0;i<3;i++) {Scheduler_Dispatch(&scheduler);Scheduler_UpdateISR(&scheduler);}
    assert(Button_ConsumeEvent(&first,BUTTON_EVENT_RELEASE) && Button_ConsumeEvent(&second,BUTTON_EVENT_RELEASE));
    puts("M2 Scheduler polling two independent Button contexts PASS");return 0;
}
