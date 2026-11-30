/* Traffic light driver: retain existing APIs and AB hardware mapping. */
#include "traffic_light.h"
#include "main.h"

#define TL_MASK (TL1_A_Pin | TL1_B_Pin | TL2_A_Pin | TL2_B_Pin)
/* Two-bit hardware codes: OFF=00, AMBER=01, GREEN=10, RED=11. */
static uint8_t road1 = 3, road2 = 3;

static void traffic_write(uint8_t first, uint8_t second) {
    if (first == 2 && second == 2) first = second = 3;
    uint32_t set = ((first & 2) ? TL1_A_Pin : 0) |
                   ((first & 1) ? TL1_B_Pin : 0) |
                   ((second & 2) ? TL2_A_Pin : 0) |
                   ((second & 1) ? TL2_B_Pin : 0);
    uint32_t reset = TL_MASK & ~set;
    /* Single write; disjoint masks preserve unrelated pins. */
    GPIOB->BSRR = set | (reset << 16);
    road1 = first;
    road2 = second;
}

void TL1_Set_Off(void)    { traffic_write(0, road2); }
void TL1_Set_Yellow(void) { traffic_write(1, road2); }
void TL1_Set_Green(void)  { traffic_write(2, road2); }
void TL1_Set_Red(void)    { traffic_write(3, road2); }
void TL2_Set_Off(void)    { traffic_write(road1, 0); }
void TL2_Set_Yellow(void) { traffic_write(road1, 1); }
void TL2_Set_Green(void)  { traffic_write(road1, 2); }
void TL2_Set_Red(void)    { traffic_write(road1, 3); }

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
