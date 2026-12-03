#ifndef REUSABLE_DHT20_H
#define REUSABLE_DHT20_H
#include "device_io.h"
typedef struct { float Temperature, Humidity; uint8_t valid, error_count; } DHT20Measurement;
typedef struct {
    I2CBus bus;
    uint32_t timeout_ms;
    DHT20Measurement measurement;
    uint8_t address, startup_status;
    bool pending;
} DHT20Device;
typedef enum {
    DHT20_OK=0, DHT20_NO_PENDING, DHT20_ALREADY_PENDING, DHT20_BUS_BUSY,
    DHT20_TIMEOUT, DHT20_IO_ERROR, DHT20_BAD_STATUS, DHT20_BAD_CRC,
    DHT20_INIT_INCOMPLETE, DHT20_INVALID
} DHT20Result;
/* Copies bus; context/buffers follow DeviceIO ownership. Configure before use;
 * invalid arguments leave self untouched. Reconfigure only when quiescent. */
bool DHT20_Configure(DHT20Device *self,I2CBus bus,uint8_t address,uint32_t timeout_ms);
/* Blocking startup ONLY: existing 20 ms probe and register-reset delay sequence.
 * Attempts all reset registers; reports incomplete reset (including final TX).
 * Startup failures do not alter prior measurement/error count. */
DHT20Result DHT20_Initialize(DHT20Device *self,DelayProvider delay);
DHT20Result DHT20_Trigger(DHT20Device *self);
/* Caller must wait >80 ms after successful Trigger before Fetch. No internal
 * clock/delay: an early Fetch is not detected, so caller owns conversion timing.
 * Fetch consumes pending before I/O. Duplicate trigger/no-pending fetch do no I/O.
 */
DHT20Result DHT20_Fetch(DHT20Device *self);
void DHT20_Cancel(DHT20Device *self);
void DHT20_RecordFailure(DHT20Device *self);
const DHT20Measurement *DHT20_Latest(const DHT20Device *self);
bool DHT20_IsPending(const DHT20Device *self);
uint8_t DHT20_CRC8(const uint8_t *data,uint8_t length);
/* Serialized foreground; no heap, Scheduler, logging, HAL or mutable globals.
 * Same-address devices need separate physical buses/multiplexing, not just self.
 */
#endif
