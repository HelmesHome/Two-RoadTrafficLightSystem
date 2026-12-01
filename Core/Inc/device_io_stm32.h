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
/* Supported atomic port: GPIOB only. Caller keeps validated pin configuration
 * unchanged and alive for every user of the returned borrowed interface. */
typedef struct { GPIO_TypeDef *port;uint16_t road1_a,road1_b,road2_a,road2_b; } STM32TrafficOutput;
TrafficPairOutput STM32_TrafficOutput(STM32TrafficOutput *self);
#endif
