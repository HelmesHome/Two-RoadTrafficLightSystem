/* Compile production modules unchanged against a small HAL mock.
 * Include sources to inspect private state and verify draft/active separation. */
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "main.h"
GPIO_TypeDef mock_a, mock_b, mock_c;
I2C_HandleTypeDef hi2c1;
UART_HandleTypeDef huart2;
static uint32_t now_ms, irq_mask;
static unsigned tx_calls;
static int bus_fail;
int mock_bus_busy;
static uint8_t sensor_frame[7];
uint32_t HAL_GetTick(void) { return now_ms; }
void HAL_Delay(uint32_t ms) { now_ms += ms; }
uint32_t __get_PRIMASK(void) { return irq_mask; }
void __disable_irq(void) { irq_mask = 1; }
void __set_PRIMASK(uint32_t mask) { irq_mask = mask; }
static bool expect_fatal;
static unsigned fatal_calls;
void Error_Handler(void) { fatal_calls++; assert(expect_fatal && "Unexpected fatal error"); }
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *p, uint16_t pin) { return (p->ODR & pin) ? GPIO_PIN_SET : GPIO_PIN_RESET; }
HAL_StatusTypeDef HAL_I2C_Master_Transmit(I2C_HandleTypeDef *h, uint16_t a, uint8_t *b, uint16_t n, uint32_t t) {
    (void)h;(void)a;(void)b;(void)n;(void)t; if(mock_bus_busy)return HAL_BUSY; tx_calls++; return bus_fail ? HAL_ERROR : HAL_OK;
}
HAL_StatusTypeDef HAL_I2C_Master_Receive(I2C_HandleTypeDef *h, uint16_t a, uint8_t *b, uint16_t n, uint32_t t) {
    (void)h;(void)a;(void)t; if(mock_bus_busy)return HAL_BUSY; if(bus_fail) return HAL_ERROR; memcpy(b,sensor_frame,n); return HAL_OK;
}
HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef *h, uint8_t *b, uint16_t n, uint32_t t) {
    (void)h;(void)b;(void)n;(void)t; return HAL_OK;
}
#include "legacy/Core/Src/device_io_compat.c"
#include "legacy/Core/Src/scheduler.c"
#include "legacy/Core/Src/traffic_light.c"
#define timer_set_ms timer_set_ms_impl
#define timer_stop timer_stop_impl
#include "legacy/Core/Src/software_timer.c"
#undef timer_set_ms
#undef timer_stop
static unsigned timer_starts[MAX_SW_TIMERS], timer_stops[MAX_SW_TIMERS];
void timer_set_ms(uint8_t index,uint32_t duration) { if(index<MAX_SW_TIMERS)timer_starts[index]++;timer_set_ms_impl(index,duration); }
void timer_stop(uint8_t index) { if(index<MAX_SW_TIMERS)timer_stops[index]++;timer_stop_impl(index); }
#include "legacy/Core/Src/button.c"
#include "legacy/Core/Src/lcd.c"
#define fsm_automatic_init fsm_automatic_init_impl
#define fsm_automatic_run fsm_automatic_run_impl
#include "legacy/Core/Src/fsm_automatic.c"
#undef fsm_automatic_init
#undef fsm_automatic_run
static unsigned automatic_inits, automatic_updates;
void fsm_automatic_init(int phase) { automatic_inits++;fsm_automatic_init_impl(phase); }
void fsm_automatic_run(void) { automatic_updates++;fsm_automatic_run_impl(); }
#define fsm_manual_init fsm_manual_init_impl
#define fsm_manual_run fsm_manual_run_impl
#include "legacy/Core/Src/fsm_manual.c"
#undef fsm_manual_init
#undef fsm_manual_run
static unsigned manual_inits, manual_updates;
void fsm_manual_init(int phase) { manual_inits++;fsm_manual_init_impl(phase); }
void fsm_manual_run(void) { manual_updates++;fsm_manual_run_impl(); }
#define fsm_tuning_run fsm_tuning_run_impl
#define fsm_tuning_enter_session fsm_tuning_enter_session_impl
#include "legacy/Core/Src/fsm_tuning.c"
#undef fsm_tuning_run
#undef fsm_tuning_enter_session
static unsigned tuning_updates, tuning_sessions;
void fsm_tuning_run(void) { tuning_updates++;fsm_tuning_run_impl(); }
void fsm_tuning_enter_session(void) { tuning_sessions++;fsm_tuning_enter_session_impl(); }
#define fsm_night_init fsm_night_init_impl
#define fsm_night_run fsm_night_run_impl
#include "legacy/Core/Src/fsm_night.c"
#undef fsm_night_init
#undef fsm_night_run
static unsigned night_inits, night_updates;
void fsm_night_init(void) { night_inits++;fsm_night_init_impl(); }
void fsm_night_run(void) { night_updates++;fsm_night_run_impl(); }
#include "legacy/Core/Src/global.c"
#include "legacy/Core/Src/dht20.c"
#include "../Core/Src/uart_log.c"
#define road1 application_traffic.road1
#define road2 application_traffic.road2
#define TL_MASK (TL1_A_Pin | TL1_B_Pin | TL2_A_Pin | TL2_B_Pin)
#define desired_rows application_display.desired
#define prev_rows application_display.confirmed
#define lcd_i2c_backoff application_display.backoff
#define measurement_pending application_sensor.pending
#define dht20_calc_crc8 DHT20_CRC8
/* Test-only fixture: set up an independent mode-engine lifetime. It replaces
 * former raw system_mode writes; production transitions always use the API. */
