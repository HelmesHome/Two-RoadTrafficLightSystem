#include "global.h"
#include "reusable_fsm.h"
#include "button.h"
#include "fsm_automatic.h"
#include "fsm_manual.h"
#include "fsm_night.h"
#include "fsm_tuning.h"
#include "lcd.h"
#include "software_timer.h"
#include "traffic_light.h"
#include "uart_log.h"

int red_duration = 5;
int amber_duration = 2;
int green_duration = 3;

typedef struct { ModeChange reason; uint8_t previous_mode; } ModeContext;
static FSM mode_fsm = FSM_INITIALIZER;
static ModeContext mode_context;
static void mode_auto_enter(FSM *self, void *context);
static void mode_manual_enter(FSM *self, void *context);
static void mode_tuning_enter(FSM *self, void *context);
static void mode_night_enter(FSM *self, void *context);
static void mode_auto_update(FSM *self, void *context);
static void mode_manual_update(FSM *self, void *context);
static void mode_tuning_update(FSM *self, void *context);
static void mode_night_update(FSM *self, void *context);
static void mode_exit(FSM *self, void *context);
/* Six immutable application descriptors; tuning steps share lifecycle callbacks. */
static const FSMState mode_states[6] = {
    {mode_auto_enter, mode_auto_update, mode_exit},
    {mode_manual_enter, mode_manual_update, mode_exit},
    {mode_tuning_enter, mode_tuning_update, mode_exit},
    {mode_tuning_enter, mode_tuning_update, mode_exit},
    {mode_tuning_enter, mode_tuning_update, mode_exit},
    {mode_night_enter, mode_night_update, mode_exit}
};

uint8_t fsm_global_mode(void) {
    const FSMState *state = FSM_Current(&mode_fsm);
    for (uint8_t i = 0; i < 6; i++) if (state == &mode_states[i]) return i + 1;
    return 0;
}
static void mode_fail(void) { traffic_set_pair(TL_PAIR_ALL_RED); Error_Handler(); }
static void stop_mode_timers(void) {
    timer_stop(TIMER_AUTO);
    timer_stop(TIMER_TUNING_BLINK);
    timer_stop(TIMER_ERROR_WAIT);
    timer_stop(TIMER_SAVED_MSG);
    timer_stop(TIMER_NIGHT_BLINK);
}
static void mode_exit(FSM *self, void *context) {
    (void)self;
    ModeContext *change = context;
    if (change->reason != MODE_ADVANCE) return;
    if (change->previous_mode < 3 || change->previous_mode == 6) {
        button_clear_all();
        stop_mode_timers();
    } else if (change->previous_mode == 5) {
        button_clear_all();
        timer_stop(TIMER_TUNING_BLINK);
        timer_stop(TIMER_ERROR_WAIT);
        timer_stop(TIMER_SAVED_MSG);
    }
}
static void mode_auto_enter(FSM *self, void *context) {
    (void)self;
    ModeContext *change = context;
    fsm_automatic_init(0);
    if (change->reason == MODE_ADVANCE)
        uart_log("[MODE] -> AUTO (R=%02d G=%02d A=%02d)\r\n", red_duration, green_duration, amber_duration);
}
static void mode_manual_enter(FSM *self, void *context) {
    (void)self; (void)context;
    fsm_manual_init(get_auto_state());
    uart_log("[MODE] -> MANUAL (state=%d)\r\n", get_manual_state());
}
static void mode_tuning_enter(FSM *self, void *context) {
    (void)self;
    ModeContext *change = context;
    if (change->reason == MODE_TUNE_CORRECTED) {
        fsm_tuning_resume_saved();
    } else if (change->reason == MODE_ADVANCE && change->previous_mode == 2) {
        fsm_tuning_enter_session();
        uart_log("[MODE] -> TUNE RED (R=%02d A=%02d G=%02d)\r\n", red_duration, amber_duration, green_duration);
    } else if (change->reason == MODE_ADVANCE) {
        fsm_tuning_enter_step();
    } else {
        fsm_tuning_init(); /* Retry/rollback/reentry keeps confirmed drafts. */
    }
}
static void mode_night_enter(FSM *self, void *context) {
    (void)self; (void)context;
    fsm_night_init();
    LCD_Update_Environment();
}
static void mode_auto_update(FSM *self, void *context) { (void)self; (void)context; fsm_automatic_run(); }
static void mode_manual_update(FSM *self, void *context) { (void)self; (void)context; fsm_manual_run(); }
static void mode_tuning_update(FSM *self, void *context) { (void)self; (void)context; fsm_tuning_run(); }
static void mode_night_update(FSM *self, void *context) { (void)self; (void)context; fsm_night_run(); }

void fsm_global_init(void) {
    if (FSM_Current(&mode_fsm) || mode_fsm.updating || mode_fsm.transitioning) { mode_fail(); return; }
    mode_context = (ModeContext){MODE_STARTUP, 0};
    if (FSM_Init(&mode_fsm, &mode_states[0], &mode_context) != FSM_OK) mode_fail();
}

bool fsm_global_transition(uint8_t destination, ModeChange reason) {
    uint8_t source = fsm_global_mode();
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
    if (!valid || mode_fsm.transitioning) { mode_fail(); return false; }
    mode_context = (ModeContext){reason, source};
    FSMStatus status = source == destination ? FSM_Reenter(&mode_fsm)
                                             : FSM_Transition(&mode_fsm, &mode_states[destination - 1]);
    if (status != FSM_OK) { mode_fail(); return false; }
    return true;
}

void fsm_global_run(void) {
    if (mode_fsm.updating || mode_fsm.transitioning) { mode_fail(); return; }
    uint8_t mode = fsm_global_mode();
    if (!mode) {
        /* Unknown/uninitialized descriptor: never dereference an unknown state.
         * Quiescent fail-safe recovery starts Auto once, without an update. */
        traffic_set_pair(TL_PAIR_ALL_RED);
        button_clear_all();
        stop_mode_timers();
        mode_fsm = (FSM)FSM_INITIALIZER;
        fsm_global_init();
        return;
    }
    if ((mode < 3 || mode == 6) && is_button_pressed(0)) {
        if (!fsm_global_transition(mode == 6 ? 1 : mode + 1, MODE_ADVANCE)) return;
    }
    /* Explicit application dispatch preserves global-transition same-call work.
     * Tuning transitions happen INSIDE Update and never dispatch destination. */
    if (FSM_Update(&mode_fsm) != FSM_OK) mode_fail();
}
