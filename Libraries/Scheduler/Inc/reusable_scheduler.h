#ifndef REUSABLE_SCHEDULER_H
#define REUSABLE_SCHEDULER_H
#include <stdbool.h>
#include <stdint.h>

#define SCHEDULER_NO_TASK_ID 0U
#define SCHEDULER_MAX_CAPACITY 65535U

typedef void (*SchedulerCallback)(void *context);
typedef struct {
    SchedulerCallback callback;
    void *context;
    uint32_t delay, period, deadline, id;
    uint8_t ready;
} SchedulerTask;

typedef struct {
    uintptr_t (*enter)(void *context);
    void (*exit)(void *context, uintptr_t previous);
    void *context;
} SchedulerCritical;

typedef struct {
    SchedulerTask *tasks;
    uint32_t capacity, count, next_id;
    volatile uint32_t ticks;
    uint32_t accounted_ticks, overflow_count;
    SchedulerCritical critical;
    bool dispatching;
} Scheduler;

typedef enum {
    SCHEDULER_OK = 0,
    SCHEDULER_DISPATCH_BUSY,
    SCHEDULER_INVARIANT_ERROR
} SchedulerStatus;

/* Foreground only. Non-NULL self/storage, capacity 1..65535, both hooks required.
 * Invalid arguments return false without changing self/storage. Initialize before
 * enabling the tick ISR. Reinitialize only when no callback/ISR is executing.
 * Caller owns non-overlapping self/storage and hook context for their lifetimes.
 * Context fields are exposed for allocation, not for application mutation.
 */
bool Scheduler_Init(Scheduler *self, SchedulerTask *storage, uint32_t capacity,
                    SchedulerCritical critical);
/* Foreground only, including from callbacks. delay/period: 0..INT32_MAX ticks.
 * period=0: one-shot; delay=0: ready at first dispatch. Failure returns ID 0.
 * Callback context must survive registration AND execution, including self-delete.
 * IDs are local to this instance and may be reused after 32-bit allocation wrap.
 */
uint32_t Scheduler_AddTask(Scheduler *self, SchedulerCallback callback,
                           void *context, uint32_t delay, uint32_t period);
bool Scheduler_DeleteTask(Scheduler *self, uint32_t id);
/* Sole ISR operation: valid initialized self, single non-nesting tick producer,
 * atomic aligned uint32_t access on target. No callbacks, locks or traversal.
 */
void Scheduler_UpdateISR(Scheduler *self);
/* Foreground only: <= capacity callbacks. Callback may Add/Delete, not Init or
 * recursively Dispatch this instance (returns BUSY). Periodic slot reserved first.
 * Fatal internal failure returns INVARIANT_ERROR; caller decides safe response.
 */
SchedulerStatus Scheduler_Dispatch(Scheduler *self);
uint32_t Scheduler_GetOverflowCount(Scheduler *self);
/* Single foreground owner + tick ISR only; not a general RTOS/multicore API.
 * Hooks exclude that ISR, provide compiler visibility and restore previous state.
 * Tick unit is caller-defined. Accounting gaps AND overdue release ages must be
 * < 2^32 ticks; unsigned subtraction handles wrapping, not a whole revolution.
 */
#endif
