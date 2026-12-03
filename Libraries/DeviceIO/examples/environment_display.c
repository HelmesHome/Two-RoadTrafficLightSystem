/* Portable lab monitor: no traffic modules, scheduler, HAL or wall-clock waits. */
#include "reusable_dht20.h"
#include "reusable_lcd1602.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct { uint32_t ms;unsigned panel_writes;bool triggered; } MockBoard;
static uint32_t now_ms(void *context) { return ((MockBoard *)context)->ms; }
static void startup_wait(void *context,uint32_t delay) { ((MockBoard *)context)->ms+=delay; }
static IOResult write_bus(void *context,uint8_t address,const uint8_t *data,uint16_t length,uint32_t timeout) {
    MockBoard *board=context;(void)timeout;
    if(address==0x21) { assert(length==4);board->panel_writes++; }
    else { assert(address==0x38);if(length==3) { assert(data[0]==0xAC && data[1]==0x33 && data[2]==0);board->triggered=true; } }
    return IO_OK;
}
static IOResult read_bus(void *context,uint8_t address,uint8_t *data,uint16_t length,uint32_t timeout) {
    MockBoard *board=context;(void)timeout;assert(address==0x38);
    if(length==1)*data=0x18;
    else { /* Known 50% RH / 25 C frame, including CRC-8. */
        const uint8_t frame[]={0x18,0x80,0,0x06,0,0,0x23};
        assert(board->triggered && length==7);memcpy(data,frame,7);board->triggered=false;
    }
    return IO_OK;
}
int main(void) {
    MockBoard board={0};I2CBus bus={&board,write_bus,read_bus};
    Clock clock={&board,now_ms};DelayProvider init_delay={&board,startup_wait};
    DHT20Device sensor;LCD1602Device display;
    assert(DHT20_Configure(&sensor,bus,0x38,3));
    assert(LCD1602_Configure(&display,bus,clock,0x21,2,500));
    assert(DHT20_Initialize(&sensor,init_delay)==DHT20_OK);
    assert(LCD1602_Initialize(&display,init_delay)==IO_OK);
    assert(DHT20_Trigger(&sensor)==DHT20_OK);
    board.ms+=100; /* Application's conversion wait; not a driver delay. */
    assert(DHT20_Fetch(&sensor)==DHT20_OK);
    const DHT20Measurement *sample=DHT20_Latest(&sensor);char row[17];
    assert(sample->valid && sample->Temperature==25 && sample->Humidity==50);
    snprintf(row,sizeof row,"%d C   %d %% RH",(int)sample->Temperature,(int)sample->Humidity);
    assert(LCD1602_SetRow(&display,0,"Lab monitor"));assert(LCD1602_SetRow(&display,1,row));
    for(unsigned i=0;i<32;i++)assert(LCD1602_Service(&display)==IO_OK);
    assert(display.confirmed_mask==UINT32_MAX && board.panel_writes==9+64);
    unsigned before=board.panel_writes;assert(LCD1602_Service(&display)==IO_OK && board.panel_writes==before);
    puts("Portable environmental-display example PASS: 25 C / 50% RH, no HAL or traffic application");
    return 0;
}
