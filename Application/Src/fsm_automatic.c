#include "traffic_internal.h"
#include "uart_log.h"
#include <stdio.h>

static void tc_auto_apply_outputs(TrafficController *self, uint8_t restart_amber_clock) {
    switch (self->automatic.state) {
        case AUTO_RED_GREEN: tc_set_pair(self, TL_PAIR_RED_GREEN); break;
        case AUTO_RED_AMBER: tc_set_pair(self, TL_PAIR_RED_AMBER); break;
        case AUTO_GREEN_RED: tc_set_pair(self, TL_PAIR_GREEN_RED); break;
        case AUTO_AMBER_RED: tc_set_pair(self, TL_PAIR_AMBER_RED); break;
        case AUTO_INIT:
        default:             tc_set_pair(self, TL_PAIR_ALL_RED); break;
    }
    if (restart_amber_clock) self->automatic.started_ms = tc_now(self);
    tc_present_update_traffic_info(self, 1, self->automatic.count1, self->automatic.count2);
}

static void tc_auto_ensure_valid_durations(TrafficController *self) {
    if (self->timing.amber < 1 || self->timing.green < 1 || self->timing.red > 99 ||
        self->timing.red != (self->timing.green + self->timing.amber)) {
        self->timing.red = 5;
        self->timing.amber = 2;
        self->timing.green = 3;
    }
}

int tc_auto_state(TrafficController *self) {
    return (int)self->automatic.state;
}

void tc_auto_init(TrafficController *self, int current_man_state) {
    tc_auto_ensure_valid_durations(self);

    if (current_man_state >= 1 && current_man_state <= 4) {
        self->automatic.state = (Auto_State)current_man_state;
    } else {
        self->automatic.state = AUTO_RED_GREEN;
    }

    switch (self->automatic.state) {
        case AUTO_RED_GREEN:
            self->automatic.count1 = self->timing.red;
            self->automatic.count2 = self->timing.green;
            break;
        case AUTO_RED_AMBER:
            self->automatic.count1 = self->timing.amber;
            self->automatic.count2 = self->timing.amber;
            break;
        case AUTO_GREEN_RED:
            self->automatic.count1 = self->timing.green;
            self->automatic.count2 = self->timing.red;
            break;
        case AUTO_AMBER_RED:
            self->automatic.count1 = self->timing.amber;
            self->automatic.count2 = self->timing.amber;
            break;
        case AUTO_INIT:
        default:
            self->automatic.state = AUTO_RED_GREEN;
            self->automatic.count1 = self->timing.red;
            self->automatic.count2 = self->timing.green;
            break;
    }

    SoftwareTimer_Stop(&self->timers[TC_TIMER_AUTO]);
    self->automatic.started_ms = tc_now(self);
    tc_auto_apply_outputs(self, self->automatic.state == AUTO_RED_AMBER || self->automatic.state == AUTO_AMBER_RED);
}

static uint32_t tc_auto_phase_ms(TrafficController *self) {
    return (uint32_t)((self->automatic.state == AUTO_RED_GREEN || self->automatic.state == AUTO_GREEN_RED)
                      ? self->timing.green : self->timing.amber) * 1000U;
}

void tc_auto_run(TrafficController *self) {
    if (self->automatic.state < AUTO_RED_GREEN || self->automatic.state > AUTO_AMBER_RED) {
        tc_auto_init(self, 0);
        return;
    }
    uint8_t entering_amber = 0;
    uint32_t now = tc_now(self);
    uint32_t duration = tc_auto_phase_ms(self);
    uint32_t elapsed = now - self->automatic.started_ms;
    if (elapsed >= duration) {
        uint32_t late = elapsed - duration;
        self->automatic.state = (self->automatic.state == AUTO_AMBER_RED) ? AUTO_RED_GREEN : self->automatic.state + 1;
        entering_amber = (self->automatic.state == AUTO_RED_AMBER || self->automatic.state == AUTO_AMBER_RED);
        self->automatic.started_ms = (!entering_amber && late < 10U)
                           ? self->automatic.started_ms + duration : now;
        elapsed = now - self->automatic.started_ms;
        duration = tc_auto_phase_ms(self);
    }
    int remaining = (int)((duration - elapsed + 999U) / 1000U);
    switch (self->automatic.state) {
        case AUTO_RED_GREEN:
            self->automatic.count1 = remaining + self->timing.amber; self->automatic.count2 = remaining; break;
        case AUTO_GREEN_RED:
            self->automatic.count1 = remaining; self->automatic.count2 = remaining + self->timing.amber; break;
        default:
            self->automatic.count1 = self->automatic.count2 = remaining; break;
    }
    tc_auto_apply_outputs(self, entering_amber);
}
