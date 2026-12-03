/* STM32/application compatibility adapter. The timer algorithm lives solely in
 * Libraries/SoftwareTimer. Keep the legacy IDs and polling/consume semantics.
 */
#include "software_timer.h"
#include "sw_timer.h"
#include "main.h"

static SoftwareTimer sw_timers[MAX_SW_TIMERS];

void timer_init(void) {
    for (uint8_t i = 0; i < MAX_SW_TIMERS; i++) {
        SoftwareTimer_Init(&sw_timers[i]);
    }
}

void timer_set_ms(uint8_t index, uint32_t duration_ms) {
    if (index >= MAX_SW_TIMERS) return;
    SoftwareTimer_Start(&sw_timers[index], duration_ms, HAL_GetTick());
}

void timer_stop(uint8_t index) {
    if (index >= MAX_SW_TIMERS) return;
    SoftwareTimer_Stop(&sw_timers[index]);
}

uint8_t timer_is_expired(uint8_t index) {
    if (index >= MAX_SW_TIMERS) return 0;
    return SoftwareTimer_ConsumeExpiry(&sw_timers[index]);
}

uint32_t timer_get_remaining_ms(uint8_t index) {
    if (index >= MAX_SW_TIMERS) return 0;
    return SoftwareTimer_Remaining(&sw_timers[index]);
}

void timer_run(void) {
    uint32_t now_ms = HAL_GetTick();
    for (uint8_t i = 0; i < MAX_SW_TIMERS; i++) {
        SoftwareTimer_Update(&sw_timers[i], now_ms);
    }
}
