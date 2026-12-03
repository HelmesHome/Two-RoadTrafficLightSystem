#include "traffic_internal.h"
#include "uart_log.h"
#include <stdio.h>

#define TUNE_MIN_DURATION 1
#define TUNE_MAX_DURATION 99
#define TUNE_BLINK_MS 250
#define TUNE_ERROR_WAIT_MS 10000
#define TUNE_SAVED_MSG_MS 1000
static void tc_tuning_apply_lights(TrafficController *self, uint8_t mode, uint8_t on) {
    if (mode == 3) {
        tc_set_pair(self, on ? TL_PAIR_ALL_RED : TL_PAIR_OFF);
    } else if (mode == 4) {
        tc_set_pair(self, on ? TL_PAIR_ALL_AMBER : TL_PAIR_OFF);
    } else if (mode == 5) {
        tc_set_pair(self, on ? TL_PAIR_TUNE_GREEN_ON : TL_PAIR_TUNE_GREEN_OFF);
    } else {
        tc_set_pair(self, TL_PAIR_OFF);
    }
}

static int * tc_tuning_get_draft_ptr(TrafficController *self, uint8_t mode) {
    if (mode == 3) return &self->tuning.draft_red;
    if (mode == 4) return &self->tuning.draft_amber;
    if (mode == 5) return &self->tuning.draft_green;
    return &self->tuning.draft_red;
}

static void tc_tuning_show_current_edit(TrafficController *self) {
    int r = (TrafficController_GetMode(self) == 3) ? self->tuning.edit_val : self->tuning.draft_red;
    int a = (TrafficController_GetMode(self) == 4) ? self->tuning.edit_val : self->tuning.draft_amber;
    int g = (TrafficController_GetMode(self) == 5) ? self->tuning.edit_val : self->tuning.draft_green;
    tc_present_show_tuning_drafts(self, TrafficController_GetMode(self), r, a, g);
}

static void tc_tuning_reset_drafts_from_active(TrafficController *self) {
    self->tuning.draft_red = self->timing.red;
    self->tuning.draft_amber = self->timing.amber;
    self->tuning.draft_green = self->timing.green;
}

static uint8_t tuning_valid(int r, int g, int a) {
    return r >= 1 && r <= 99 && g >= 1 && g <= 99 &&
           a >= 1 && a <= 99 && r == g + a;
}

static void tc_tuning_commit_drafts(TrafficController *self, int new_r, int new_g, int new_a) {
    if (!tuning_valid(new_r, new_g, new_a)) return;
    self->timing.red = new_r;
    self->timing.green = new_g;
    self->timing.amber = new_a;
    self->tuning.draft_red = new_r;
    self->tuning.draft_green = new_g;
    self->tuning.draft_amber = new_a;
}

static void tc_tuning_exit_to_night(TrafficController *self) {
    (void)TrafficController_Transition(self, 6, MODE_ADVANCE);
}

static void tc_tuning_enter_error_wait(TrafficController *self, uint8_t can_fix, int new_r, int new_g, int new_a) {
    self->tuning.err_return_mode = TrafficController_GetMode(self);
    self->tuning.err_can_auto_fix = can_fix;
    self->tuning.pending_red = new_r;
    self->tuning.pending_green = new_g;
    self->tuning.pending_amber = new_a;

    self->tuning.substate = TUNE_STATE_ERROR_WAIT;
    tc_set_pair(self, TL_PAIR_ALL_RED);
    SoftwareTimer_Start(&self->timers[TC_TIMER_ERROR_WAIT], TUNE_ERROR_WAIT_MS, tc_now(self));
    tc_present_show_tuning_recovery(self, self->tuning.err_reason, 10, self->tuning.err_can_auto_fix);
    uart_log("[TUNE] %s -> wait 10s\r\n", self->tuning.err_reason);
}

static void tc_tuning_enter_saved_all(TrafficController *self) {
    self->tuning.substate = TUNE_STATE_SAVED;
    SoftwareTimer_Start(&self->timers[TC_TIMER_SAVED_MSG], TUNE_SAVED_MSG_MS, tc_now(self));
    tc_present_show_tuning_saved(self, (uint8_t)self->timing.red, (uint8_t)self->timing.green, (uint8_t)self->timing.amber);
}

static void tc_tuning_enter_step_confirmed(TrafficController *self, uint8_t mode, int val) {
    self->tuning.substate = TUNE_STATE_SAVED;
    SoftwareTimer_Start(&self->timers[TC_TIMER_SAVED_MSG], TUNE_SAVED_MSG_MS, tc_now(self));
    tc_present_show_tuning_step_confirmed(self, mode, val);
}

