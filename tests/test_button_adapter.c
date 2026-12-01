/* Exact pre-M3 algorithm retained ONLY as a differential test oracle.
 * Frozen provenance: 514da3c Core/Src/button.c. Not linked into firmware. */
#include "button.h"
#include "main.h"
#include "digital_input_stm32.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
GPIO_TypeDef mock_a,mock_b,mock_c;
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port,uint16_t pin) { return (port->ODR&pin)?GPIO_PIN_SET:GPIO_PIN_RESET; }
void Error_Handler(void) { assert(!"Button configuration failure"); }
typedef struct { uint8_t level,history[3],blocked,press,hold;uint16_t count; } Reference;
static Reference reference[4];
static const uint16_t pins[]={BTN_1_Pin,BTN_2_Pin,BTN_3_Pin,BTN_4_Pin};
static GPIO_TypeDef *const ports[]={BTN_1_GPIO_Port,BTN_2_GPIO_Port,BTN_3_GPIO_Port,BTN_4_GPIO_Port};
static void init_reference(void) {
    memset(reference,0,sizeof reference);
    for(unsigned i=0;i<4;i++) {reference[i].level=1;memset(reference[i].history,1,3);}
}
static void clear_reference(void) {
    for(unsigned i=0;i<4;i++) {reference[i].press=reference[i].hold=0;reference[i].count=0;reference[i].blocked=1;}
}
static void update_reference(void) {
    for(unsigned i=0;i<4;i++) {
        Reference *r=&reference[i];r->history[2]=r->history[1];r->history[1]=r->history[0];r->history[0]=HAL_GPIO_ReadPin(ports[i],pins[i]);
        if(r->history[0]!=r->history[1] || r->history[1]!=r->history[2]) continue;
        if(r->blocked) {r->level=r->history[0];if(r->level) r->blocked=0;continue;}
        if(r->level!=r->history[0]) {
            r->level=r->history[0];r->count=0;if(!r->level)r->press=1;else r->hold=0;
        } else if(!r->level) {
            if(r->count<100)r->count++;else {r->hold=1;r->count=50;}
        }
    }
}
static uint8_t consume_reference(unsigned i,bool hold) {
    uint8_t *flag=hold?&reference[i].hold:&reference[i].press;uint8_t result=*flag;*flag=0;return result;
}
static void compare_all(void) {
    for(unsigned i=0;i<4;i++) {
        assert(is_button_pressed(i)==consume_reference(i,false));
        assert(is_button_pressed_hold(i)==consume_reference(i,true));
        assert(!is_button_pressed(i) && !is_button_pressed_hold(i));
    }
}
static void sample(void) { update_reference();button_reading(); }
static void electrical(unsigned i,bool high) { if(high)ports[i]->ODR|=pins[i];else ports[i]->ODR&=~pins[i]; }
int main(void) {
    STM32DigitalInput invalid={NULL,1};assert(!DigitalInput_STM32(NULL).read);
    assert(!DigitalInput_STM32(&invalid).read);invalid.port=GPIOA;invalid.pin=0;assert(!DigitalInput_STM32(&invalid).read);
    mock_a.ODR=mock_b.ODR=mock_c.ODR=0xFFFF;button_init();init_reference();
    for(unsigned i=0;i<4;i++) {electrical(i,false);for(unsigned n=0;n<3;n++)sample();compare_all();electrical(i,true);for(unsigned n=0;n<3;n++)sample();compare_all();}
    /* Poll 3 PRESS, then HOLD at stable pressed poll +101, REPEAT +51. */
    electrical(1,false);for(unsigned n=0;n<3;n++)sample();compare_all();
    for(unsigned n=0;n<100;n++){sample();assert(!is_button_pressed_hold(1));assert(!consume_reference(1,true));}
    sample();assert(is_button_pressed_hold(1)==1 && consume_reference(1,true)==1);
    for(unsigned n=0;n<50;n++){sample();assert(!is_button_pressed_hold(1));assert(!consume_reference(1,true));}
    sample();assert(is_button_pressed_hold(1)==1 && consume_reference(1,true)==1);
    /* Long traces with bounce, coalesced events, asynchronous consumption,
     * mode-clear while held and repeated initialization. */
    uint32_t seed=0xB003009;unsigned clears=0,queries=0;
    for(unsigned n=0;n<100000;n++) {
        seed=seed*1664525U+1013904223U;unsigned value=seed>>8;
        if(value%31==0)electrical((value>>5)%4,(value>>12)&1);
        if(value%113==0){button_clear_all();clear_reference();clears++;}
        if(value%1901==0){button_init();init_reference();}
        sample();
        if(value%7==0) {compare_all();queries++;}
        else if(value%11==0) {
            unsigned i=(value>>10)%4;assert(is_button_pressed_hold(i)==consume_reference(i,true));
        }
    }
    compare_all();assert(clears>100 && queries>1000);
    for(unsigned i=4;i<256;i++) assert(!is_button_pressed(i) && !is_button_pressed_hold(i));
    puts("BTN-R31 mapping + exact legacy hold/repeat PASS; 100000-sample four-input differential trace PASS");
    return 0;
}
