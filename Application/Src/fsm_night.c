#include "traffic_internal.h"
#include "uart_log.h"
#include <stdio.h>

#define NIGHT_BLINK_MS 500
void tc_night_init(TrafficController *self) {
    self->night.submode = NIGHT_SUB_BLINK_AMBER;
    self->night.blink_on = 1;
    SoftwareTimer_Start(&self->timers[TC_TIMER_NIGHT_BLINK], NIGHT_BLINK_MS, tc_now(self));
    tc_set_pair(self, TL_PAIR_ALL_AMBER);
    tc_present_update_traffic_info(self, 6, (int)self->night.submode, 0);
    uart_log("[MODE] -> NIGHT (BLINK AMBER)\r\n");
}

void tc_night_run(TrafficController *self) {
    /* Consume unused buttons */
    (void)(Button_ConsumeEvent(&self->buttons[2], BUTTON_EVENT_PRESS) != 0);
    (void)(Button_ConsumeEvent(&self->buttons[3], BUTTON_EVENT_PRESS) != 0);
    (void)(Button_ConsumeEvent(&self->buttons[1], BUTTON_EVENT_HOLD | BUTTON_EVENT_REPEAT) != 0);
    (void)(Button_ConsumeEvent(&self->buttons[2], BUTTON_EVENT_HOLD | BUTTON_EVENT_REPEAT) != 0);
    (void)(Button_ConsumeEvent(&self->buttons[3], BUTTON_EVENT_HOLD | BUTTON_EVENT_REPEAT) != 0);

    /* BTN_2 toggles between Night Blinking Amber and Warning All-Red */
    if ((Button_ConsumeEvent(&self->buttons[1], BUTTON_EVENT_PRESS) != 0) == 1) {
        self->night.submode = (self->night.submode == NIGHT_SUB_BLINK_AMBER)
                            ? NIGHT_SUB_WARN_RED
                            : NIGHT_SUB_BLINK_AMBER;
        self->night.blink_on = 1;
        SoftwareTimer_Start(&self->timers[TC_TIMER_NIGHT_BLINK], NIGHT_BLINK_MS, tc_now(self));

        if (self->night.submode == NIGHT_SUB_BLINK_AMBER) {
            tc_set_pair(self, TL_PAIR_ALL_AMBER);
            uart_log("[NIGHT] -> BLINK AMBER\r\n");
        } else {
            SoftwareTimer_Stop(&self->timers[TC_TIMER_NIGHT_BLINK]);
            tc_set_pair(self, TL_PAIR_ALL_RED);
            uart_log("[NIGHT] -> WARN ALL-RED\r\n");
        }
        tc_present_update_traffic_info(self, 6, (int)self->night.submode, 0);
        return;
    }

    if (self->night.submode == NIGHT_SUB_BLINK_AMBER) {
        if (SoftwareTimer_ConsumeExpiry(&self->timers[TC_TIMER_NIGHT_BLINK])) {
            self->night.blink_on = (uint8_t)(1U - self->night.blink_on);
            SoftwareTimer_Start(&self->timers[TC_TIMER_NIGHT_BLINK], NIGHT_BLINK_MS, tc_now(self));
            tc_set_pair(self, self->night.blink_on ? TL_PAIR_ALL_AMBER : TL_PAIR_OFF);
        }
    } else {
        tc_set_pair(self, TL_PAIR_ALL_RED);
    }
}