static void tc_tuning_validate_final(TrafficController *self) {
    if (self->tuning.draft_green >= TUNE_MIN_DURATION &&
        self->tuning.draft_amber >= TUNE_MIN_DURATION &&
        self->tuning.draft_red <= TUNE_MAX_DURATION &&
        self->tuning.draft_red == (self->tuning.draft_green + self->tuning.draft_amber)) {
        tc_tuning_commit_drafts(self, self->tuning.draft_red, self->tuning.draft_green, self->tuning.draft_amber);
        uart_log("[TUNE] Saved R=%02d G=%02d A=%02d\r\n",
                 self->timing.red, self->timing.green, self->timing.amber);
        tc_tuning_enter_saved_all(self);
        return;
    }

    /* Compare red against green + amber:
       - If red < green + amber: auto-fix updates red = green + amber (if <= 99)
       - Else (red > green + amber): auto-fix updates green = red - amber (if red > amber) */
    if (self->tuning.draft_red < (self->tuning.draft_green + self->tuning.draft_amber)) {
        int new_red = self->tuning.draft_green + self->tuning.draft_amber;
        if (self->tuning.draft_green >= TUNE_MIN_DURATION &&
            self->tuning.draft_amber >= TUNE_MIN_DURATION &&
            new_red <= TUNE_MAX_DURATION) {
            snprintf(self->tuning.err_reason, sizeof(self->tuning.err_reason),
                     "ERR R%02d!=G%02d+A%02d", self->tuning.draft_red, self->tuning.draft_green, self->tuning.draft_amber);
            tc_tuning_enter_error_wait(self, 1, new_red, self->tuning.draft_green, self->tuning.draft_amber);
        } else {
            snprintf(self->tuning.err_reason, sizeof(self->tuning.err_reason),
                     "ERR G%02d+A%02d>99", self->tuning.draft_green, self->tuning.draft_amber);
            tc_tuning_enter_error_wait(self, 0, self->timing.red, self->timing.green, self->timing.amber);
        }
    } else {
        if (self->tuning.draft_red > self->tuning.draft_amber && self->tuning.draft_red <= TUNE_MAX_DURATION) {
            snprintf(self->tuning.err_reason, sizeof(self->tuning.err_reason),
                     "ERR R%02d!=G%02d+A%02d", self->tuning.draft_red, self->tuning.draft_green, self->tuning.draft_amber);
            tc_tuning_enter_error_wait(self, 1, self->tuning.draft_red, self->tuning.draft_red - self->tuning.draft_amber, self->tuning.draft_amber);
        } else {
            snprintf(self->tuning.err_reason, sizeof(self->tuning.err_reason),
                     "ERR R%02d <= A%02d", self->tuning.draft_red, self->tuning.draft_amber);
            tc_tuning_enter_error_wait(self, 0, self->timing.red, self->timing.green, self->timing.amber);
        }
    }
}

/* Entry variants are selected only by the operating-mode controller. */
void tc_tuning_enter_step(TrafficController *self) {
    uart_log("[MODE] -> %s (R=%02d A=%02d G=%02d)\r\n",
             (TrafficController_GetMode(self) == 4) ? "TUNE YELLOW" : "TUNE GREEN",
             self->tuning.draft_red, self->tuning.draft_amber, self->tuning.draft_green);
    tc_tuning_init(self);
}

void tc_tuning_resume_saved(TrafficController *self) {
    self->tuning.edit_val = *tc_tuning_get_draft_ptr(self, TrafficController_GetMode(self));
    self->tuning.led_toggle = 1;
    SoftwareTimer_Start(&self->timers[TC_TIMER_TUNING_BLINK], TUNE_BLINK_MS, tc_now(self));
    tc_tuning_apply_lights(self, TrafficController_GetMode(self), self->tuning.led_toggle);
    tc_tuning_enter_saved_all(self);
    tc_present_update_environment(self);
}

void tc_tuning_enter_session(TrafficController *self) {
    tc_tuning_reset_drafts_from_active(self);
    tc_tuning_init(self);
}

