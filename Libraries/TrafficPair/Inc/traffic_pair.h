#ifndef REUSABLE_TRAFFIC_PAIR_H
#define REUSABLE_TRAFFIC_PAIR_H
#include "device_io.h"
typedef enum { TRAFFIC_OFF=0, TRAFFIC_AMBER=1, TRAFFIC_GREEN=2, TRAFFIC_RED=3 } TrafficCode;
typedef struct {
    TrafficPairOutput output;
    uint8_t road1,road2;
} TrafficPair;
/* Caller owns self and borrowed output context. Configure emits NO output and
 * seeds the commanded state to all-red. Call SetPair to latch hardware safely.
 * Serialize operations; the context reports commands, not physical readback. */
bool TrafficPair_Configure(TrafficPair *self,TrafficPairOutput output);
/* Exactly one paired callback; invalid codes/double-green command all-red and
 * return false. Other combinations, including all-off/all-amber, are valid. */
bool TrafficPair_SetPair(TrafficPair *self,uint8_t road1,uint8_t road2);
bool TrafficPair_SetRoad1(TrafficPair *self,uint8_t code);
bool TrafficPair_SetRoad2(TrafficPair *self,uint8_t code);
#endif
