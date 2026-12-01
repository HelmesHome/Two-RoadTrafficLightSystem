#include "scheduler_platform.h"
#include "main.h"

static uintptr_t stm32_enter(void *context) {
    (void)context;
    uint32_t previous = __get_PRIMASK();
    __disable_irq();
    return previous;
}
static void stm32_exit(void *context, uintptr_t previous) {
    (void)context;
    __set_PRIMASK((uint32_t)previous);
}
SchedulerCritical Scheduler_STM32Critical(void) {
    return (SchedulerCritical){stm32_enter, stm32_exit, 0};
}
