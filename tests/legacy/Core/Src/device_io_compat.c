#include "device_io_compat.h"
extern I2C_HandleTypeDef hi2c1;
static STM32I2CBus application_i2c={&hi2c1};
I2CBus STM32_AppI2CBus(void) { return STM32_I2CBus(&application_i2c); }
