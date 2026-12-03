#ifndef TRAFFIC_INTERNAL_H
#define TRAFFIC_INTERNAL_H
#include "traffic_controller.h"
typedef enum { TL_PAIR_OFF=0,TL_PAIR_RED_GREEN,TL_PAIR_RED_AMBER,TL_PAIR_GREEN_RED,TL_PAIR_AMBER_RED,TL_PAIR_ALL_RED,TL_PAIR_ALL_AMBER,TL_PAIR_TUNE_GREEN_ON,TL_PAIR_TUNE_GREEN_OFF } Traffic_Pair_State;
static inline uint32_t tc_now(const TrafficController *self) { return self->clock.now_ms(self->clock.context); }
void tc_clear_buttons(TrafficController *self);
void tc_set_pair(TrafficController *self,Traffic_Pair_State state);
void tc_fail(TrafficController *self);
void tc_row(TrafficController *self,uint8_t row,const char *text);
int tc_auto_state(TrafficController *self);
void tc_auto_init(TrafficController *self, int current_man_state);
void tc_auto_run(TrafficController *self);
void tc_manual_init(TrafficController *self, int current_auto_state);
int tc_manual_state(TrafficController *self);
void tc_manual_run(TrafficController *self);
void tc_night_init(TrafficController *self);
void tc_night_run(TrafficController *self);
void tc_tuning_enter_step(TrafficController *self);
void tc_tuning_resume_saved(TrafficController *self);
void tc_tuning_enter_session(TrafficController *self);
void tc_tuning_init(TrafficController *self);
uint8_t tc_tuning_is_error_wait(TrafficController *self);
void tc_tuning_run(TrafficController *self);
void tc_modes_init(TrafficController *self);
void tc_modes_run(TrafficController *self);
void tc_present_update_traffic_info(TrafficController *self, uint8_t mode, int time1, int time2);
void tc_present_show_tuning_drafts(TrafficController *self, uint8_t active_mode, int r, int a, int g);
void tc_present_show_tuning_step_confirmed(TrafficController *self, uint8_t mode, int val);
void tc_present_show_tuning_error(TrafficController *self, const char *reason, uint8_t remaining_sec);
void tc_present_show_tuning_manual(TrafficController *self);
void tc_present_show_tuning_recovery(TrafficController *self, const char *reason, uint8_t remaining_sec, uint8_t can_fix);
void tc_present_show_tuning_saved(TrafficController *self, uint8_t r, uint8_t g, uint8_t a);
void tc_present_update_environment(TrafficController *self);
#endif
