#include "digital_input_stm32.h"
#include <stddef.h>
static bool stm32_read(void *context) {
    const STM32DigitalInput *input = context;
    return HAL_GPIO_ReadPin(input->port, input->pin) == GPIO_PIN_SET;
}
DigitalInput DigitalInput_STM32(STM32DigitalInput *self) {
    if (!self || !self->port || !self->pin) return (DigitalInput){0};
    return (DigitalInput){self, stm32_read};
}
