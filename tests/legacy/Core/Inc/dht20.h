#ifndef INC_DHT20_H_
#define INC_DHT20_H_
#include "reusable_dht20.h"
typedef DHT20Measurement DHT20_Data_t;
/* Read-only compatibility view: the generic instance owns the only measurement. */
const DHT20_Data_t *DHT20_ApplicationLatest(void);
#define DHT20_Data (*DHT20_ApplicationLatest())
void DHT20_Init(void);
void Task_DHT20_Trigger(void);
void Task_DHT20_Fetch_And_Print(void);
#endif
