#ifndef SOFTWARE_TIMER_INSTANCE_H
#define SOFTWARE_TIMER_INSTANCE_H

#include <stdbool.h>
#include <stdint.h>

/* Caller-owned one-shot timer. Fields are implementation state: do not edit.
 * Initialize before use; storage must outlive every call using its address.
 * All self pointers must be non-NULL. Serialize access to the same instance.
 * Distinct instances share no state and need no library-wide synchronization.
 */
typedef struct {
    uint32_t remaining_ms;
    uint32_t sampled_ms;
    bool active;
    bool expired;
} SoftwareTimer;

/* Reset to stopped, zero remaining time and no pending expiry. */
void SoftwareTimer_Init(SoftwareTimer *self);

/* Replace any previous run/event. Zero duration latches expiry immediately.
 * Accepts 0..UINT32_MAX ms. now_ms is supplied by the caller's monotonic clock.
 */
void SoftwareTimer_Start(SoftwareTimer *self, uint32_t duration_ms, uint32_t now_ms);

/* Cancel both the running timer and any unconsumed expiry. */
void SoftwareTimer_Stop(SoftwareTimer *self);

/* Account time since Start/the last active Update using unsigned subtraction.
 * Supply timestamps from the same clock in chronological order. An active gap
 * must be < 2^32 ms (~49.71 days); wrapping through zero is supported, losing
 * a whole clock revolution is not. Delayed updates latch one expiry, never
 * replay events. No callback or automatic restart occurs.
 */
void SoftwareTimer_Update(SoftwareTimer *self, uint32_t now_ms);

/* Snapshot at the most recent Start/Update; does not read a clock or update. */
uint32_t SoftwareTimer_Remaining(const SoftwareTimer *self);

/* Return true exactly once per expiry; querying does not advance time. */
bool SoftwareTimer_ConsumeExpiry(SoftwareTimer *self);

#endif
