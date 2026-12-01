#include "reusable_lcd1602.h"
#include "device/mock_device_bus.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void configure(LCD1602Device *d,MockDeviceBus *m) {
    *m=(MockDeviceBus){0};
    assert(LCD1602_Configure(d,mock_bus(m),mock_clock(m),0x21,2,500));
}
static void flush(LCD1602Device *d) {
    for(unsigned i=0;i<32;i++)assert(LCD1602_Service(d)==IO_OK);
    assert(d->confirmed_mask==UINT32_MAX);
}
int main(void) {
    LCD1602Device d,other;MockDeviceBus m,n;
    configure(&d,&m);
    assert(!LCD1602_Configure(NULL,mock_bus(&m),mock_clock(&m),0x21,2,500));
    assert(!LCD1602_Configure(&other,mock_bus(&m),mock_clock(&m),128,2,500));
    assert(!LCD1602_Configure(&other,mock_bus(&m),mock_clock(&m),0x21,2,UINT32_MAX));
    assert(LCD1602_Initialize(&d,mock_delays(&m))==IO_OK);
    const uint8_t commands[]={0x30,0x30,0x30,0x20,0x28,0x08,0x01,0x06,0x0C};
    for(unsigned i=0;i<9;i++) {
        uint8_t high=commands[i]&0xF0,low=(uint8_t)(commands[i]<<4);
        const uint8_t expected[]={high|0x0C,high|0x08,low|0x0C,low|0x08};
        assert(!memcmp(m.log[i].bytes,expected,4));
    }
    assert(m.writes==9 && m.now==82 && m.delay_count==10);
    assert(m.log[0].address==0x21 && m.log[0].timeout==2 && m.log[0].length==4);
    const uint8_t first[]={0x3C,0x38,0x0C,0x08};
    assert(!memcmp(m.log[0].bytes,first,4));
    assert(LCD1602_SetRow(&d,0,"A"));
    assert(d.desired[0][1]==' ' && d.desired[0][16]==0);
    assert(LCD1602_SetRow(&d,1,"12345678901234567890"));
    assert(!memcmp(d.desired[1],"1234567890123456",16));
    assert(!LCD1602_SetRow(&d,2,"x") && !LCD1602_SetRow(&d,0,NULL));
    assert(!LCD1602_SetCharacter(&d,0,16,'x'));
    unsigned before=m.calls;
    assert(LCD1602_Service(&d)==IO_OK && m.calls==before+2 && d.confirmed_mask==1);
    const uint8_t letter_a[]={0x4D,0x49,0x1D,0x19};
    assert(!memcmp(m.log[before+1].bytes,letter_a,4));
    assert(LCD1602_Service(&d)==IO_OK && d.confirmed_mask==0x10001);
    flush(&d);before=m.calls;assert(LCD1602_Service(&d)==IO_OK && m.calls==before);
    assert(LCD1602_SetCharacter(&d,0,0,0));assert(LCD1602_Service(&d)==IO_OK);
    assert(d.confirmed[0][0]==0 && (d.confirmed_mask&1));
    before=m.calls;assert(LCD1602_Service(&d)==IO_OK && m.calls==before);
    assert(LCD1602_Cursor(&d,0,0)==IO_OK && !d.confirmed_mask);
    flush(&d);assert(LCD1602_WriteString(&d,"raw")==IO_OK && !d.confirmed_mask);
    flush(&d);before=m.now;assert(LCD1602_Clear(&d,mock_delays(&m))==IO_OK);
    assert(m.now==before+2 && !d.confirmed_mask && d.desired[0][0]==0);
    assert(LCD1602_Cursor(&d,2,0)==IO_INVALID && LCD1602_WriteString(&d,NULL)==IO_INVALID);
    for(unsigned failure=1;failure<=2;failure++) {
        configure(&d,&m);m.now=UINT32_MAX-200;m.transaction_ms=3;
        m.fail_call=failure;m.fail_result=IO_TIMEOUT;
        assert(LCD1602_Service(&d)==IO_TIMEOUT && m.calls==failure);
        assert(!d.confirmed_mask && d.backoff);
        assert(d.backoff_until_ms==m.now+500);
        before=m.calls;m.now=d.backoff_until_ms-1;
        assert(LCD1602_Service(&d)==IO_BUSY && m.calls==before);
        m.now++;assert(LCD1602_Service(&d)==IO_OK && m.calls==before+2);
        assert(!d.backoff);flush(&d);
    }
    configure(&d,&m);m.fail_call=1;m.fail_result=IO_ERROR;
    assert(LCD1602_Initialize(&d,mock_delays(&m))==IO_ERROR && m.calls==9 && m.now==82);
    configure(&d,&m);configure(&other,&n);
    assert(LCD1602_SetRow(&d,0,"one") && LCD1602_SetRow(&other,0,"two"));
    flush(&d);assert(!other.confirmed_mask && !n.calls);flush(&other);
    assert(d.confirmed[0][0]=='o' && other.confirmed[0][0]=='t');
    printf("LCD1602 encoding/cache/fairness/fault/backoff/wrap/two-instance tests PASS; host size=%lu\n",(unsigned long)sizeof d);
    return 0;
}
