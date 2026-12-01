/* Standalone C99 example: no platform headers or hardware clock required. */
#include "sw_timer.h"

int main(void) {
    SoftwareTimer led_timer;
    SoftwareTimer sensor_timer;
    SoftwareTimer_Init(&led_timer);
    SoftwareTimer_Init(&sensor_timer);
    SoftwareTimer_Start(&led_timer, 500, 1000);
    SoftwareTimer_Start(&sensor_timer, 4000, 1000);

    /* A real caller supplies monotonic milliseconds at each cooperative poll. */
    SoftwareTimer_Update(&led_timer, 1500);
    SoftwareTimer_Update(&sensor_timer, 1500);
    if (!SoftwareTimer_ConsumeExpiry(&led_timer)) return 1;
    if (SoftwareTimer_ConsumeExpiry(&led_timer)) return 2;
    if (SoftwareTimer_Remaining(&sensor_timer) != 3500) return 3;
    return 0;
}
