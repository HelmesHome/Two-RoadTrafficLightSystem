#include "traffic_internal.h"
#include "uart_log.h"
#include <stdio.h>

static void tc_manual_apply_outputs(TrafficController *self) {
    switch (self->manual.state) {
        case MAN_RED_GREEN: tc_set_pair(self, TL_PAIR_RED_GREEN); break;
        case MAN_RED_AMBER: tc_set_pair(self, TL_PAIR_RED_AMBER); break;
        case MAN_GREEN_RED: tc_set_pair(self, TL_PAIR_GREEN_RED); break;
        case MAN_AMBER_RED: tc_set_pair(self, TL_PAIR_AMBER_RED); break;
        case MAN_INIT:
        default:            tc_set_pair(self, TL_PAIR_ALL_RED); break;
    }
    tc_present_update_traffic_info(self, 2, (int)self->manual.state, 0);
}

void tc_manual_init(TrafficController *self, int current_auto_state) {
    if (current_auto_state >= 1 && current_auto_state <= 4) {
        self->manual.state = (Manual_State)current_auto_state;
    } else {
        self->manual.state = MAN_RED_GREEN;
    }
    tc_manual_apply_outputs(self);
}

int tc_manual_state(TrafficController *self) {
    return (int)self->manual.state;
}

void tc_manual_run(TrafficController *self) {
    if ((Button_ConsumeEvent(&self->buttons[1], BUTTON_EVENT_PRESS) != 0) == 1) {
        switch (self->manual.state) {
            case MAN_RED_GREEN: self->manual.state = MAN_RED_AMBER; break;
            case MAN_RED_AMBER: self->manual.state = MAN_GREEN_RED; break;
            case MAN_GREEN_RED: self->manual.state = MAN_AMBER_RED; break;
            case MAN_AMBER_RED: self->manual.state = MAN_RED_GREEN; break;
            case MAN_INIT:
            default:            self->manual.state = MAN_RED_GREEN; break;
        }
        uart_log("[MAN] -> phase %d\r\n", (int)self->manual.state);
    }

    tc_manual_apply_outputs(self);
}
