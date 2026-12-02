#include "device_io_stm32.h"
#include <stddef.h>
static IOResult status(HAL_StatusTypeDef result) {
    switch(result) {
        case HAL_OK: return IO_OK;
        case HAL_BUSY: return IO_BUSY;
        case HAL_TIMEOUT: return IO_TIMEOUT;
        default: return IO_ERROR;
    }
}
static IOResult stm32_i2c_write(void *context,uint8_t address,const uint8_t *data,uint16_t length,uint32_t timeout) {
    STM32I2CBus *bus=context;
    if(address>0x7F || !data || !length) return IO_INVALID;
    /* A preceding STOP can still be pending. HAL owns the bounded BUSY wait;
     * rejecting it here can starve the data write after an LCD cursor write. */
    /* HAL's legacy signature is mutable; blocking TX only reads the buffer. */
    return status(HAL_I2C_Master_Transmit(bus->handle,(uint16_t)address<<1,(uint8_t *)data,length,timeout));
}
static IOResult stm32_i2c_read(void *context,uint8_t address,uint8_t *data,uint16_t length,uint32_t timeout) {
    STM32I2CBus *bus=context;
    if(address>0x7F || !data || !length) return IO_INVALID;
    /* A preceding STOP can still be pending. HAL owns the bounded BUSY wait;
     * rejecting it here can starve the data write after an LCD cursor write. */
    return status(HAL_I2C_Master_Receive(bus->handle,(uint16_t)address<<1,data,length,timeout));
}
I2CBus STM32_I2CBus(STM32I2CBus *self) {
    if(!self || !self->handle) return (I2CBus){0};
    return (I2CBus){self,stm32_i2c_write,stm32_i2c_read};
}
static uint32_t stm32_now(void *context) { (void)context;return HAL_GetTick(); }
static void stm32_delay(void *context,uint32_t ms) { (void)context;HAL_Delay(ms); }
Clock STM32_Clock(void) { return (Clock){NULL,stm32_now}; }
DelayProvider STM32_InitDelay(void) { return (DelayProvider){NULL,stm32_delay}; }

static void stm32_traffic_write(void *context,uint8_t first,uint8_t second) {
    STM32TrafficOutput *pins=context;
    uint32_t mask=pins->road1_a|pins->road1_b|pins->road2_a|pins->road2_b;
    uint32_t set=((first&2)?pins->road1_a:0)|((first&1)?pins->road1_b:0)|
                 ((second&2)?pins->road2_a:0)|((second&1)?pins->road2_b:0);
    /* Disjoint masks, one port, one volatile write; unrelated pins untouched. */
    pins->port->BSRR = set | ((mask & ~set) << 16);
}
TrafficPairOutput STM32_TrafficOutput(STM32TrafficOutput *self) {
    if(!self || self->port!=GPIOB)return (TrafficPairOutput){0};
    uint16_t masks[]={self->road1_a,self->road1_b,self->road2_a,self->road2_b};
    uint16_t used=0;
    for(unsigned i=0;i<4;i++) {
        uint16_t bit=masks[i];
        if(!bit || (bit&(bit-1)) || (used&bit))return (TrafficPairOutput){0};
        used|=bit;
    }
    return (TrafficPairOutput){self,stm32_traffic_write};
}
