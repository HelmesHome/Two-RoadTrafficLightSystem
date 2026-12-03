/* Legacy application mapping; all logical state belongs to the instance. */
#include "traffic_light.h"
#include "traffic_pair.h"
#include "device_io_stm32.h"
static TrafficPair application_traffic;
static bool traffic_configured;
static STM32TrafficOutput traffic_pins={GPIOB,TL1_A_Pin,TL1_B_Pin,TL2_A_Pin,TL2_B_Pin};
static void ensure_traffic(void) {
    if(!traffic_configured) {
        if(!TrafficPair_Configure(&application_traffic,STM32_TrafficOutput(&traffic_pins)))Error_Handler();
        traffic_configured=true;
    }
}
static void traffic_write(uint8_t first,uint8_t second) {
    ensure_traffic();(void)TrafficPair_SetPair(&application_traffic,first,second);
}
void TL1_Set_Off(void)    { ensure_traffic(); (void)TrafficPair_SetRoad1(&application_traffic,0); }
void TL1_Set_Yellow(void) { ensure_traffic(); (void)TrafficPair_SetRoad1(&application_traffic,1); }
void TL1_Set_Green(void)  { ensure_traffic(); (void)TrafficPair_SetRoad1(&application_traffic,2); }
void TL1_Set_Red(void)    { ensure_traffic(); (void)TrafficPair_SetRoad1(&application_traffic,3); }
void TL2_Set_Off(void)    { ensure_traffic(); (void)TrafficPair_SetRoad2(&application_traffic,0); }
void TL2_Set_Yellow(void) { ensure_traffic(); (void)TrafficPair_SetRoad2(&application_traffic,1); }
void TL2_Set_Green(void)  { ensure_traffic(); (void)TrafficPair_SetRoad2(&application_traffic,2); }
void TL2_Set_Red(void)    { ensure_traffic(); (void)TrafficPair_SetRoad2(&application_traffic,3); }

void traffic_set_pair(Traffic_Pair_State state) {
    switch (state) {
        case TL_PAIR_RED_GREEN: traffic_write(3, 2); break;
        case TL_PAIR_RED_AMBER: traffic_write(3, 1); break;
        case TL_PAIR_GREEN_RED:
        case TL_PAIR_TUNE_GREEN_ON: traffic_write(2, 3); break;
        case TL_PAIR_AMBER_RED: traffic_write(1, 3); break;
        case TL_PAIR_ALL_AMBER: traffic_write(1, 1); break;
        case TL_PAIR_TUNE_GREEN_OFF: traffic_write(0, 3); break;
        case TL_PAIR_OFF: traffic_write(0, 0); break;
        case TL_PAIR_ALL_RED:
        default: traffic_write(3, 3); break;
    }
}
