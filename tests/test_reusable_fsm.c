#include "reusable_fsm.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static const FSMState idle, running, empty;
typedef struct {
    char trace[10000]; unsigned size, enters, updates, exits;
    bool guard_checks, transition_on_update;
} Context;
static void add(Context *c,char value) {assert(c && c->size<sizeof(c->trace));c->trace[c->size++]=value;}
static void guards(FSM *self,Context *c) {
    if (!c->guard_checks) return;
    const FSMState *old=FSM_Current(self);
    assert(FSM_Transition(self,&empty)==FSM_BUSY);
    assert(FSM_Reenter(self)==FSM_BUSY);
    assert(FSM_Update(self)==FSM_BUSY);
    assert(FSM_Init(self,&idle,c)==FSM_BUSY);
    assert(FSM_Current(self)==old);
}
static void enter_idle(FSM *self,void *p) {Context *c=p;assert(FSM_Current(self)==&idle);c->enters++;add(c,'i');guards(self,c);}
static void exit_idle(FSM *self,void *p) {Context *c=p;assert(FSM_Current(self)==&idle);c->exits++;add(c,'x');guards(self,c);}
static void enter_running(FSM *self,void *p) {Context *c=p;assert(FSM_Current(self)==&running);c->enters++;add(c,'r');guards(self,c);}
static void exit_running(FSM *self,void *p) {Context *c=p;assert(FSM_Current(self)==&running);c->exits++;add(c,'y');guards(self,c);}
static void update_idle(FSM *self,void *p) {
    Context *c=p;assert(FSM_Current(self)==&idle);c->updates++;add(c,'I');
    assert(FSM_Update(self)==FSM_BUSY);
    assert(FSM_Init(self,&idle,c)==FSM_BUSY);
    if(c->transition_on_update) assert(FSM_Transition(self,&running)==FSM_OK);
}
static void update_running(FSM *self,void *p) {Context *c=p;assert(FSM_Current(self)==&running);c->updates++;add(c,'R');}
static const FSMState idle={enter_idle,update_idle,exit_idle};
static const FSMState running={enter_running,update_running,exit_running};
static const FSMState empty={0};
int main(void) {
    FSM first=FSM_INITIALIZER,second=FSM_INITIALIZER;Context a={0},b={0};a.guard_checks=true;
    assert(!FSM_Current(NULL) && !FSM_Current(&first));
    assert(FSM_Init(NULL,&idle,&a)==FSM_INVALID_ARGUMENT);
    assert(FSM_Init(&first,NULL,&a)==FSM_INVALID_ARGUMENT);
    assert(FSM_Update(NULL)==FSM_INVALID_ARGUMENT && FSM_Update(&first)==FSM_NOT_INITIALIZED);
    assert(FSM_Transition(&first,&idle)==FSM_NOT_INITIALIZED);
    assert(FSM_Reenter(&first)==FSM_NOT_INITIALIZED && FSM_Reenter(NULL)==FSM_INVALID_ARGUMENT);
    assert(FSM_Init(&first,&idle,&a)==FSM_OK && a.enters==1 && a.size==1);
    assert(!first.transitioning && !first.updating && first.context==&a);
    assert(FSM_Init(&first,&running,&b)==FSM_ALREADY_INITIALIZED);
    assert(first.context==&a && FSM_Current(&first)==&idle && a.enters==1);
    unsigned char snapshot[sizeof first];memcpy(snapshot,&first,sizeof first);
    assert(FSM_Transition(&first,NULL)==FSM_INVALID_ARGUMENT);
    assert(FSM_Transition(NULL,&idle)==FSM_INVALID_ARGUMENT);
    assert(!memcmp(snapshot,&first,sizeof first));
    assert(FSM_Transition(&first,&idle)==FSM_NO_CHANGE && a.enters==1 && !a.exits);
    assert(FSM_Update(&first)==FSM_OK && a.updates==1);
    a.size=0;assert(FSM_Transition(&first,&running)==FSM_OK);
    assert(a.size==2 && !memcmp(a.trace,"xr",2));
    assert(FSM_Update(&first)==FSM_OK && a.updates==2);
    a.size=0;assert(FSM_Reenter(&first)==FSM_OK);
    assert(a.size==2 && !memcmp(a.trace,"yr",2));
    assert(FSM_Transition(&first,&idle)==FSM_OK);a.size=0;a.transition_on_update=true;
    unsigned updates=a.updates;assert(FSM_Update(&first)==FSM_OK);
    assert(a.size==3 && !memcmp(a.trace,"Ixr",3) && a.updates==updates+1);
    assert(!first.transitioning && !first.updating);
    assert(FSM_Update(&first)==FSM_OK && a.updates==updates+2);
    assert(FSM_Init(&second,&empty,NULL)==FSM_OK);assert(FSM_Update(&second)==FSM_OK);
    assert(FSM_Reenter(&second)==FSM_OK && FSM_Current(&second)==&empty);
    /* A fresh zeroed object is used for another lifetime; Init does not reset. */
    second=(FSM)FSM_INITIALIZER;assert(FSM_Init(&second,&idle,&b)==FSM_OK);
    unsigned enters=a.enters,exits=a.exits;b.guard_checks=true;
    for(unsigned i=0;i<1000;i++) {assert(FSM_Transition(&first,&idle)==FSM_OK);assert(FSM_Transition(&first,&running)==FSM_OK);}
    assert(a.enters==enters+2000 && a.exits==exits+2000);
    assert(FSM_Current(&second)==&idle && b.enters==1 && b.updates==0);
    assert(FSM_Update(&second)==FSM_OK && b.updates==1);
    assert(FSM_Current(&first)==&running && first.context==&a && second.context==&b);
    printf("FSM-R01..24 PASS; explicit reentry, NULLs, guards and 2000 transitions; host FSM=%u FSMState=%u\n",(unsigned)sizeof(FSM),(unsigned)sizeof(FSMState));
    return 0;
}
