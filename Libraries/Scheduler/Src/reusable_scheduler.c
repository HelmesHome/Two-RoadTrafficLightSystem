#include "reusable_scheduler.h"
#include <stddef.h>

static void account_locked(Scheduler *self) {
    uint32_t elapsed = self->ticks - self->accounted_ticks;
    self->accounted_ticks = self->ticks;
    for (uint32_t i = 0; i < self->count; i++) {
        if (self->tasks[i].delay > elapsed) {
            self->tasks[i].delay -= elapsed;
            break;
        }
        elapsed -= self->tasks[i].delay;
        self->tasks[i].delay = 0;
        self->tasks[i].ready = 1;
    }
}

static void remove_locked(Scheduler *self, uint32_t index) {
    if (index + 1 < self->count)
        self->tasks[index + 1].delay += self->tasks[index].delay;
    for (uint32_t i = index; i + 1 < self->count; i++)
        self->tasks[i] = self->tasks[i + 1];
    self->count--;
    self->tasks[self->count] = (SchedulerTask){0};
}

static uint32_t add_locked(Scheduler *self, SchedulerCallback callback,
                           void *context, uint32_t delay, uint32_t period,
                           uint32_t existing_id) {
    if (!callback || delay > INT32_MAX || period > INT32_MAX) return 0;
    account_locked(self);
    if (self->count >= self->capacity) {
        self->overflow_count++;
        return 0;
    }
    uint32_t id = existing_id;
    if (!id) {
        /* At most count+1 candidates: at most count live IDs can collide. */
        for (uint32_t attempt = 0; attempt <= self->count; attempt++) {
            id = self->next_id++;
            if (!self->next_id) self->next_id = 1;
            bool used = false;
            for (uint32_t i = 0; i < self->count; i++)
                if (self->tasks[i].id == id) used = true;
            if (!used) break;
        }
    }
    uint32_t delta = delay, index = 0;
    while (index < self->count && delta >= self->tasks[index].delay) {
        delta -= self->tasks[index].delay;
        index++;
    }
    for (uint32_t i = self->count; i > index; i--)
        self->tasks[i] = self->tasks[i - 1];
    self->tasks[index] = (SchedulerTask){callback, context, delta, period,
                                        self->ticks + delay, id, delay == 0};
    /* Old count, after shifting: successor exists exactly when index < count. */
    if (index < self->count) self->tasks[index + 1].delay -= delta;
    self->count++;
    return id;
}

bool Scheduler_Init(Scheduler *self, SchedulerTask *storage, uint32_t capacity,
                    SchedulerCritical critical) {
    if (!self || !storage || !capacity || capacity > SCHEDULER_MAX_CAPACITY ||
        !critical.enter || !critical.exit) return false;
    uintptr_t previous = critical.enter(critical.context);
    *self = (Scheduler){0};
    self->tasks = storage;
    self->capacity = capacity;
    self->next_id = 1;
    self->critical = critical;
    for (uint32_t i = 0; i < capacity; i++) storage[i] = (SchedulerTask){0};
    critical.exit(critical.context, previous);
    return true;
}

uint32_t Scheduler_AddTask(Scheduler *self, SchedulerCallback callback,
                           void *context, uint32_t delay, uint32_t period) {
    uintptr_t previous = self->critical.enter(self->critical.context);
    uint32_t id = add_locked(self, callback, context, delay, period, 0);
    self->critical.exit(self->critical.context, previous);
    return id;
}

bool Scheduler_DeleteTask(Scheduler *self, uint32_t id) {
    if (!id) return false;
    uintptr_t previous = self->critical.enter(self->critical.context);
    account_locked(self);
    bool found = false;
    for (uint32_t i = 0; i < self->count; i++) {
        if (self->tasks[i].id == id) {
            remove_locked(self, i);
            found = true;
            break;
        }
    }
    self->critical.exit(self->critical.context, previous);
    return found;
}

void Scheduler_UpdateISR(Scheduler *self) {
    self->ticks++;
}

SchedulerStatus Scheduler_Dispatch(Scheduler *self) {
    if (self->dispatching) return SCHEDULER_DISPATCH_BUSY;
    self->dispatching = true;
    SchedulerStatus status = SCHEDULER_OK;
    for (uint32_t dispatched = 0; dispatched < self->capacity; dispatched++) {
        uintptr_t previous = self->critical.enter(self->critical.context);
        account_locked(self);
        if (!self->count || !self->tasks[0].ready) {
            self->critical.exit(self->critical.context, previous);
            break;
        }
        SchedulerTask task = self->tasks[0];
        remove_locked(self, 0);
        if (task.period) {
            uint32_t delay = task.period - ((self->ticks - task.deadline) % task.period);
            if (!add_locked(self, task.callback, task.context, delay, task.period, task.id)) {
                self->critical.exit(self->critical.context, previous);
                status = SCHEDULER_INVARIANT_ERROR;
                break;
            }
        }
        self->critical.exit(self->critical.context, previous);
        task.callback(task.context);
    }
    self->dispatching = false;
    return status;
}

uint32_t Scheduler_GetOverflowCount(Scheduler *self) {
    uintptr_t previous = self->critical.enter(self->critical.context);
    uint32_t count = self->overflow_count;
    self->critical.exit(self->critical.context, previous);
    return count;
}
