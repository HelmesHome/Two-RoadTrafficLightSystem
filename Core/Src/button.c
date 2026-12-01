
#include "button.h"
#include "reusable_button.h"
#include "digital_input_stm32.h"

#define NO_OF_BUTTONS 4
static Button app_buttons[NO_OF_BUTTONS];
static STM32DigitalInput button_inputs[NO_OF_BUTTONS] = {
    {BTN_1_GPIO_Port, BTN_1_Pin}, {BTN_2_GPIO_Port, BTN_2_Pin},
    {BTN_3_GPIO_Port, BTN_3_Pin}, {BTN_4_GPIO_Port, BTN_4_Pin}
};

void button_init(void) {
    for (uint8_t i = 0; i < NO_OF_BUTTONS; i++) {
        ButtonConfig config = {DigitalInput_STM32(&button_inputs[i]), 101, 51, 3, true, true};
        if (!Button_Init(&app_buttons[i], &config)) Error_Handler();
    }
}
void button_clear_all(void) {
    for (uint8_t i = 0; i < NO_OF_BUTTONS; i++) Button_BlockUntilRelease(&app_buttons[i]);
}
void button_reading(void) {
    for (uint8_t i = 0; i < NO_OF_BUTTONS; i++) Button_Update(&app_buttons[i]);
}
uint8_t is_button_pressed(uint8_t index) {
    if (index >= NO_OF_BUTTONS) return 0;
    return Button_ConsumeEvent(&app_buttons[index], BUTTON_EVENT_PRESS) != 0;
}
uint8_t is_button_pressed_hold(uint8_t index) {
    if (index >= NO_OF_BUTTONS) return 0;
    /* One legacy latch covers both initial HOLD and all subsequent REPEATs. */
    return Button_ConsumeEvent(&app_buttons[index], BUTTON_EVENT_HOLD | BUTTON_EVENT_REPEAT) != 0;
}
