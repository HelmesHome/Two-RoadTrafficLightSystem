#ifndef TRAFFIC_CONTROLLER_H
#define TRAFFIC_CONTROLLER_H
#include "reusable_fsm.h"
#include "reusable_scheduler.h"
#include "reusable_button.h"
#include "sw_timer.h"
#include "reusable_dht20.h"
#include "reusable_lcd1602.h"
#include "traffic_pair.h"

typedef struct { int red,green,amber; } TrafficTiming;
typedef enum { AUTO_INIT=0,AUTO_RED_GREEN,AUTO_RED_AMBER,AUTO_GREEN_RED,AUTO_AMBER_RED } Auto_State;
typedef enum { MAN_INIT=0,MAN_RED_GREEN,MAN_RED_AMBER,MAN_GREEN_RED,MAN_AMBER_RED } Manual_State;
typedef enum { TUNE_STATE_EDIT=0,TUNE_STATE_ERROR_WAIT,TUNE_STATE_SAVED } Tuning_SubState;
typedef enum { NIGHT_SUB_BLINK_AMBER=0,NIGHT_SUB_WARN_RED } Night_SubMode;
typedef enum { MODE_STARTUP=0,MODE_ADVANCE,MODE_TUNE_EDIT,MODE_TUNE_ROLLBACK,MODE_TUNE_CORRECTED,MODE_REENTER } ModeChange;
typedef enum { TC_TIMER_AUTO=0,TC_TIMER_TUNING_BLINK,TC_TIMER_ERROR_WAIT,TC_TIMER_SAVED_MSG,TC_TIMER_NIGHT_BLINK,TC_TIMER_COUNT } TrafficTimer;
typedef struct { Auto_State state;int count1,count2;uint32_t started_ms; } AutomaticContext;
typedef struct { Manual_State state; } ManualContext;
typedef struct {
    Tuning_SubState substate;
    int draft_red,draft_green,draft_amber,edit_val;
    uint8_t led_toggle,err_return_mode,err_can_auto_fix;
    char err_reason[17];
    int pending_red,pending_green,pending_amber;
} TuningContext;
typedef struct { Night_SubMode submode;uint8_t blink_on; } NightContext;
typedef struct { uint32_t manual_notice_until;uint8_t manual_notice; } TrafficPresenter;
typedef struct { ModeChange reason;uint8_t previous_mode; } ModeContext;
typedef struct {
    Clock clock;DelayProvider init_delay;I2CBus bus;DigitalInput inputs[4];
    TrafficPairOutput output;Scheduler *scheduler;TrafficTiming timing;
    uint32_t sensor_timeout_ms,display_timeout_ms,display_retry_ms;
    uint32_t hold_samples,repeat_samples;
    uint16_t debounce_samples,poll_ms;
    uint8_t sensor_address,display_address;
    bool active_low,repeat_enabled;
} TrafficControllerConfig;
typedef struct {
    FSM mode_fsm;ModeContext change;TrafficTiming timing;
    AutomaticContext automatic;ManualContext manual;TuningContext tuning;NightContext night;
    SoftwareTimer timers[TC_TIMER_COUNT];Button buttons[4];
    DHT20Device sensor;LCD1602Device display;TrafficPair traffic;TrafficPresenter presenter;
    Clock clock;Scheduler *scheduler;
    uint32_t app_task,trigger_task,fetch_task;
    DHT20Result sensor_init_result;IOResult display_init_result;
    bool initialized,started,faulted,updating;
} TrafficController;
#define TRAFFIC_CONTROLLER_INITIALIZER {0}
typedef enum { TC_OK=0,TC_INVALID,TC_ALREADY_INITIALIZED,TC_NOT_INITIALIZED,TC_ALREADY_STARTED,TC_TASK_FAILURE,TC_FAULT,TC_BUSY } TrafficControllerResult;
/* Supply valid dependencies after board init. Defaults encode the existing
 * 10ms application contract; Scheduler tick must also be 10ms. No I/O here. */
TrafficControllerConfig TrafficController_DefaultConfig(void);
/* Zero-initialize self first. Copy interfaces, borrow their contexts/Scheduler.
 * Self must stay at the same address until all its tasks are removed. Init once;
 * no scheduler callback/tick ISR may execute during Init; recursive Init is rejected. Recoverable sensor/display failures
 * are recorded without rejecting traffic control. Invalid config changes no self.
 * No HAL types, heap allocation or assumption of non-returning Error_Handler. */
TrafficControllerResult TrafficController_Init(TrafficController *self,const TrafficControllerConfig *config);
/* Native task callbacks borrow self. App/trigger registration is transactional;
 * failure removes registered tasks, commands all-red and permits Start retry.
 * Heartbeat is board-owned and registered by the composition root separately. */
TrafficControllerResult TrafficController_Start(TrafficController *self);
/* Start/Stop require a quiescent foreground boundary: not inside any controller
 * operation, dependency callback or Scheduler dispatch. Busy returns TC_BUSY
 * without changing registrations/output. Stop cancels scheduling, not phase time;
 * Start reasserts current mode/blink output without entry or timer restart. */
TrafficControllerResult TrafficController_Stop(TrafficController *self);
TrafficControllerResult TrafficController_Update(TrafficController *self);
uint8_t TrafficController_GetMode(const TrafficController *self);
const TrafficTiming *TrafficController_GetTiming(const TrafficController *self);
/* Foreground, including active mode Update. Invalid requests latch fault/all-red;
 * entry/exit nested transitions and recursive Updates are rejected. Stop remains
 * available after fault. Reconstruct only after tasks/ISR/callbacks are quiescent. */
bool TrafficController_Transition(TrafficController *self,uint8_t destination,ModeChange reason);
void TrafficController_Task(void *context);
void TrafficController_SensorTrigger(void *context);
void TrafficController_SensorFetch(void *context);
#endif
