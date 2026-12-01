#ifndef LEGACY_DEVICE_IO_COMPAT_H
#define LEGACY_DEVICE_IO_COMPAT_H
#include "device_io_stm32.h"
/* Historical singleton binding; this header/source is never in firmware roots. */
I2CBus STM32_AppI2CBus(void);
#endif
