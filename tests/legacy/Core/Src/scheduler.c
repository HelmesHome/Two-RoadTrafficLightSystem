/* Application-owned default instance and type-safe legacy callback bridge.
 * All delta-list logic is in Libraries/Scheduler. Main/ISR call sites unchanged.
 */
#include "scheduler.h"
#include "scheduler_platform.h"
#include "main.h"
#include <stddef.h>

static Scheduler legacy_scheduler;
static SchedulerTask legacy_tasks[SCH_MAX_TASKS];
typedef struct {
    void (*callback)(void);
    uint32_t id;
    uint8_t periodic;
} LegacyCallback;
static LegacyCallback legacy_callbacks[SCH_MAX_TASKS];

static void legacy_invoke(void *context) {
    LegacyCallback *slot = context;
    void (*callback)(void) = slot->callback;
    /* Release one-shot bridge before user code: a callback can fill the array.
     * Periodic bridge survives until explicit Delete, with its ID unchanged. */
    if (!slot->periodic) *slot = (LegacyCallback){0};
    callback();
}

void SCH_Init(void) {
    if (!Scheduler_Init(&legacy_scheduler, legacy_tasks, SCH_MAX_TASKS,
                        Scheduler_STM32Critical())) {
        Error_Handler();
        return;
    }
    for (uint32_t i = 0; i < SCH_MAX_TASKS; i++)
        legacy_callbacks[i] = (LegacyCallback){0};
}

uint32_t SCH_Add_Task(void (*pFunc)(void), uint32_t Delay, uint32_t Period) {
    if (!pFunc || Delay > INT32_MAX || Period > INT32_MAX) return NO_TASK_ID;
    LegacyCallback *slot = NULL;
    for (uint32_t i = 0; i < SCH_MAX_TASKS; i++) {
        if (!legacy_callbacks[i].id) { slot = &legacy_callbacks[i]; break; }
    }
    uint32_t id = Scheduler_AddTask(&legacy_scheduler, legacy_invoke, slot, Delay, Period);
    if (!id) return NO_TASK_ID;
    if (!slot) { /* A broken bridge invariant must never schedule NULL context. */
        Scheduler_DeleteTask(&legacy_scheduler, id);
        Error_Handler();
        return NO_TASK_ID;
    }
    *slot = (LegacyCallback){pFunc, id, Period != 0};
    return id;
}

uint32_t SCH_Delete_Task(uint32_t taskID) {
    if (!Scheduler_DeleteTask(&legacy_scheduler, taskID)) return 0;
    for (uint32_t i = 0; i < SCH_MAX_TASKS; i++)
        if (legacy_callbacks[i].id == taskID) legacy_callbacks[i] = (LegacyCallback){0};
    return 1;
}
void SCH_Update(void) { Scheduler_UpdateISR(&legacy_scheduler); }
void SCH_Dispatch_Tasks(void) {
    if (Scheduler_Dispatch(&legacy_scheduler) != SCHEDULER_OK) Error_Handler();
}
uint32_t SCH_Get_Overflow_Count(void) {
    return Scheduler_GetOverflowCount(&legacy_scheduler);
}
