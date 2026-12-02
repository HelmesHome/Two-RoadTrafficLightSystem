#include "device_io_stm32.h"
#include <assert.h>
#include <stdio.h>
I2C_HandleTypeDef hi2c1;
GPIO_TypeDef mock_a,mock_b,mock_c;
int mock_bus_busy;
static HAL_StatusTypeDef result=HAL_OK;
static unsigned transactions;
static uint16_t last_address,last_length;
static uint32_t last_timeout,now;
uint32_t HAL_GetTick(void) { return now; }
void HAL_Delay(uint32_t ms) { now+=ms; }
HAL_StatusTypeDef HAL_I2C_Master_Transmit(I2C_HandleTypeDef *h,uint16_t address,uint8_t *data,uint16_t length,uint32_t timeout) {
 assert(h==&hi2c1 && data);transactions++;last_address=address;last_length=length;last_timeout=timeout;return result;
}
HAL_StatusTypeDef HAL_I2C_Master_Receive(I2C_HandleTypeDef *h,uint16_t address,uint8_t *data,uint16_t length,uint32_t timeout) {
 return HAL_I2C_Master_Transmit(h,address,data,length,timeout);
}
int main(void) {
 STM32I2CBus bad={0};assert(!STM32_I2CBus(NULL).write && !STM32_I2CBus(&bad).write);
 STM32I2CBus binding={&hi2c1};I2CBus bus=STM32_I2CBus(&binding);uint8_t bytes[7]={0};
 assert(bus.write(bus.context,0x38,bytes,3,3)==IO_OK);
 assert(last_address==0x70 && last_length==3 && last_timeout==3);
 assert(bus.read(bus.context,0x21,bytes,7,2)==IO_OK && last_address==0x42 && last_timeout==2);
 /* Transient BUSY from pending STOP must reach HAL's wait path. */
 unsigned before=transactions;mock_bus_busy=1;
 assert(bus.write(bus.context,0x21,bytes,4,10)==IO_OK && transactions==before+1);
 assert(bus.read(bus.context,0x38,bytes,7,3)==IO_OK && transactions==before+2);
 mock_bus_busy=0;
 result=HAL_BUSY;assert(bus.read(bus.context,0x38,bytes,7,3)==IO_BUSY);
 result=HAL_TIMEOUT;assert(bus.read(bus.context,0x38,bytes,7,3)==IO_TIMEOUT);
 result=HAL_ERROR;assert(bus.read(bus.context,0x38,bytes,7,3)==IO_ERROR);
 before=transactions;assert(bus.write(bus.context,0x80,bytes,1,1)==IO_INVALID);
 assert(bus.read(bus.context,0x38,NULL,1,1)==IO_INVALID && transactions==before);
 Clock clock=STM32_Clock();DelayProvider delay=STM32_InitDelay();delay.wait_ms(delay.context,20);assert(clock.now_ms(clock.context)==20);
 STM32TrafficOutput pins={GPIOB,TL1_A_Pin,TL1_B_Pin,TL2_A_Pin,TL2_B_Pin};
 TrafficPairOutput output=STM32_TrafficOutput(&pins);assert(output.write);
 uint32_t mask=TL1_A_Pin|TL1_B_Pin|TL2_A_Pin|TL2_B_Pin;
 for(unsigned first=0;first<4;first++)for(unsigned second=0;second<4;second++) {
  output.write(output.context,(uint8_t)first,(uint8_t)second);
  uint32_t set=mock_b.BSRR&0xFFFF,reset=mock_b.BSRR>>16;
  uint32_t expected=((first&2)?TL1_A_Pin:0)|((first&1)?TL1_B_Pin:0)|((second&2)?TL2_A_Pin:0)|((second&1)?TL2_B_Pin:0);
  assert(set==expected && !(set&reset) && (set|reset)==mask);
  uint32_t old=0xA55A,updated=(old|set)&~reset;
  assert((updated&~mask)==(old&~mask));
 }
 output.write(output.context,3,3);assert(mock_b.BSRR==mask);
 STM32TrafficOutput bad_pins=pins;bad_pins.port=GPIOA;assert(!STM32_TrafficOutput(&bad_pins).write);
 bad_pins=pins;bad_pins.road1_a=0;assert(!STM32_TrafficOutput(&bad_pins).write);
 bad_pins=pins;bad_pins.road1_a|=pins.road1_b;assert(!STM32_TrafficOutput(&bad_pins).write);
 bad_pins=pins;bad_pins.road2_a=pins.road1_a;assert(!STM32_TrafficOutput(&bad_pins).write);
 assert(!STM32_TrafficOutput(NULL).write);
 puts("STM32 TrafficOutput BSRR masks/unrelated pins/startup latch/config validation PASS");
 puts("DeviceIO STM32 address/status/BUSY/clock/init-delay tests PASS");return 0;
}
