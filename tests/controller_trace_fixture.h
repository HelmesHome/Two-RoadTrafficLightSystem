/* Observation-only bridge for the unchanged deterministic legacy event trace.
 * No bridge from this file is compiled into firmware. Public API tests use
 * physical input levels and native scheduler callbacks instead. */
#include "traffic_internal.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static TrafficController controller;
static Scheduler trace_scheduler;
static SchedulerTask trace_slots[10];
static uint32_t now_ms;
static unsigned tx_calls,fault_tx_nth;
static uint32_t fault_latency_ms;
static int bus_fail,mock_bus_busy;
static uint8_t sensor_frame[7];
static struct { uint32_t ODR; } mock_a,mock_b,mock_c;
typedef struct { uint32_t *level;uint32_t mask; } TraceInput;
static TraceInput trace_inputs[]={{&mock_a.ODR,1U<<8},{&mock_a.ODR,1U<<9},{&mock_c.ODR,1U<<7},{&mock_b.ODR,1U<<6}};
void uart_log(const char *format,...) { (void)format; }
static bool trace_input(void *context) { TraceInput *input=context;return (*input->level&input->mask)!=0; }
static void trace_output(void *context,uint8_t first,uint8_t second) { (void)context;assert(!(first==2 && second==2)); }
static uint32_t trace_now(void *context) { (void)context;return now_ms; }
static void trace_wait(void *context,uint32_t ms) { (void)context;now_ms+=ms; }
static IOResult trace_write(void *context,uint8_t address,const uint8_t *data,uint16_t length,uint32_t timeout) {
    (void)context;(void)address;(void)data;(void)length;(void)timeout;
    if(mock_bus_busy)return IO_BUSY;
    tx_calls++;now_ms+=fault_latency_ms;
    return bus_fail || (fault_tx_nth && tx_calls==fault_tx_nth)?IO_ERROR:IO_OK;
}
static IOResult trace_read(void *context,uint8_t address,uint8_t *data,uint16_t length,uint32_t timeout) {
    (void)context;(void)address;(void)timeout;
    if(mock_bus_busy)return IO_BUSY;
    now_ms+=fault_latency_ms;if(bus_fail)return IO_ERROR;
    if(length==1)*data=0x18;else if(length==7)memcpy(data,sensor_frame,7);else memset(data,0,length);
    return IO_OK;
}
static uintptr_t trace_enter(void *context) { (void)context;return 0; }
static void trace_exit(void *context,uintptr_t previous) { (void)context;(void)previous; }
static void reset_sch(void) {
    assert(Scheduler_Init(&trace_scheduler,trace_slots,10,(SchedulerCritical){trace_enter,trace_exit,NULL}));
    controller.app_task=controller.trigger_task=controller.fetch_task=0;
    controller.started=true; /* Isolated trigger/fetch trace, no periodic app. */
}
static void defaults(void) {
    reset_sch();TrafficControllerConfig config=TrafficController_DefaultConfig();
    config.scheduler=&trace_scheduler;config.bus=(I2CBus){NULL,trace_write,trace_read};
    config.clock=(Clock){NULL,trace_now};config.init_delay=(DelayProvider){NULL,trace_wait};
    config.output=(TrafficPairOutput){NULL,trace_output};
    for(unsigned i=0;i<4;i++)config.inputs[i]=(DigitalInput){&trace_inputs[i],trace_input};
    controller=(TrafficController)TRAFFIC_CONTROLLER_INITIALIZER;
    assert(TrafficController_Init(&controller,&config)==TC_OK);
}
static void timer_init(void) { for(unsigned i=0;i<TC_TIMER_COUNT;i++)SoftwareTimer_Init(&controller.timers[i]); }
static void timer_run(void) { for(unsigned i=0;i<TC_TIMER_COUNT;i++)SoftwareTimer_Update(&controller.timers[i],now_ms); }
static void button_init(void) { for(unsigned i=0;i<4;i++) { ButtonConfig c=controller.buttons[i].config;assert(Button_Init(&controller.buttons[i],&c)); } }
static void button_reading(void) { for(unsigned i=0;i<4;i++)Button_Update(&controller.buttons[i]); }
static void ticks(unsigned count) { while(count--)Scheduler_UpdateISR(&trace_scheduler); }
static void trace_noop(void *context) { (void)context; }
#define SCH_Add_Task(callback,delay,period) Scheduler_AddTask(&trace_scheduler,trace_noop,NULL,delay,period)
#define SCH_Dispatch_Tasks() ((void)Scheduler_Dispatch(&trace_scheduler))
#define SCH_MAX_TASKS 10
#define Task_DHT20_Trigger() TrafficController_SensorTrigger(&controller)
#define dht20_calc_crc8 DHT20_CRC8
#define lcd_write_row_padded(row,text) tc_row(&controller,row,text)
#define mode_fsm controller.mode_fsm
#define fsm_global_init() tc_modes_init(&controller)
#define fsm_global_run() tc_modes_run(&controller)
#define fsm_tuning_is_error_wait() tc_tuning_is_error_wait(&controller)
#define LCD_Update_Environment() tc_present_update_environment(&controller)
#define LCD_Service() ((void)LCD1602_Service(&controller.display))
#define system_mode TrafficController_GetMode(&controller)
#define road1 controller.traffic.road1
#define road2 controller.traffic.road2
#define red_duration controller.timing.red
#define green_duration controller.timing.green
#define amber_duration controller.timing.amber
#define get_auto_state() ((int)controller.automatic.state)
#define get_manual_state() ((int)controller.manual.state)
#define draft_red controller.tuning.draft_red
#define draft_green controller.tuning.draft_green
#define draft_amber controller.tuning.draft_amber
#define edit_val controller.tuning.edit_val
#define tune_substate controller.tuning.substate
#define led_toggle controller.tuning.led_toggle
#define err_return_mode controller.tuning.err_return_mode
#define err_can_auto_fix controller.tuning.err_can_auto_fix
#define pending_red controller.tuning.pending_red
#define pending_green controller.tuning.pending_green
#define pending_amber controller.tuning.pending_amber
#define night_submode controller.night.submode
#define blink_on controller.night.blink_on
#define manual_notice controller.presenter.manual_notice
#define MAX_SW_TIMERS TC_TIMER_COUNT
#define sw_timers controller.timers
#define app_buttons controller.buttons
#define desired_rows controller.display.desired
