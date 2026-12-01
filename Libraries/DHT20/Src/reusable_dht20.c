#include "reusable_dht20.h"
#include <stddef.h>
uint8_t DHT20_CRC8(const uint8_t *data,uint8_t length) {
    uint8_t crc=0xFF;
    for(uint8_t i=0;i<length;i++) {
        crc^=data[i];
        for(uint8_t bit=0;bit<8;bit++) crc=(crc&0x80)?(uint8_t)((crc<<1)^0x31):(uint8_t)(crc<<1);
    }
    return crc;
}
bool DHT20_Configure(DHT20Device *self,I2CBus bus,uint8_t address,uint32_t timeout_ms) {
    if(!self || !bus.write || !bus.read || address>0x7F) return false;
    *self=(DHT20Device){0};self->bus=bus;self->address=address;self->timeout_ms=timeout_ms;return true;
}
static DHT20Result io_status(IOResult status) {
    switch(status) {case IO_OK:return DHT20_OK;case IO_BUSY:return DHT20_BUS_BUSY;
        case IO_TIMEOUT:return DHT20_TIMEOUT;default:return DHT20_IO_ERROR;}
}
static IOResult write_bytes(DHT20Device *self,const uint8_t *data,uint16_t length) {
    return self->bus.write(self->bus.context,self->address,data,length,self->timeout_ms);
}
static IOResult read_bytes(DHT20Device *self,uint8_t *data,uint16_t length) {
    return self->bus.read(self->bus.context,self->address,data,length,self->timeout_ms);
}
static IOResult reset_register(DHT20Device *self,DelayProvider delay,uint8_t reg) {
    uint8_t tx[3]={reg,0,0},rx[3]={0};
    IOResult result=write_bytes(self,tx,3);if(result!=IO_OK)return result;
    delay.wait_ms(delay.context,5);result=read_bytes(self,rx,3);if(result!=IO_OK)return result;
    delay.wait_ms(delay.context,10);tx[0]=(uint8_t)(0xB0|reg);tx[1]=rx[1];tx[2]=rx[2];
    result=write_bytes(self,tx,3);delay.wait_ms(delay.context,10);return result;
}
DHT20Result DHT20_Initialize(DHT20Device *self,DelayProvider delay) {
    if(!delay.wait_ms) return DHT20_INVALID;
    if(self->pending) return DHT20_ALREADY_PENDING;
    uint8_t command=0x71,status=0;delay.wait_ms(delay.context,20);
    IOResult result=write_bytes(self,&command,1);if(result!=IO_OK)return io_status(result);
    result=read_bytes(self,&status,1);if(result!=IO_OK)return io_status(result);
    self->startup_status=status;
    if((status&0x18)==0x18)return DHT20_OK;
    bool complete=true;
    const uint8_t registers[]={0x1B,0x1C,0x1E};
    for(unsigned i=0;i<3;i++)if(reset_register(self,delay,registers[i])!=IO_OK)complete=false;
    return complete?DHT20_OK:DHT20_INIT_INCOMPLETE;
}
void DHT20_RecordFailure(DHT20Device *self) {
    if(self->measurement.error_count<255)self->measurement.error_count++;
    if(self->measurement.error_count>=2)self->measurement.valid=0;
}
DHT20Result DHT20_Trigger(DHT20Device *self) {
    if(self->pending)return DHT20_ALREADY_PENDING;
    const uint8_t command[]={0xAC,0x33,0};IOResult result=write_bytes(self,command,3);
    if(result!=IO_OK){DHT20_RecordFailure(self);return io_status(result);}
    self->pending=true;return DHT20_OK;
}
DHT20Result DHT20_Fetch(DHT20Device *self) {
    if(!self->pending)return DHT20_NO_PENDING;
    self->pending=false;uint8_t frame[7];IOResult result=read_bytes(self,frame,7);
    DHT20Result failure=DHT20_OK;
    if(result!=IO_OK)failure=io_status(result);
    else if((frame[0]&0x98)!=0x18)failure=DHT20_BAD_STATUS;
    else if(DHT20_CRC8(frame,6)!=frame[6])failure=DHT20_BAD_CRC;
    if(failure!=DHT20_OK){DHT20_RecordFailure(self);return failure;}
    uint32_t raw_h=((uint32_t)frame[1]<<12)|((uint32_t)frame[2]<<4)|(frame[3]>>4);
    uint32_t raw_t=((uint32_t)(frame[3]&15)<<16)|((uint32_t)frame[4]<<8)|frame[5];
    float humidity=(float)raw_h*100.0f/1048576.0f;
    if(humidity<0)humidity=0;
    if(humidity>100)humidity=100;
    self->measurement=(DHT20Measurement){(float)raw_t*200.0f/1048576.0f-50.0f,humidity,1,0};return DHT20_OK;
}
void DHT20_Cancel(DHT20Device *self) { self->pending=false; }
bool DHT20_IsPending(const DHT20Device *self) { return self->pending; }
const DHT20Measurement *DHT20_Latest(const DHT20Device *self) { return &self->measurement; }
