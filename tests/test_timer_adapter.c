/* Public-API adapter test: separately link production adapter and library.
 * The only platform function implemented by this executable is HAL_GetTick.
 */
#include "software_timer.h"
#include <assert.h>
#include <stdio.h>

static uint32_t now_ms;
uint32_t HAL_GetTick(void) { return now_ms; }

int main(void) {
    now_ms = 0;
    timer_init();
    for (uint8_t i = 0; i < MAX_SW_TIMERS; i++) {
        assert(timer_get_remaining_ms(i) == 0);
        assert(!timer_is_expired(i));
        timer_set_ms(i, (uint32_t)(i + 1) * 100U);
    }
    now_ms = 100;
    /* Queries never implicitly advance time: preserve legacy poll semantics. */
    assert(timer_get_remaining_ms(0) == 100);
    assert(!timer_is_expired(0));
    timer_run();
    assert(timer_is_expired(0));
    assert(!timer_is_expired(0));
    assert(timer_get_remaining_ms(1) == 100);
    now_ms = 150;
    timer_set_ms(0, 100); /* Started between polls, must expire at 250. */
    now_ms = 200;
    timer_run();
    assert(timer_get_remaining_ms(0) == 50);
    assert(timer_is_expired(1));
    timer_stop(2);
    timer_set_ms(3, 0);
    assert(timer_is_expired(3));
    assert(!timer_is_expired(3));
    timer_set_ms(4, 0);
    timer_set_ms(4, 100); /* Restart clears pending zero-duration event. */
    assert(!timer_is_expired(4));
    now_ms = 250;
    timer_run();
    assert(timer_is_expired(0));
    assert(!timer_is_expired(2));
    assert(timer_get_remaining_ms(4) == 50);
    now_ms = 5000;
    timer_run();
    assert(timer_is_expired(4));
    timer_run();
    assert(!timer_is_expired(4));
    timer_set_ms(0, 0);
    timer_stop(0);
    assert(!timer_is_expired(0));
    now_ms = UINT32_MAX - 20U;
    timer_set_ms(0, 30);
    now_ms = 8;
    timer_run();
    assert(timer_get_remaining_ms(0) == 1);
    now_ms = 9;
    timer_run();
    assert(timer_is_expired(0));
    timer_set_ms(0, 0);
    timer_init();
    assert(!timer_is_expired(0));
    for (unsigned i = MAX_SW_TIMERS; i <= UINT8_MAX; i++) {
        timer_set_ms((uint8_t)i, 1);
        timer_stop((uint8_t)i);
        assert(timer_get_remaining_ms((uint8_t)i) == 0);
        assert(!timer_is_expired((uint8_t)i));
    }
    puts("TMR-11 legacy adapter compatibility PASS (all IDs, invalid IDs, between-poll start, wrap, zero, restart, stop)");
    return 0;
}
