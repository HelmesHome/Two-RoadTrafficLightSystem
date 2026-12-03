#include "traffic_internal.h"
#include "uart_log.h"
#include <stdio.h>

static void mode_auto_enter(FSM *engine, void *context);
static void mode_manual_enter(FSM *engine, void *context);
static void mode_tuning_enter(FSM *engine, void *context);
static void mode_night_enter(FSM *engine, void *context);
static void mode_auto_update(FSM *engine, void *context);
static void mode_manual_update(FSM *engine, void *context);
static void mode_tuning_update(FSM *engine, void *context);
static void mode_night_update(FSM *engine, void *context);
static void mode_exit(FSM *engine, void *context);
/* Six immutable application descriptors; tuning steps share lifecycle callbacks. */
static const FSMState mode_states[6] = {
    {mode_auto_enter, mode_auto_update, mode_exit},
    {mode_manual_enter, mode_manual_update, mode_exit},
    {mode_tuning_enter, mode_tuning_update, mode_exit},
    {mode_tuning_enter, mode_tuning_update, mode_exit},
    {mode_tuning_enter, mode_tuning_update, mode_exit},
    {mode_night_enter, mode_night_update, mode_exit}
};

uint8_t TrafficController_GetMode(const TrafficController *self) {
    if (!self) return 0;
    const FSMState *state = FSM_Current(&self->mode_fsm);
    for (uint8_t i = 0; i < 6; i++) if (state == &mode_states[i]) return i + 1;
    return 0;
}

static void tc_stop_mode_timers(TrafficController *self) {
    SoftwareTimer_Stop(&self->timers[TC_TIMER_AUTO]);
    SoftwareTimer_Stop(&self->timers[TC_TIMER_TUNING_BLINK]);
    SoftwareTimer_Stop(&self->timers[TC_TIMER_ERROR_WAIT]);
    SoftwareTimer_Stop(&self->timers[TC_TIMER_SAVED_MSG]);
    SoftwareTimer_Stop(&self->timers[TC_TIMER_NIGHT_BLINK]);
}
static void mode_exit(FSM *engine, void *context) {
    TrafficController *self = context;
    (void)engine;
    ModeContext *change = &self->change;
    if (change->reason != MODE_ADVANCE) return;
    if (change->previous_mode < 3 || change->previous_mode == 6) {
        tc_clear_buttons(self);
        tc_stop_mode_timers(self);
    } else if (change->previous_mode == 5) {
        tc_clear_buttons(self);
        SoftwareTimer_Stop(&self->timers[TC_TIMER_TUNING_BLINK]);
        SoftwareTimer_Stop(&self->timers[TC_TIMER_ERROR_WAIT]);
        SoftwareTimer_Stop(&self->timers[TC_TIMER_SAVED_MSG]);
    }
}
static void mode_auto_enter(FSM *engine, void *context) {
    TrafficController *self = context;
    (void)engine;
    ModeContext *change = &self->change;
    tc_auto_init(self, 0);
    if (change->reason == MODE_ADVANCE)
        uart_log("[MODE] -> AUTO (R=%02d G=%02d A=%02d)\r\n", self->timing.red, self->timing.green, self->timing.amber);
}
static void mode_manual_enter(FSM *engine, void *context) {
    TrafficController *self = context;
    (void)engine; (void)context;
    tc_manual_init(self, tc_auto_state(self));
    uart_log("[MODE] -> MANUAL (state=%d)\r\n", tc_manual_state(self));
}
static void mode_tuning_enter(FSM *engine, void *context) {
    TrafficController *self = context;
    (void)engine;
    ModeContext *change = &self->change;
    if (change->reason == MODE_TUNE_CORRECTED) {
        tc_tuning_resume_saved(self);
    } else if (change->reason == MODE_ADVANCE && change->previous_mode == 2) {
        tc_tuning_enter_session(self);
        uart_log("[MODE] -> TUNE RED (R=%02d A=%02d G=%02d)\r\n", self->timing.red, self->timing.amber, self->timing.green);
    } else if (change->reason == MODE_ADVANCE) {
        tc_tuning_enter_step(self);
    } else {
        tc_tuning_init(self); /* Retry/rollback/reentry keeps confirmed drafts. */
    }
}
static void mode_night_enter(FSM *engine, void *context) {
    TrafficController *self = context;
    (void)engine; (void)context;
    tc_night_init(self);
    tc_present_update_environment(self);
}
static void mode_auto_update(FSM *engine, void *context) {
    TrafficController *self = context; (void)engine; (void)context; tc_auto_run(self); }
static void mode_manual_update(FSM *engine, void *context) {
    TrafficController *self = context; (void)engine; (void)context; tc_manual_run(self); }
static void mode_tuning_update(FSM *engine, void *context) {
    TrafficController *self = context; (void)engine; (void)context; tc_tuning_run(self); }
static void mode_night_update(FSM *engine, void *context) {
    TrafficController *self = context; (void)engine; (void)context; tc_night_run(self); }

void tc_modes_init(TrafficController *self) {
    if (FSM_Current(&self->mode_fsm) || self->mode_fsm.updating || self->mode_fsm.transitioning) { tc_fail(self); return; }
    self->change = (ModeContext){MODE_STARTUP, 0};
    if (FSM_Init(&self->mode_fsm, &mode_states[0], self) != FSM_OK) tc_fail(self);
}

bool TrafficController_Transition(TrafficController *self, uint8_t destination, ModeChange reason) {
    if (!self || !self->initialized || self->faulted) return false;
    uint8_t source = TrafficController_GetMode(self);
    bool tuning = source >= 3 && source <= 5;
    bool valid = source && destination >= 1 && destination <= 6;
    switch (reason) {
        case MODE_ADVANCE: valid = valid && destination == (source == 6 ? 1 : source + 1); break;
        case MODE_TUNE_EDIT:
        case MODE_TUNE_ROLLBACK: valid = valid && tuning && destination == 3; break;
        case MODE_TUNE_CORRECTED:
        case MODE_REENTER: valid = valid && tuning && destination == source; break;
        default: valid = false; break;
    }
    if (!valid || self->mode_fsm.transitioning) { tc_fail(self); return false; }
    self->change = (ModeContext){reason, source};
    FSMStatus status = source == destination ? FSM_Reenter(&self->mode_fsm)
                                             : FSM_Transition(&self->mode_fsm, &mode_states[destination - 1]);
    if (status != FSM_OK || self->faulted) { tc_fail(self); return false; }
    return true;
}

void tc_modes_run(TrafficController *self) {
    if (self->mode_fsm.updating || self->mode_fsm.transitioning) { tc_fail(self); return; }
    uint8_t mode = TrafficController_GetMode(self);
    if (!mode) {
        /* Unknown/uninitialized descriptor: never dereference an unknown state.
         * Quiescent fail-safe recovery starts Auto once, without an update. */
        tc_set_pair(self, TL_PAIR_ALL_RED);
        tc_clear_buttons(self);
        tc_stop_mode_timers(self);
        self->mode_fsm = (FSM)FSM_INITIALIZER;
        tc_modes_init(self);
        return;
    }
    if ((mode < 3 || mode == 6) && (Button_ConsumeEvent(&self->buttons[0], BUTTON_EVENT_PRESS) != 0)) {
        if (!TrafficController_Transition(self, mode == 6 ? 1 : mode + 1, MODE_ADVANCE)) return;
    }
    /* Explicit application dispatch preserves global-transition same-call work.
     * Tuning transitions happen INSIDE Update and never dispatch destination. */
    if (FSM_Update(&self->mode_fsm) != FSM_OK) tc_fail(self);
}
