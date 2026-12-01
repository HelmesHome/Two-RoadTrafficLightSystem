/* Single-thread host example only: no-op synchronization is not an MCU port. */
#include "reusable_scheduler.h"
#include <assert.h>
#include <stdio.h>
static uintptr_t no_lock(void *p) { (void)p;return 0; }
static void no_unlock(void *p,uintptr_t old) { (void)p;(void)old; }
static void increment(void *context) { unsigned *count=context;(*count)++; }
int main(void) {
    Scheduler first,second;SchedulerTask first_tasks[2],second_tasks[4];
    SchedulerCritical critical={no_lock,no_unlock,0};unsigned periodic=0,once=0;
    assert(Scheduler_Init(&first,first_tasks,2,critical));
    assert(Scheduler_Init(&second,second_tasks,4,critical));
    uint32_t id=Scheduler_AddTask(&first,increment,&periodic,0,2);
    assert(id && Scheduler_AddTask(&second,increment,&once,1,0));
    Scheduler_Dispatch(&first);assert(periodic==1 && once==0);
    Scheduler_UpdateISR(&second);Scheduler_Dispatch(&second);assert(once==1 && first.ticks==0);
    Scheduler_UpdateISR(&first);Scheduler_UpdateISR(&first);Scheduler_Dispatch(&first);assert(periodic==2);
    assert(Scheduler_DeleteTask(&first,id));
    Scheduler_UpdateISR(&first);Scheduler_Dispatch(&first);assert(periodic==2);
    puts("Standalone two-instance scheduler example PASS");return 0;
}
