#ifndef MOCK_DEVICE_BUS_H
#define MOCK_DEVICE_BUS_H
#include "device_io.h"
#include <assert.h>
#include <string.h>
typedef struct { bool read;uint8_t address;uint16_t length;uint32_t timeout;uint8_t bytes[16]; } MockTransfer;
typedef struct {
    IOResult tx_result,rx_result,fail_result;
    unsigned writes,reads,calls,fail_call;
    uint32_t now,transaction_ms;
    uint8_t status,frame[7];
    MockTransfer log[512];
    uint32_t delays[32];unsigned delay_count;
} MockDeviceBus;
static IOResult mock_write(void *context,uint8_t address,const uint8_t *data,uint16_t length,uint32_t timeout) {
    MockDeviceBus *m=context;m->writes++;m->calls++;
    if(m->calls<=512){MockTransfer *t=&m->log[m->calls-1];*t=(MockTransfer){false,address,length,timeout,{0}};memcpy(t->bytes,data,length<16?length:16);}
    m->now+=m->transaction_ms;
    return m->fail_call==m->calls?m->fail_result:m->tx_result;
}
static IOResult mock_read(void *context,uint8_t address,uint8_t *data,uint16_t length,uint32_t timeout) {
    MockDeviceBus *m=context;m->reads++;m->calls++;
    if(m->calls<=512)m->log[m->calls-1]=(MockTransfer){true,address,length,timeout,{0}};
    m->now+=m->transaction_ms;IOResult result=m->fail_call==m->calls?m->fail_result:m->rx_result;
    if(result==IO_OK){if(length==1)*data=m->status;else if(length==3){data[0]=0;data[1]=0xAA;data[2]=0x55;}else {assert(length==7);memcpy(data,m->frame,7);}}
    return result;
}
static uint32_t mock_now(void *context) { return ((MockDeviceBus *)context)->now; }
static void mock_delay(void *context,uint32_t ms) { MockDeviceBus *m=context;if(m->delay_count<32)m->delays[m->delay_count]=ms;m->delay_count++;m->now+=ms; }
static I2CBus mock_bus(MockDeviceBus *m) { return (I2CBus){m,mock_write,mock_read}; }
static Clock mock_clock(MockDeviceBus *m) { return (Clock){m,mock_now}; }
static DelayProvider mock_delays(MockDeviceBus *m) { return (DelayProvider){m,mock_delay}; }
#endif
