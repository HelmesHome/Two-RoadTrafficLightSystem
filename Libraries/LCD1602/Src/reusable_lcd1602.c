#include "reusable_lcd1602.h"
#include <stddef.h>
#include <string.h>
bool LCD1602_Configure(LCD1602Device *self,I2CBus bus,Clock clock,uint8_t address,uint32_t timeout_ms,uint32_t retry_ms) {
    if(!self || !bus.write || !clock.now_ms || address>0x7F || retry_ms>INT32_MAX)return false;
    *self=(LCD1602Device){0};self->bus=bus;self->clock=clock;self->address=address;self->timeout_ms=timeout_ms;self->retry_ms=retry_ms;
    for(unsigned row=0;row<2;row++)memset(self->desired[row],' ',16);
    return true;
}
static IOResult send_byte(LCD1602Device *self,uint8_t value,bool data) {
    uint8_t high=value&0xF0,low=(uint8_t)(value<<4),rs=data?1:0;
    const uint8_t bytes[]={high|0x0C|rs,high|0x08|rs,low|0x0C|rs,low|0x08|rs};
    return self->bus.write(self->bus.context,self->address,bytes,4,self->timeout_ms);
}
void LCD1602_InvalidateCache(LCD1602Device *self) {
    self->confirmed_mask=0;memset(self->confirmed,0,sizeof(self->confirmed));
}
IOResult LCD1602_Initialize(LCD1602Device *self,DelayProvider delay) {
    if(!delay.wait_ms)return IO_INVALID;
    const uint8_t commands[]={0x30,0x30,0x30,0x20,0x28,0x08,0x01,0x06,0x0C};
    const uint8_t waits[]={5,1,10,10,1,1,2,1,1};
    LCD1602_InvalidateCache(self);delay.wait_ms(delay.context,50);IOResult first=IO_OK;
    for(unsigned i=0;i<sizeof(commands);i++) {
        IOResult result=send_byte(self,commands[i],false);if(first==IO_OK)first=result;
        delay.wait_ms(delay.context,waits[i]);
    }
    return first;
}
bool LCD1602_SetRow(LCD1602Device *self,uint8_t row,const char *text) {
    if(row>=2 || !text)return false;
    char padded[17];unsigned i=0;
    for(;i<16 && text[i];i++)padded[i]=text[i];
    while(i<16)padded[i++]=' ';
    padded[16]=0;memcpy(self->desired[row],padded,17);return true;
}
bool LCD1602_SetCharacter(LCD1602Device *self,uint8_t row,uint8_t column,char value) {
    if(row>=2 || column>=16)return false;
    self->desired[row][column]=value;return true;
}
IOResult LCD1602_Service(LCD1602Device *self) {
    uint32_t now=self->clock.now_ms(self->clock.context);
    if(self->backoff && (int32_t)(now-self->backoff_until_ms)<0)return IO_BUSY;
    for(unsigned scan=0;scan<2;scan++) {
        uint8_t row=self->next_row;self->next_row=(uint8_t)(1-row);
        for(uint8_t col=0;col<16;col++) {
            uint32_t bit=UINT32_C(1)<<(row*16+col);
            if((self->confirmed_mask&bit) && self->desired[row][col]==self->confirmed[row][col])continue;
            IOResult result=send_byte(self,(uint8_t)((row?0xC0:0x80)+col),false);
            if(result==IO_OK)result=send_byte(self,(uint8_t)self->desired[row][col],true);
            if(result!=IO_OK) {
                self->backoff=true;
                self->backoff_until_ms=self->clock.now_ms(self->clock.context)+self->retry_ms;return result;
            }
            self->confirmed[row][col]=self->desired[row][col];self->confirmed_mask|=bit;self->backoff=false;return IO_OK;
        }
    }
    return IO_OK;
}
IOResult LCD1602_Clear(LCD1602Device *self,DelayProvider delay) {
    if(!delay.wait_ms)return IO_INVALID;
    LCD1602_InvalidateCache(self);IOResult result=send_byte(self,0x01,false);delay.wait_ms(delay.context,2);return result;
}
IOResult LCD1602_Cursor(LCD1602Device *self,uint8_t row,uint8_t column) {
    if(row>=2 || column>=16)return IO_INVALID;
    LCD1602_InvalidateCache(self);return send_byte(self,(uint8_t)((row?0xC0:0x80)+column),false);
}
IOResult LCD1602_WriteString(LCD1602Device *self,const char *text) {
    if(!text)return IO_INVALID;
    LCD1602_InvalidateCache(self);
    for(unsigned i=0;i<16 && text[i];i++){IOResult result=send_byte(self,(uint8_t)text[i],true);if(result!=IO_OK)return result;}
    return IO_OK;
}
