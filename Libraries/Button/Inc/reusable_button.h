#ifndef REUSABLE_BUTTON_H
#define REUSABLE_BUTTON_H
#include "digital_input.h"
#include <stdint.h>

typedef enum {
    BUTTON_EVENT_PRESS = 1U,
    BUTTON_EVENT_RELEASE = 2U,
    BUTTON_EVENT_HOLD = 4U,
    BUTTON_EVENT_REPEAT = 8U
} ButtonEvent;

typedef struct {
    DigitalInput input;
    uint32_t hold_samples, repeat_samples;
    uint16_t debounce_samples;
    bool active_low, repeat_enabled;
} ButtonConfig;

typedef struct {
    ButtonConfig config;
    uint32_t held_samples;
    uint16_t stable_samples;
    bool raw_level, candidate_pressed, pressed, hold_generated, blocked;
    uint8_t events;
} Button;

/* Copies config; no input read. Start logically released, debounce history seeded
 * released. Initially held input generates PRESS after debounce_samples Updates.
 * Reject NULL self/config/read or debounce=0; hold=0 disables HOLD, requiring
 * repeat disabled. Enabled repeat requires hold>0 and repeat_samples>0.
 * Disabled repeat ignores repeat_samples. Invalid Init leaves self untouched.
 */
bool Button_Init(Button *self, const ButtonConfig *config);
/* One electrical sample per foreground call; no clock/scheduler dependencies.
 * Hold counters advance only on stable, unchanged pressed samples after PRESS.
 * First HOLD after hold_samples such eligible calls; then REPEAT every
 * repeat_samples eligible calls. Bounce pauses counters; release resets them.
 * No time catch-up. Counters saturate before thresholds, never overflow.
 */
void Button_Update(Button *self);
bool Button_IsPressed(const Button *self);
/* Return and clear requested pending bits. Events coalesce, not a queue.
 * Debounced release cancels pending HOLD/REPEAT, preserves pending PRESS.
 */
uint8_t Button_ConsumeEvent(Button *self, uint8_t mask);
/* Clear pending bits only; preserve physical state/debounce/hold progression. */
void Button_ClearEvents(Button *self);
/* Clear events + hold progression, suppress actions until stable release.
 * Debounce history continues, so an already-stable released input unblocks
 * on the next matching sample. No events (including RELEASE) during blocking.
 */
void Button_BlockUntilRelease(Button *self);
/* Caller owns initialized self/context lifetime. Fields private by convention.
 * Single serialized foreground owner; no thread/ISR safety or heap allocation.
 * Poll counts, not timestamps: cadence/jitter stretch physical timings.
 */
#endif
