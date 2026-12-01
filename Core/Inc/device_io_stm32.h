#ifndef DEVICE_IO_STM32_H
#define DEVICE_IO_STM32_H
#include "device_io.h"
#include "main.h"
typedef struct { I2C_HandleTypeDef *handle; } STM32I2CBus;
I2CBus STM32_I2CBus(STM32I2CBus *self);
/* Existing app singleton binding only; generic devices take arbitrary buses. */
I2CBus STM32_AppI2CBus(void);
Clock STM32_Clock(void);
DelayProvider STM32_InitDelay(void);
#endif
