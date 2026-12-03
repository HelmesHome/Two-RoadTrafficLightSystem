#include "reusable_dht20.h"
#include "device/mock_device_bus.h"
#include <stdio.h>
#include <math.h>
static void frame(MockDeviceBus *m,uint32_t humidity,uint32_t temperature) {
 m->frame[0]=0x18;m->frame[1]=(uint8_t)(humidity>>12);m->frame[2]=(uint8_t)(humidity>>4);
 m->frame[3]=(uint8_t)((humidity<<4)|(temperature>>16));m->frame[4]=(uint8_t)(temperature>>8);m->frame[5]=(uint8_t)temperature;
 m->frame[6]=DHT20_CRC8(m->frame,6);
}
static void sample(DHT20Device *d) { assert(DHT20_Trigger(d)==DHT20_OK);assert(DHT20_Fetch(d)==DHT20_OK); }
int main(void) {
 const uint8_t known[]={0x18,0x80,0,0x06,0,0};assert(DHT20_CRC8(known,6)==0x23);
 MockDeviceBus m={0};m.status=0x18;DHT20Device d;
 assert(!DHT20_Configure(NULL,mock_bus(&m),0x38,3));assert(!DHT20_Configure(&d,(I2CBus){0},0x38,3));
 assert(!DHT20_Configure(&d,mock_bus(&m),0x80,3));assert(DHT20_Configure(&d,mock_bus(&m),0x38,3));
 assert(DHT20_Initialize(&d,(DelayProvider){0})==DHT20_INVALID);
 assert(DHT20_Initialize(&d,mock_delays(&m))==DHT20_OK && m.calls==2 && m.now==20);
 assert(m.log[0].address==0x38 && m.log[0].timeout==3 && m.log[0].bytes[0]==0x71 && m.log[1].read);
 memset(&m,0,sizeof m);assert(DHT20_Initialize(&d,mock_delays(&m))==DHT20_OK && m.calls==11 && m.now==95);
 assert(m.log[2].bytes[0]==0x1B && m.log[4].bytes[0]==0xBB && m.log[4].bytes[1]==0xAA);
 assert(m.log[5].bytes[0]==0x1C && m.log[7].bytes[0]==0xBC && m.log[8].bytes[0]==0x1E && m.log[10].bytes[0]==0xBE);
 memset(&m,0,sizeof m);m.fail_call=5;m.fail_result=IO_ERROR;
 assert(DHT20_Initialize(&d,mock_delays(&m))==DHT20_INIT_INCOMPLETE && m.calls==11 && m.now==95);
 memset(&m,0,sizeof m);m.tx_result=IO_TIMEOUT;assert(DHT20_Initialize(&d,mock_delays(&m))==DHT20_TIMEOUT && m.reads==0);
 m.tx_result=IO_OK;m.rx_result=IO_ERROR;assert(DHT20_Initialize(&d,mock_delays(&m))==DHT20_IO_ERROR);
 m.rx_result=IO_OK;frame(&m,524288,393216);
 assert(DHT20_Fetch(&d)==DHT20_NO_PENDING);unsigned before=m.calls;
 assert(DHT20_Trigger(&d)==DHT20_OK && DHT20_IsPending(&d));
 assert(m.log[m.calls-1].length==3 && !memcmp(m.log[m.calls-1].bytes,"\xAC\x33\x00",3));
 assert(DHT20_Trigger(&d)==DHT20_ALREADY_PENDING && m.calls==before+1);
 assert(DHT20_Initialize(&d,mock_delays(&m))==DHT20_ALREADY_PENDING);
 /* Early fetch is explicitly caller-owned: scripted ready data is accepted. */
 assert(DHT20_Fetch(&d)==DHT20_OK && !d.pending && d.measurement.Temperature==25 && d.measurement.Humidity==50);
 float temperature=d.measurement.Temperature;m.frame[6]^=1;
 assert(DHT20_Trigger(&d)==DHT20_OK && DHT20_Fetch(&d)==DHT20_BAD_CRC);
 assert(d.measurement.valid && d.measurement.error_count==1 && d.measurement.Temperature==temperature);
 m.frame[0]=0x98;assert(DHT20_Trigger(&d)==DHT20_OK && DHT20_Fetch(&d)==DHT20_BAD_STATUS);assert(!d.measurement.valid);
 m.frame[0]=0;assert(DHT20_Trigger(&d)==DHT20_OK && DHT20_Fetch(&d)==DHT20_BAD_STATUS);
 for(unsigned i=0;i<300;i++)DHT20_RecordFailure(&d);assert(d.measurement.error_count==255 && d.measurement.Temperature==temperature);
 frame(&m,0,131072);sample(&d);assert(d.measurement.valid && !d.measurement.error_count && d.measurement.Temperature==-25 && d.measurement.Humidity==0);
 frame(&m,1048575,1048575);sample(&d);assert(d.measurement.Humidity>99.99f && d.measurement.Humidity<=100);
 m.tx_result=IO_BUSY;assert(DHT20_Trigger(&d)==DHT20_BUS_BUSY && !d.pending);
 m.tx_result=IO_OK;m.rx_result=IO_TIMEOUT;assert(DHT20_Trigger(&d)==DHT20_OK && DHT20_Fetch(&d)==DHT20_TIMEOUT && !d.pending);
 m.rx_result=IO_OK;sample(&d);assert(d.measurement.valid && !d.measurement.error_count);
 assert(DHT20_Trigger(&d)==DHT20_OK);DHT20_Cancel(&d);before=m.calls;assert(DHT20_Fetch(&d)==DHT20_NO_PENDING && m.calls==before);
 MockDeviceBus other={0};DHT20Device second;assert(DHT20_Configure(&second,mock_bus(&other),0x38,7));frame(&other,524288,393216);sample(&second);
 assert(second.measurement.Temperature==25 && d.measurement.Temperature!=25);
 m.tx_result=IO_ERROR;bool valid=d.measurement.valid;assert(DHT20_Initialize(&d,mock_delays(&m))==DHT20_IO_ERROR && d.measurement.valid==valid);
 assert(mock_clock(&m).now_ms(&m)==m.now); /* Shared mock clock has no HAL dependency. */
 printf("DHT20 portable protocol/fault/lifecycle/two-instance tests PASS; host size=%u\n",(unsigned)sizeof(DHT20Device));return 0;
}
