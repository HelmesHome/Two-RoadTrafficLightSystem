#include "scheduler.h"
#include <assert.h>
#include <stdio.h>
static uint32_t mask, own_id, replacement_id;
static unsigned calls;
uint32_t __get_PRIMASK(void) { return mask; }
void __disable_irq(void) { mask=1; }
void __set_PRIMASK(uint32_t old) { mask=old; }
void Error_Handler(void) { assert(!"Unexpected fatal scheduler error"); }
static void count(void) { assert(!mask);calls++; }
static void replace_self(void) {
    assert(SCH_Delete_Task(own_id));
    replacement_id=SCH_Add_Task(count,0,0);
    assert(replacement_id);
}
static void fill_once(void) {
    for(unsigned i=0;i<SCH_MAX_TASKS;i++) assert(SCH_Add_Task(count,0,0));
    assert(!SCH_Add_Task(count,0,0));
}
int main(void) {
    for(unsigned round=0;round<100;round++) {
        SCH_Init();calls=0;
        own_id=SCH_Add_Task(replace_self,0,1);assert(own_id);
        SCH_Dispatch_Tasks();assert(calls==1 && !SCH_Delete_Task(own_id));
        for(unsigned i=0;i<5;i++) SCH_Update();SCH_Dispatch_Tasks();assert(calls==1);
        assert(SCH_Add_Task(fill_once,0,0));SCH_Dispatch_Tasks();
        assert(calls==10);
        SCH_Dispatch_Tasks();assert(calls==11 && SCH_Get_Overflow_Count()==1);
    }
    mask=1;assert(SCH_Add_Task(count,1,0));assert(mask==1);mask=0;
    puts("SCH-R26 type-safe bridge self-delete/reuse/one-shot slots/dispatch bound PASS");
    return 0;
}
