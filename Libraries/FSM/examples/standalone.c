#include "reusable_fsm.h"
#include <assert.h>
#include <stdio.h>
static const FSMState idle,running,error;
typedef struct { bool start,fail;unsigned entries,exits,runs; } Device;
static void enter(FSM *self,void *context) {Device *d=context;(void)self;d->entries++;}
static void leave(FSM *self,void *context) {Device *d=context;(void)self;d->exits++;}
static void idle_update(FSM *self,void *context) {Device *d=context;if(d->start)assert(FSM_Transition(self,&running)==FSM_OK);}
static void running_update(FSM *self,void *context) {Device *d=context;d->runs++;if(d->fail)assert(FSM_Transition(self,&error)==FSM_OK);}
static const FSMState idle={enter,idle_update,leave};
static const FSMState running={enter,running_update,leave};
static const FSMState error={enter,NULL,leave};
int main(void) {
    FSM first=FSM_INITIALIZER,second=FSM_INITIALIZER;Device a={0},b={0};
    assert(FSM_Init(&first,&idle,&a)==FSM_OK && FSM_Init(&second,&idle,&b)==FSM_OK);
    a.start=true;FSM_Update(&first);assert(FSM_Current(&first)==&running && !a.runs);
    assert(FSM_Current(&second)==&idle && b.entries==1);
    a.fail=true;FSM_Update(&first);assert(FSM_Current(&first)==&error && a.runs==1);
    b.start=true;FSM_Update(&second);FSM_Update(&second);assert(b.runs==1 && FSM_Current(&second)==&running);
    FSM_Reenter(&first);assert(a.entries==4 && a.exits==3);
    puts("FSM-R25 two independent device lifecycle example PASS");return 0;
}
