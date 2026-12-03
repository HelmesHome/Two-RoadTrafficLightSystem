#ifndef DEVICE_IO_H
#define DEVICE_IO_H
#include <stdint.h>
#include <stdbool.h>
typedef enum { IO_OK=0, IO_BUSY, IO_TIMEOUT, IO_ERROR, IO_INVALID } IOResult;
/* Synchronous borrowed buffers; addresses are 7-bit, never shifted here.
 * Contexts must outlive users. write must not modify data or retain pointers.
 * No concurrency/latency guarantee: serialize shared transports externally. */
typedef struct {
    void *context;
    IOResult (*write)(void *, uint8_t address, const uint8_t *, uint16_t length, uint32_t timeout_ms);
    IOResult (*read)(void *, uint8_t address, uint8_t *, uint16_t length, uint32_t timeout_ms);
} I2CBus;
typedef struct { void *context; uint32_t (*now_ms)(void *); } Clock;
/* Blocking initialization ONLY; not a runtime timer or scheduled wait. */
typedef struct { void *context; void (*wait_ms)(void *, uint32_t); } DelayProvider;
/* One complete pair command; no physical feedback/failure channel. */
typedef struct { void *context; void (*write)(void *, uint8_t road1, uint8_t road2); } TrafficPairOutput;
#endif