static void fixture_mode(uint8_t mode, bool fresh_session) {
    assert(mode>=1 && mode<=6);
    mode_fsm=(FSM)FSM_INITIALIZER;
    mode_context=(ModeContext){fresh_session ? MODE_ADVANCE : MODE_REENTER,
                               fresh_session ? 2 : mode};
    assert(FSM_Init(&mode_fsm,&mode_states[mode-1],&mode_context)==FSM_OK);
}
static unsigned calls[3];
static void a(void) { assert(!irq_mask); calls[0]++; }
static void b(void) { assert(!irq_mask); calls[1]++; }
static void c(void) { assert(!irq_mask); calls[2]++; }
static void ticks(unsigned n) { while(n--) SCH_Update(); }
static void timed_callback(void) { a(); ticks(2); }
static void fill_callback(void) {
    a();
    for(unsigned i=1;i<SCH_MAX_TASKS;i++) assert(SCH_Add_Task(b,100,0));
    assert(!SCH_Add_Task(b,100,0)); /* periodic slot was reserved before callback */
}
static void reset_sch(void) { irq_mask=0; SCH_Init(); memset(calls,0,sizeof calls); }
static void scheduler_tests(void) {
    reset_sch();
    uint32_t tail=SCH_Add_Task(c,9,0), head=SCH_Add_Task(a,3,0), mid=SCH_Add_Task(b,6,0);
    assert(legacy_scheduler.count==3 && legacy_tasks[0].id==head && legacy_tasks[1].id==mid && legacy_tasks[2].id==tail);
    assert(legacy_tasks[0].delay==3 && legacy_tasks[1].delay==3 && legacy_tasks[2].delay==3);
    ticks(9); SCH_Dispatch_Tasks(); assert(calls[0]==1 && calls[1]==1 && calls[2]==1);
    SCH_Dispatch_Tasks(); assert(calls[0]==1); /* one-shot */
    reset_sch(); SCH_Add_Task(a,2,0); SCH_Add_Task(b,2,0); SCH_Add_Task(c,2,0);
    ticks(2); SCH_Dispatch_Tasks(); assert(calls[0]+calls[1]+calls[2]==3);
    for(unsigned pos=0;pos<3;pos++) {
        reset_sch(); uint32_t ids[3]={SCH_Add_Task(a,3,0),SCH_Add_Task(b,6,0),SCH_Add_Task(c,9,0)};
        assert(SCH_Delete_Task(ids[pos])); ticks(8); SCH_Dispatch_Tasks();
        assert(calls[0]==(pos!=0) && calls[1]==(pos!=1) && calls[2]==0);
        ticks(1); SCH_Dispatch_Tasks(); assert(calls[2]==(pos!=2));
    }
    reset_sch(); uint32_t id=SCH_Add_Task(a,0,3); SCH_Dispatch_Tasks(); assert(calls[0]==1);
    ticks(8); SCH_Dispatch_Tasks(); assert(calls[0]==2 && legacy_tasks[0].id==id && legacy_tasks[0].delay==1);
    ticks(1); SCH_Dispatch_Tasks(); assert(calls[0]==3); assert(SCH_Delete_Task(id));
    assert(!SCH_Delete_Task(id) && !SCH_Delete_Task(0) && !SCH_Add_Task(NULL,0,0));
    assert(!SCH_Add_Task(a,UINT32_MAX,0));
    reset_sch(); for(unsigned i=0;i<SCH_MAX_TASKS;i++) assert(SCH_Add_Task(a,i,0));
    assert(!SCH_Add_Task(a,0,0) && SCH_Get_Overflow_Count()==1);
    ticks(10); SCH_Dispatch_Tasks(); assert(calls[0]==10);
    irq_mask=1; assert(SCH_Add_Task(a,1,0)); assert(irq_mask==1); irq_mask=0;
    for(unsigned i=0;i<10000;i++) {
        reset_sch(); uint32_t x=SCH_Add_Task(a,i%11,0); ticks(i%7); SCH_Add_Task(b,3,0);
        SCH_Delete_Task(x); ticks(3); SCH_Dispatch_Tasks(); assert(calls[1]==1 && legacy_scheduler.count==0);
    }
    reset_sch(); legacy_scheduler.ticks=legacy_scheduler.accounted_ticks=UINT32_MAX-2; SCH_Add_Task(a,5,2);
    ticks(5); SCH_Dispatch_Tasks(); assert(calls[0]==1); ticks(2); SCH_Dispatch_Tasks(); assert(calls[0]==2);
    reset_sch(); assert(SCH_Add_Task(a,100,0)==1);legacy_scheduler.next_id=UINT32_MAX;
    assert(SCH_Add_Task(b,100,0)==UINT32_MAX);assert(SCH_Add_Task(c,100,0)==2);
    reset_sch(); SCH_Add_Task(timed_callback,0,5);SCH_Dispatch_Tasks();assert(calls[0]==1);
    ticks(2);SCH_Dispatch_Tasks();assert(calls[0]==1);ticks(1);SCH_Dispatch_Tasks();assert(calls[0]==2);
    reset_sch();id=SCH_Add_Task(fill_callback,0,10);SCH_Dispatch_Tasks();assert(legacy_scheduler.count==10 && legacy_tasks[0].id==id);
    puts("SCH-01..12 PASS (including 10000 operation rounds and tick wrap)");
}
static void traffic_tests(void) {
    const unsigned codes[][2]={{0,0},{3,2},{3,1},{2,3},{1,3},{3,3},{1,1},{2,3},{0,3},{3,3}};
    for(unsigned i=0;i<10;i++) {
        traffic_set_pair((Traffic_Pair_State)i);
        uint32_t bs=GPIOB->BSRR, set=bs&0xFFFF, reset=bs>>16;
        assert(!(set&reset) && (set|reset)==TL_MASK);
        uint32_t old=0xA5A5, value=(old&~reset)|set;
        assert((value&~TL_MASK)==(old&~TL_MASK));
        assert(road1==codes[i][0] && road2==codes[i][1] && !(road1==2 && road2==2));
    }
    traffic_set_pair(TL_PAIR_RED_GREEN); TL1_Set_Green(); assert(road1==3 && road2==3);
    traffic_set_pair(TL_PAIR_GREEN_RED); TL2_Set_Green(); assert(road1==3 && road2==3);
    puts("TL-01..05 PASS; TL-06 startup statically checked by runner");
}
static void press(unsigned n) { app_buttons[n].events |= BUTTON_EVENT_PRESS; fsm_global_run(); }
static void advance(unsigned ms) { now_ms+=ms; timer_run(); }
static void defaults(void) { red_duration=5;green_duration=3;amber_duration=2; }
static void tuning_start(int r,int g,int amb) {
    defaults(); fixture_mode(5,true); draft_red=r;draft_green=g;draft_amber=amb;edit_val=g;
}
static void fsm_tests(void) {
    defaults(); now_ms=0; timer_init(); button_init(); fixture_mode(1,false);
    const unsigned deadlines[]={3000,5000,8000,10000};
    const int expected_counts[][2]={{2,2},{3,5},{2,2},{5,3}};
    for(unsigned i=0;i<4;i++) {
        now_ms=deadlines[i]; fsm_automatic_run();
        assert(get_auto_state()==(int)((i+1)%4+1));
        assert(count_TL1==expected_counts[i][0] && count_TL2==expected_counts[i][1]);
    }
    assert(get_auto_state()==1); /* full cycle 10000 ms */
    for(int green_phase=1;green_phase<=3;green_phase+=2) {
        for(unsigned wrap=0;wrap<2;wrap++) {
            for(uint32_t late=0;late<10;late++) {
                now_ms=wrap ? UINT32_MAX-1000U : 0U;
                fsm_automatic_init(green_phase);
                now_ms+=3000U+late;
                uint32_t amber_started=now_ms;
                fsm_automatic_run();
                assert(get_auto_state()==green_phase+1 && phase_started_ms==amber_started);
                assert(count_TL1==2 && count_TL2==2);
                now_ms=amber_started+1999U;fsm_automatic_run();
                assert(get_auto_state()==green_phase+1 && count_TL1==1 && count_TL2==1);
                now_ms=amber_started+2000U;fsm_automatic_run();
                assert(get_auto_state()==(green_phase==1 ? 3 : 1));
            }
        }
    }
    now_ms=0;fsm_automatic_init(2);now_ms=2003;fsm_automatic_run();
    assert(get_auto_state()==3 && phase_started_ms==2000);
    now_ms=0; fsm_automatic_init(0); now_ms=3050; fsm_automatic_run(); assert(get_auto_state()==2);
    now_ms=5049; fsm_automatic_run(); assert(get_auto_state()==2); now_ms=5050; fsm_automatic_run(); assert(get_auto_state()==3);
    now_ms=50000; fsm_automatic_run(); assert(get_auto_state()==4); /* one transition despite long stall */
    for(int phase=1;phase<=4;phase++) {
        fixture_mode(1,false);fsm_automatic_init(phase);press(0);assert(system_mode==2 && get_manual_state()==phase);
        press(1);assert(get_manual_state()==phase%4+1);
    }
    tuning_start(5,3,2); press(3); assert(tune_substate==TUNE_STATE_SAVED && red_duration==5);
    tuning_start(5,6,2); press(3); assert(fsm_tuning_is_error_wait() && road1==3 && road2==3);
    advance(10000);fsm_global_run();assert(red_duration==8 && green_duration==6 && amber_duration==2);
    tuning_start(10,3,2);press(3);advance(10000);fsm_global_run();assert(red_duration==10 && green_duration==8);
    tuning_start(90,80,30);press(3);assert(!err_can_auto_fix);advance(10000);fsm_global_run();assert(red_duration==5 && green_duration==3 && amber_duration==2);
    tuning_start(5,6,2);press(3);pending_green=0;advance(10000);fsm_global_run();
    assert(red_duration==5 && green_duration==3 && system_mode==3);
    tuning_commit_drafts(100,99,1);assert(red_duration==5);
    tuning_start(5,6,2);press(3);app_buttons[0].events |= BUTTON_EVENT_PRESS;app_buttons[3].events |= BUTTON_EVENT_PRESS;fsm_global_run();assert(system_mode==3 && draft_green==6 && red_duration==5 && tune_substate==TUNE_STATE_EDIT);
    fixture_mode(4,false);draft_red=3;edit_val=5;press(3);assert(fsm_tuning_is_error_wait() && !err_can_auto_fix);
    fixture_mode(3,true);edit_val=99;press(0);assert(system_mode==4 && draft_red==5);
    fixture_mode(3,false);edit_val=99;press(1);assert(edit_val==99);edit_val=1;press(2);assert(edit_val==1);
    app_buttons[1].events |= BUTTON_EVENT_PRESS;app_buttons[2].events |= BUTTON_EVENT_PRESS;fsm_global_run();assert(edit_val==1);
    app_buttons[0].events |= BUTTON_EVENT_PRESS;app_buttons[3].events |= BUTTON_EVENT_PRESS;fsm_global_run();assert(system_mode==4 && draft_red==5);
    fixture_mode(5,false);press(0);assert(system_mode==6 && road1==1 && road2==1);
    advance(499);fsm_global_run();assert(road1==1);advance(1);fsm_global_run();assert(road1==0 && road2==0);
    press(1);assert(road1==3 && !sw_timers[TIMER_NIGHT_BLINK].active);advance(1000);fsm_global_run();assert(road1==3);
    press(1);assert(road1==1);press(0);assert(system_mode==1 && get_auto_state()==1 && !sw_timers[TIMER_NIGHT_BLINK].active);
    for(unsigned i=0;i<60;i++) press(0); assert(system_mode==1);
    /* Debounced held BTN2 must be released before it acts in new mode. */
    mock_a.ODR=mock_b.ODR=mock_c.ODR=0xFFFF;button_init();mock_a.ODR &= ~BTN_2_Pin;
    for(unsigned i=0;i<3;i++) button_reading();assert(is_button_pressed(1));button_clear_all();
    for(unsigned i=0;i<200;i++) button_reading();assert(!is_button_pressed(1) && !is_button_pressed_hold(1));
    mock_a.ODR |= BTN_2_Pin;for(unsigned i=0;i<3;i++) button_reading();mock_a.ODR &= ~BTN_2_Pin;
    for(unsigned i=0;i<3;i++) button_reading();assert(is_button_pressed(1));
    for(unsigned i=0;i<102;i++) button_reading();assert(is_button_pressed_hold(1));
    /* Timer started after earlier timer_run must receive its full lifetime. */
    now_ms=100;timer_init();now_ms=180;timer_set_ms(TIMER_ERROR_WAIT,100);now_ms=200;timer_run();assert(timer_get_remaining_ms(TIMER_ERROR_WAIT)==80);
    now_ms=UINT32_MAX-20;timer_set_ms(TIMER_ERROR_WAIT,30);now_ms=10;timer_run();assert(timer_is_expired(TIMER_ERROR_WAIT));
    puts("FSM-01..17 PASS; Amber jitter 0..9ms both roads + tick wrap PASS; cycle=10000ms; delayed green exit=3050ms, amber=2000ms; long stall advances one phase");
}
static void peripheral_tests(void) {
    reset_sch();bus_fail=0;assert(DHT20_Configure(&application_sensor,STM32_AppI2CBus(),0x38,3));sensor_configured=true;
    uint8_t frame[7]={0x18,0x80,0,0x06,0,0,0};memcpy(sensor_frame,frame,7);sensor_frame[6]=dht20_calc_crc8(sensor_frame,6);
    Task_DHT20_Trigger();assert(measurement_pending && legacy_scheduler.count==1);Task_DHT20_Trigger();assert(legacy_scheduler.count==1);
    ticks(9);SCH_Dispatch_Tasks();assert(!DHT20_Data.valid);ticks(1);SCH_Dispatch_Tasks();assert(DHT20_Data.valid && DHT20_Data.Humidity==50.0f && DHT20_Data.Temperature==25.0f);
    float temp=DHT20_Data.Temperature;sensor_frame[6]^=1;
    Task_DHT20_Trigger();ticks(10);SCH_Dispatch_Tasks();assert(DHT20_Data.valid && DHT20_Data.Temperature==temp);
    bus_fail=1;Task_DHT20_Trigger();assert(!DHT20_Data.valid);bus_fail=0;sensor_frame[6]^=1;
    Task_DHT20_Trigger();ticks(10);SCH_Dispatch_Tasks();assert(DHT20_Data.valid);
    for(unsigned i=0;i<SCH_MAX_TASKS;i++) assert(SCH_Add_Task(a,100,0));
    Task_DHT20_Trigger();assert(!measurement_pending && DHT20_Data.error_count==1);
    reset_sch();Task_DHT20_Trigger();ticks(10);SCH_Dispatch_Tasks();assert(DHT20_Data.valid && !DHT20_Data.error_count);
    sensor_frame[0]|=0x80;Task_DHT20_Trigger();ticks(10);SCH_Dispatch_Tasks();assert(DHT20_Data.error_count==1);sensor_frame[0]&=0x7F;
    LCD1602_InvalidateCache(&application_display);lcd_i2c_backoff=0;bus_fail=1;now_ms=0;unsigned before=tx_calls;LCD_Service();assert(tx_calls==before+1);
    before=tx_calls;now_ms=499;LCD_Service();assert(tx_calls==before);now_ms=500;bus_fail=0;LCD_Service();assert(tx_calls==before+2);
    LCD_Show_Tuning_Recovery("ERROR",10,0);assert(strncmp(desired_rows[1],"REV:10s",7)==0);
    fixture_mode(5,false);tune_substate=TUNE_STATE_ERROR_WAIT;timer_set_ms(TIMER_ERROR_WAIT,10000);
    fsm_global_run(); /* Production app guards environment while Error Wait. */
    assert(strstr(desired_rows[1],"B1:EDIT"));
    LCD_Show_Tuning_Manual();LCD_Update_Environment();assert(strncmp(desired_rows[1],"EDIT:DRAFTS KEPT",16)==0);
    bus_fail=0;manual_notice=0;now_ms=1000;lcd_i2c_backoff=0;
    LCD_Update_Traffic_Info(1,5,3);LCD_Update_Environment();
    for(unsigned i=0;i<32;i++) {before=tx_calls;LCD_Service();assert(tx_calls-before<=2);}
    assert(memcmp(prev_rows[0],desired_rows[0],16)==0 && memcmp(prev_rows[1],desired_rows[1],16)==0);
    before=tx_calls;LCD_Service();assert(tx_calls==before);
    before=tx_calls;mock_bus_busy=1;Task_DHT20_Trigger();assert(tx_calls==before && !measurement_pending);
    lcd_write_row_padded(0,"BUS BUSY");LCD_Service();assert(tx_calls==before && lcd_i2c_backoff);mock_bus_busy=0;
    puts("PER-01..07 PASS (mock I2C/UART; physical reconnection remains pending)");
}
/* Mock electrical traces through the production adapter and unchanged FSMs. */
static void app_input(unsigned index, bool released) {
    STM32DigitalInput *input=&button_inputs[index];
    if(released) input->port->ODR |= input->pin;
    else input->port->ODR &= ~input->pin;
}
static void app_polls(unsigned count) {
    while(count--) {now_ms+=10;timer_run();button_reading();fsm_global_run();}
}
static void release_all(void) {for(unsigned i=0;i<4;i++) app_input(i,true);app_polls(3);}
static void button_mode_tests(void) {
    defaults();now_ms=0;timer_init();mock_a.ODR=mock_b.ODR=mock_c.ODR=0xFFFF;
    button_init();fixture_mode(1,false);
    app_input(0,false);app_polls(303);assert(system_mode==2);
    release_all();app_input(1,false);app_polls(3);int phase=get_manual_state();
    app_polls(300);assert(get_manual_state()==phase); /* Manual ignores repeats. */
    app_input(0,false);app_polls(3);assert(system_mode==3);
    app_polls(200);assert(edit_val==red_duration); /* Held BTN2 blocked at entry. */
    release_all();int before=edit_val;
    app_input(1,false);app_input(2,false);app_polls(203);assert(edit_val==before);
    release_all();edit_val=99;
    app_input(0,false);app_input(3,false);app_polls(3);
    assert(system_mode==4 && draft_red==5);app_polls(200);assert(draft_amber==2);
    release_all();app_input(1,false);app_polls(3);
    app_input(0,false);app_polls(3);assert(system_mode==5);
    app_polls(200);assert(edit_val==draft_green);
    app_input(0,true);app_polls(3);app_input(2,false);app_polls(3);
    app_input(0,false);app_polls(3);assert(system_mode==6);
    app_polls(300);assert(night_submode==NIGHT_SUB_BLINK_AMBER);
    release_all();app_input(1,false);app_polls(303);assert(night_submode==NIGHT_SUB_WARN_RED);
    app_input(1,true);app_polls(3);app_input(1,false);app_polls(3);assert(night_submode==NIGHT_SUB_BLINK_AMBER);
    app_input(0,false);app_polls(303);assert(system_mode==1);
    release_all();
    fixture_mode(3,true);app_polls(3);edit_val=6;
    app_input(3,false);app_polls(3);assert(draft_red==6);edit_val=7;
    app_polls(300);assert(draft_red==6); /* Held confirm never reconfirms edit. */
    app_input(0,false);app_polls(3);assert(system_mode==4);app_polls(150);assert(draft_amber==2);
    release_all();
    tuning_start(5,6,2);app_polls(3);app_input(3,false);app_polls(3);
    assert(fsm_tuning_is_error_wait());app_polls(200);
    app_input(0,false);app_polls(3);assert(system_mode==3 && draft_green==6);
    app_polls(200);assert(system_mode==3 && draft_green==6 && red_duration==5);
    release_all();app_input(1,false);app_polls(3);assert(edit_val==6);
    puts("BTN-R32..38 PASS (mock GPIO traces: priorities, all held buttons, Error Wait, Manual/Night)");
}
static void mode_transition_tests(void) {
    defaults();now_ms=42;timer_init();button_init();mode_fsm=(FSM)FSM_INITIALIZER;
    unsigned initial=automatic_inits,updates=automatic_updates;
    fsm_global_init();assert(automatic_inits==initial+1 && automatic_updates==updates);
    assert(system_mode==1 && FSM_Current(&mode_fsm)==&mode_states[0]);
    assert(road1==3 && road2==2 && count_TL1==5 && count_TL2==3);
    fsm_global_run();assert(automatic_inits==initial+1 && automatic_updates==updates+1);
    for(unsigned i=0;i<MAX_SW_TIMERS;i++)timer_set_ms(i,1);
    advance(2);unsigned manual=manual_updates;press(0);
    assert(system_mode==2 && manual_updates==manual+1);
    for(unsigned i=0;i<MAX_SW_TIMERS;i++)assert(!sw_timers[i].active && !sw_timers[i].expired);
    draft_red=20;draft_amber=10;draft_green=10;
    unsigned sessions=tuning_sessions,blink=timer_starts[TIMER_TUNING_BLINK],tu=tuning_updates;
    press(0);assert(system_mode==3 && tuning_sessions==sessions+1 && tuning_updates==tu+1);
    assert(draft_red==5 && draft_green==3 && draft_amber==2 && edit_val==5);
    assert(timer_starts[TIMER_TUNING_BLINK]==blink+1 && timer_get_remaining_ms(TIMER_TUNING_BLINK)==250);
    draft_red=8;draft_green=6;edit_val=9;
    blink=timer_starts[TIMER_TUNING_BLINK];tu=tuning_updates;sessions=tuning_sessions;
    unsigned saved_stops=timer_stops[TIMER_SAVED_MSG];
    app_buttons[0].events|=BUTTON_EVENT_PRESS;app_buttons[3].events|=BUTTON_EVENT_PRESS;fsm_global_run();
    assert(system_mode==4 && draft_red==8 && draft_green==6 && edit_val==2);
    assert(tuning_sessions==sessions && tuning_updates==tu+1);
    assert(timer_starts[TIMER_TUNING_BLINK]==blink+1 && timer_stops[TIMER_SAVED_MSG]==saved_stops+1);
    draft_amber=3;press(0);assert(system_mode==5 && draft_red==8 && draft_amber==3 && draft_green==6);
    edit_val=7;tu=tuning_updates;blink=timer_starts[TIMER_TUNING_BLINK];
    assert(fsm_global_transition(5,MODE_REENTER));
    assert(edit_val==6 && tuning_updates==tu && tuning_sessions==sessions);
    assert(timer_starts[TIMER_TUNING_BLINK]==blink+1);
    /* Same-mode Error Wait -> Red is explicit reentry, never a new session. */
    fixture_mode(3,true);draft_red=5;draft_amber=2;draft_green=6;
    tuning_enter_error_wait(1,8,6,2);advance(10000);
    sessions=tuning_sessions;blink=timer_starts[TIMER_TUNING_BLINK];tu=tuning_updates;
    app_buttons[0].events|=BUTTON_EVENT_PRESS;app_buttons[3].events|=BUTTON_EVENT_PRESS;fsm_global_run();
    assert(system_mode==3 && draft_green==6 && red_duration==5 && tune_substate==TUNE_STATE_EDIT);
    assert(tuning_sessions==sessions && tuning_updates==tu+1 && timer_starts[TIMER_TUNING_BLINK]==blink+1);
    assert(!sw_timers[TIMER_ERROR_WAIT].active && !sw_timers[TIMER_ERROR_WAIT].expired);
    assert(strstr(desired_rows[1],"EDIT:DRAFTS KEPT"));
    LCD_Update_Environment();assert(strstr(desired_rows[1],"EDIT:DRAFTS KEPT"));
    tuning_start(5,6,2);press(3);advance(10000);
    blink=timer_starts[TIMER_TUNING_BLINK];unsigned saved=timer_starts[TIMER_SAVED_MSG];
    saved_stops=timer_stops[TIMER_SAVED_MSG];fsm_global_run();
    assert(system_mode==5 && tune_substate==TUNE_STATE_SAVED && red_duration==8 && green_duration==6);
    assert(timer_starts[TIMER_TUNING_BLINK]==blink+1 && timer_starts[TIMER_SAVED_MSG]==saved+1);
    assert(timer_stops[TIMER_SAVED_MSG]==saved_stops && strstr(desired_rows[0],"SAVED"));
    /* Early Amber error rolls back without starting a fresh session. */
    defaults();fixture_mode(4,true);draft_red=3;edit_val=5;press(3);
    assert(fsm_tuning_is_error_wait() && !err_can_auto_fix && road1==3 && road2==3);
    assert(strstr(desired_rows[1],"REV:10s"));
    sessions=tuning_sessions;advance(9999);fsm_global_run();assert(road1==3 && road2==3);
    blink=timer_starts[TIMER_TUNING_BLINK];advance(1);fsm_global_run();
    assert(system_mode==3 && red_duration==5 && draft_red==5 && draft_amber==2 && draft_green==3);
    assert(tuning_sessions==sessions && timer_starts[TIMER_TUNING_BLINK]==blink+1);
    assert(!sw_timers[TIMER_ERROR_WAIT].active && !sw_timers[TIMER_SAVED_MSG].active);
    for(unsigned state=0;state<2;state++) {
        defaults();fixture_mode(5,true);tune_substate=state ? TUNE_STATE_SAVED : TUNE_STATE_EDIT;
        timer_set_ms(TIMER_ERROR_WAIT,1);timer_set_ms(TIMER_SAVED_MSG,1000);
        unsigned night=night_updates,enters=night_inits,night_start=timer_starts[TIMER_NIGHT_BLINK];
        press(0);assert(system_mode==6 && night_updates==night && night_inits==enters+1);
        assert(timer_starts[TIMER_NIGHT_BLINK]==night_start+1 && timer_get_remaining_ms(TIMER_NIGHT_BLINK)==500);
        assert(road1==1 && road2==1 && strstr(desired_rows[0],"NIGHT"));
        assert(!sw_timers[TIMER_TUNING_BLINK].active && !sw_timers[TIMER_ERROR_WAIT].active && !sw_timers[TIMER_SAVED_MSG].active);
        if(state)press(1); /* Warning -> Auto uses identical cleanup. */
        initial=automatic_inits;updates=automatic_updates;press(0);
        assert(system_mode==1 && automatic_inits==initial+1 && automatic_updates==updates+1);
        assert(get_auto_state()==1 && count_TL1==5 && count_TL2==3 && !sw_timers[TIMER_NIGHT_BLINK].active);
    }
    for(unsigned i=0;i<120;i++) {press(0);assert(FSM_Current(&mode_fsm)==&mode_states[system_mode-1]);assert(!(road1==2 && road2==2));}
    assert(system_mode==1);
    /* Projection rejects writes at compile time; unknown descriptors recover
     * without executing foreign hooks or a destination update. */
    const FSMState foreign={0};mode_fsm.current=&foreign;
    assert(system_mode==0);initial=automatic_inits;updates=automatic_updates;fsm_global_run();
    assert(system_mode==1 && automatic_inits==initial+1 && automatic_updates==updates);
    expect_fatal=true;unsigned failures=fatal_calls;
    assert(!fsm_global_transition(99,MODE_ADVANCE));expect_fatal=false;
    assert(fatal_calls==failures+1 && system_mode==1 && road1==3 && road2==3);
    puts("M4 mode lifecycle PASS: startup/phase inheritance/drafts/retry/reentry/Saved/timers/LCD/invalid mode/same-call updates");
}
int main(void) { scheduler_tests();traffic_tests();fsm_tests();peripheral_tests();button_mode_tests();mode_transition_tests();puts("ALL HOST TESTS PASS");return 0; }
