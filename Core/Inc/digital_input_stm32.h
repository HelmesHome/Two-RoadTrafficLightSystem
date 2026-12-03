#ifndef DIGITAL_INPUT_STM32_H
#define DIGITAL_INPUT_STM32_H
#include "digital_input.h"
#include "main.h"
/* Caller owns this context; port/pins fixed for its consumers' lifetime. */
typedef struct {
    GPIO_TypeDef *port;
    uint16_t pin;
} STM32DigitalInput;
/* Invalid NULL context/port or zero pin gives an input with NULL read callback. */
DigitalInput DigitalInput_STM32(STM32DigitalInput *self);
#endif