void tc_tuning_init(TrafficController *self) {
    tc_clear_buttons(self);
    self->tuning.substate = TUNE_STATE_EDIT;
    SoftwareTimer_Stop(&self->timers[TC_TIMER_ERROR_WAIT]);
    SoftwareTimer_Stop(&self->timers[TC_TIMER_SAVED_MSG]);

    self->tuning.edit_val = *tc_tuning_get_draft_ptr(self, TrafficController_GetMode(self));
    self->tuning.led_toggle = 1;
    SoftwareTimer_Start(&self->timers[TC_TIMER_TUNING_BLINK], TUNE_BLINK_MS, tc_now(self));
    tc_tuning_apply_lights(self, TrafficController_GetMode(self), self->tuning.led_toggle);
    tc_tuning_show_current_edit(self);
}

uint8_t tc_tuning_is_error_wait(TrafficController *self) {
    return (self->tuning.substate == TUNE_STATE_ERROR_WAIT) ? 1 : 0;
}

void tc_tuning_run(TrafficController *self) {
    if (self->tuning.substate == TUNE_STATE_ERROR_WAIT) {
        tc_set_pair(self, TL_PAIR_ALL_RED);

        /* Consume unrelated button events so they cannot fire later */
        (void)(Button_ConsumeEvent(&self->buttons[1], BUTTON_EVENT_PRESS) != 0);
        (void)(Button_ConsumeEvent(&self->buttons[2], BUTTON_EVENT_PRESS) != 0);
        (void)(Button_ConsumeEvent(&self->buttons[3], BUTTON_EVENT_PRESS) != 0);
        (void)(Button_ConsumeEvent(&self->buttons[0], BUTTON_EVENT_HOLD | BUTTON_EVENT_REPEAT) != 0);
        (void)(Button_ConsumeEvent(&self->buttons[1], BUTTON_EVENT_HOLD | BUTTON_EVENT_REPEAT) != 0);
        (void)(Button_ConsumeEvent(&self->buttons[2], BUTTON_EVENT_HOLD | BUTTON_EVENT_REPEAT) != 0);
        (void)(Button_ConsumeEvent(&self->buttons[3], BUTTON_EVENT_HOLD | BUTTON_EVENT_REPEAT) != 0);

        /* Button 1 (index 0) takes priority: return to TUNE RED (Mode 3) keeping all 3 drafts */
        if ((Button_ConsumeEvent(&self->buttons[0], BUTTON_EVENT_PRESS) != 0) == 1) {
            uart_log("[TUNE] BTN1 -> TUNE RED (kept R=%02d A=%02d G=%02d)\r\n",
                     self->tuning.draft_red, self->tuning.draft_amber, self->tuning.draft_green);
            if (!TrafficController_Transition(self, 3, MODE_TUNE_EDIT)) return;
            tc_present_show_tuning_manual(self);
            return;
        }

        if (SoftwareTimer_ConsumeExpiry(&self->timers[TC_TIMER_ERROR_WAIT])) {
            if (self->tuning.err_can_auto_fix && tuning_valid(self->tuning.pending_red, self->tuning.pending_green, self->tuning.pending_amber)) {
                tc_tuning_commit_drafts(self, self->tuning.pending_red, self->tuning.pending_green, self->tuning.pending_amber);
                uart_log("[TUNE] Auto-fix -> R=%02d G=%02d A=%02d\r\n",
                         self->timing.red, self->timing.green, self->timing.amber);
                if (!TrafficController_Transition(self, self->tuning.err_return_mode, MODE_TUNE_CORRECTED)) return;
            } else {
                /* Impossible case: retain previous valid active config and reset drafts */
                tc_tuning_reset_drafts_from_active(self);
                uart_log("[TUNE] Impossible -> revert R=%02d G=%02d A=%02d\r\n",
                         self->timing.red, self->timing.green, self->timing.amber);
                if (!TrafficController_Transition(self, 3, MODE_TUNE_ROLLBACK)) return;
                tc_present_update_environment(self);
            }
            return;
        }

        uint32_t rem_ms = SoftwareTimer_Remaining(&self->timers[TC_TIMER_ERROR_WAIT]);
        uint8_t rem_sec = (uint8_t)((rem_ms + 999U) / 1000U);
        if (rem_sec < 1) rem_sec = 1;
        if (rem_sec > 10) rem_sec = 10;
        tc_present_show_tuning_recovery(self, self->tuning.err_reason, rem_sec, self->tuning.err_can_auto_fix);
        return;
    }

    /* Blink lights during TUNE_STATE_EDIT and TUNE_STATE_SAVED */
    if (SoftwareTimer_ConsumeExpiry(&self->timers[TC_TIMER_TUNING_BLINK])) {
        self->tuning.led_toggle = (uint8_t)(1U - self->tuning.led_toggle);
        SoftwareTimer_Start(&self->timers[TC_TIMER_TUNING_BLINK], TUNE_BLINK_MS, tc_now(self));
        tc_tuning_apply_lights(self, TrafficController_GetMode(self), self->tuning.led_toggle);
    }

    uint8_t mode_btn = (Button_ConsumeEvent(&self->buttons[0], BUTTON_EVENT_PRESS) != 0);
    uint8_t inc = (uint8_t)((Button_ConsumeEvent(&self->buttons[1], BUTTON_EVENT_PRESS) != 0) | (Button_ConsumeEvent(&self->buttons[1], BUTTON_EVENT_HOLD | BUTTON_EVENT_REPEAT) != 0));
    uint8_t dec = (uint8_t)((Button_ConsumeEvent(&self->buttons[2], BUTTON_EVENT_PRESS) != 0) | (Button_ConsumeEvent(&self->buttons[2], BUTTON_EVENT_HOLD | BUTTON_EVENT_REPEAT) != 0));
    uint8_t save = (Button_ConsumeEvent(&self->buttons[3], BUTTON_EVENT_PRESS) != 0);
    (void)(Button_ConsumeEvent(&self->buttons[0], BUTTON_EVENT_HOLD | BUTTON_EVENT_REPEAT) != 0);
    (void)(Button_ConsumeEvent(&self->buttons[3], BUTTON_EVENT_HOLD | BUTTON_EVENT_REPEAT) != 0); /* Save and Mode are single-press only */

    if (self->tuning.substate == TUNE_STATE_SAVED) {
        if (mode_btn) {
            if (TrafficController_GetMode(self) < 5) {
                (void)TrafficController_Transition(self, TrafficController_GetMode(self) + 1, MODE_ADVANCE);
            } else {
                tc_tuning_exit_to_night(self);
            }
            return;
        }
        if (inc || dec || save) {
            SoftwareTimer_Stop(&self->timers[TC_TIMER_SAVED_MSG]);
            self->tuning.substate = TUNE_STATE_EDIT;
        } else if (SoftwareTimer_ConsumeExpiry(&self->timers[TC_TIMER_SAVED_MSG])) {
            self->tuning.substate = TUNE_STATE_EDIT;
            tc_tuning_show_current_edit(self);
            return;
        } else {
            return;
        }
    }

    /* BTN_1 (Mode): advance WITHOUT saving unconfirmed edit_val */
    if (mode_btn) {
        if (TrafficController_GetMode(self) < 5) {
            (void)TrafficController_Transition(self, TrafficController_GetMode(self) + 1, MODE_ADVANCE);
        } else {
            tc_tuning_exit_to_night(self);
        }
        return;
    }

    /* TUNE_STATE_EDIT */
    if (inc && !dec) {
        if (self->tuning.edit_val < TUNE_MAX_DURATION) {
            self->tuning.edit_val++;
        }
    } else if (dec && !inc) {
        if (self->tuning.edit_val > TUNE_MIN_DURATION) {
            self->tuning.edit_val--;
        }
    }

    /* BTN_4 (Save): ONLY Save confirms edit_val into session draft */
    if (save) {
        if (TrafficController_GetMode(self) == 3) {
            self->tuning.draft_red = self->tuning.edit_val;
            uart_log("[TUNE] Confirm RED=%02d\r\n", self->tuning.draft_red);
            tc_tuning_enter_step_confirmed(self, 3, self->tuning.draft_red);
            return;
        } else if (TrafficController_GetMode(self) == 4) {
            self->tuning.draft_amber = self->tuning.edit_val;
            if (self->tuning.draft_red < self->tuning.draft_amber) {
                snprintf(self->tuning.err_reason, sizeof(self->tuning.err_reason),
                         "ERR R%02d < A%02d", self->tuning.draft_red, self->tuning.draft_amber);
                tc_tuning_enter_error_wait(self, 0, self->timing.red, self->timing.green, self->timing.amber);
                return;
            }
            uart_log("[TUNE] Confirm AMB=%02d\r\n", self->tuning.draft_amber);
            tc_tuning_enter_step_confirmed(self, 4, self->tuning.draft_amber);
            return;
        } else if (TrafficController_GetMode(self) == 5) {
            self->tuning.draft_green = self->tuning.edit_val;
            tc_tuning_validate_final(self);
            return;
        }
    }

    tc_tuning_show_current_edit(self);
}
