#ifndef REUSABLE_LCD1602_H
#define REUSABLE_LCD1602_H
#include "device_io.h"
#define LCD1602_ROWS 2
#define LCD1602_COLS 16
typedef struct {
    I2CBus bus;
    Clock clock;
    uint32_t timeout_ms,retry_ms,confirmed_mask,backoff_until_ms;
    char desired[2][17],confirmed[2][17];
    uint8_t address,next_row;
    bool backoff;
} LCD1602Device;
bool LCD1602_Configure(LCD1602Device *self,I2CBus bus,Clock clock,uint8_t address,uint32_t timeout_ms,uint32_t retry_ms);
/* Startup-only blocking sequence; attempt every command/delay, return first error.
 * Reinitialize quiescently after panel power loss; it is not automatic recovery. */
IOResult LCD1602_Initialize(LCD1602Device *self,DelayProvider delay);
bool LCD1602_SetRow(LCD1602Device *self,uint8_t row,const char *text);
bool LCD1602_SetCharacter(LCD1602Device *self,uint8_t row,uint8_t column,char value);
/* At most one cursor + one character transfer. Failed transfer leaves confirmed
 * data untouched; retry deadline samples clock AFTER the failed transaction. */
IOResult LCD1602_Service(LCD1602Device *self);
void LCD1602_InvalidateCache(LCD1602Device *self);
/* Immediate compatibility operations invalidate cache but retain desired text.
 * Subsequent Service restores queued content. Clear includes init-only 2ms wait;
 * no normal buffered runtime call uses DelayProvider. */
IOResult LCD1602_Clear(LCD1602Device *self,DelayProvider delay);
IOResult LCD1602_Cursor(LCD1602Device *self,uint8_t row,uint8_t column);
IOResult LCD1602_WriteString(LCD1602Device *self,const char *text);
/* Caller-owned context, serialized foreground, no heap/HAL/app dependencies.
 * Clock must be monotonic; backoff comparisons assume gaps <2^31 ms.
 * Addresses <=127; retry<=INT32_MAX ms. No physical display readback guarantee. */
#endif
