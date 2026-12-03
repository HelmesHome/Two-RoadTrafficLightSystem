#include "sw_timer.h"
#include <assert.h>
#include <stdio.h>

static void initialization(void) {
    SoftwareTimer timer;
    SoftwareTimer_Init(&timer);
    assert(SoftwareTimer_Remaining(&timer) == 0);
    assert(!SoftwareTimer_ConsumeExpiry(&timer));
    SoftwareTimer_Update(&timer, 12345);
    assert(SoftwareTimer_Remaining(&timer) == 0);
    puts("TMR-01 initialization PASS");
}

static void expiration_and_consumption(void) {
    SoftwareTimer timer;
    SoftwareTimer_Init(&timer);
    SoftwareTimer_Start(&timer, 100, 50);
    SoftwareTimer_Update(&timer, 149);
    assert(SoftwareTimer_Remaining(&timer) == 1);
    assert(!SoftwareTimer_ConsumeExpiry(&timer));
    SoftwareTimer_Update(&timer, 150);
    assert(SoftwareTimer_Remaining(&timer) == 0);
    /* An event survives additional polls until explicitly consumed. */
    SoftwareTimer_Update(&timer, 1000);
    assert(SoftwareTimer_ConsumeExpiry(&timer));
    assert(!SoftwareTimer_ConsumeExpiry(&timer));
    SoftwareTimer_Update(&timer, 2000);
    assert(!SoftwareTimer_ConsumeExpiry(&timer));
    puts("TMR-02 normal expiration PASS");
    puts("TMR-03 expiry consumed exactly once PASS");
}

static void restart_and_stop(void) {
    SoftwareTimer timer;
    SoftwareTimer_Init(&timer);
    SoftwareTimer_Start(&timer, 100, 0);
    SoftwareTimer_Update(&timer, 80);
    SoftwareTimer_Start(&timer, 50, 80);
    SoftwareTimer_Update(&timer, 100);
    assert(SoftwareTimer_Remaining(&timer) == 30);
    assert(!SoftwareTimer_ConsumeExpiry(&timer));
    SoftwareTimer_Update(&timer, 130);
    /* Restart discards an unconsumed expiry. */
    SoftwareTimer_Start(&timer, 10, 130);
    assert(!SoftwareTimer_ConsumeExpiry(&timer));
    SoftwareTimer_Update(&timer, 140);
    assert(SoftwareTimer_ConsumeExpiry(&timer));
    SoftwareTimer_Stop(&timer);
    SoftwareTimer_Stop(&timer);
    SoftwareTimer_Start(&timer, 10, 150);
    SoftwareTimer_Stop(&timer);
    SoftwareTimer_Update(&timer, 500);
    assert(SoftwareTimer_Remaining(&timer) == 0);
    assert(!SoftwareTimer_ConsumeExpiry(&timer));
    SoftwareTimer_Start(&timer, 1, 500);
    SoftwareTimer_Update(&timer, 501);
    SoftwareTimer_Stop(&timer); /* Cancel pending expiry too. */
    assert(!SoftwareTimer_ConsumeExpiry(&timer));
    for (unsigned i = 0; i < 1000; i++) {
        SoftwareTimer_Start(&timer, 10, i);
        SoftwareTimer_Stop(&timer);
        assert(!SoftwareTimer_ConsumeExpiry(&timer));
    }
    SoftwareTimer_Start(&timer, 0, 1000);
    SoftwareTimer_Init(&timer); /* Reinitialization cancels everything. */
    assert(!SoftwareTimer_ConsumeExpiry(&timer));
    puts("TMR-04 restart PASS");
    puts("TMR-05 stop and repeated start/stop PASS");
}

static void remaining_and_zero(void) {
    SoftwareTimer timer;
    SoftwareTimer_Init(&timer);
    SoftwareTimer_Start(&timer, 1000, 123);
    assert(SoftwareTimer_Remaining(&timer) == 1000);
    SoftwareTimer_Update(&timer, 123);
    assert(SoftwareTimer_Remaining(&timer) == 1000);
    SoftwareTimer_Update(&timer, 423);
    assert(SoftwareTimer_Remaining(&timer) == 700);
    SoftwareTimer_Update(&timer, 1000);
    assert(SoftwareTimer_Remaining(&timer) == 123);
    /* Remaining is a read-only snapshot, not an implicit clock poll. */
    assert(SoftwareTimer_Remaining(&timer) == 123);
    SoftwareTimer_Start(&timer, 0, 1000);
    assert(SoftwareTimer_Remaining(&timer) == 0);
    SoftwareTimer_Update(&timer, 2000);
    assert(SoftwareTimer_ConsumeExpiry(&timer));
    assert(!SoftwareTimer_ConsumeExpiry(&timer));
    SoftwareTimer_Start(&timer, 0, 2000);
    SoftwareTimer_Stop(&timer);
    assert(!SoftwareTimer_ConsumeExpiry(&timer));
    puts("TMR-06 remaining time PASS");
    puts("TMR-07 zero duration PASS");
}

static void wraparound(void) {
    SoftwareTimer timer;
    SoftwareTimer_Init(&timer);
    SoftwareTimer_Start(&timer, 40, UINT32_MAX - 15U);
    SoftwareTimer_Update(&timer, UINT32_MAX);
    assert(SoftwareTimer_Remaining(&timer) == 25);
    SoftwareTimer_Update(&timer, 0);
    assert(SoftwareTimer_Remaining(&timer) == 24);
    SoftwareTimer_Update(&timer, 23);
    assert(SoftwareTimer_Remaining(&timer) == 1);
    SoftwareTimer_Update(&timer, 24);
    assert(SoftwareTimer_ConsumeExpiry(&timer));
    SoftwareTimer_Start(&timer, UINT32_MAX, 1);
    SoftwareTimer_Update(&timer, UINT32_MAX);
    assert(SoftwareTimer_Remaining(&timer) == 1);
    SoftwareTimer_Update(&timer, 0);
    assert(SoftwareTimer_ConsumeExpiry(&timer));
    SoftwareTimer_Start(&timer, 1, UINT32_MAX);
    SoftwareTimer_Update(&timer, 0);
    assert(SoftwareTimer_ConsumeExpiry(&timer));
    puts("TMR-08 timestamp wrap and maximum duration PASS");
}

static void independent_and_delayed(void) {
    SoftwareTimer timers[3];
    for (unsigned i = 0; i < 3; i++) SoftwareTimer_Init(&timers[i]);
    SoftwareTimer_Start(&timers[0], 50, 100);
    SoftwareTimer_Start(&timers[1], 100, 120);
    SoftwareTimer_Start(&timers[2], 200, 100);
    SoftwareTimer_Update(&timers[0], 150);
    assert(SoftwareTimer_ConsumeExpiry(&timers[0]));
    assert(SoftwareTimer_Remaining(&timers[1]) == 100);
    SoftwareTimer_Update(&timers[1], 150);
    assert(SoftwareTimer_Remaining(&timers[1]) == 70);
    SoftwareTimer_Stop(&timers[2]);
    SoftwareTimer_Update(&timers[1], 10000); /* Single delayed poll expires once. */
    assert(SoftwareTimer_ConsumeExpiry(&timers[1]));
    assert(!SoftwareTimer_ConsumeExpiry(&timers[1]));
    assert(!SoftwareTimer_ConsumeExpiry(&timers[2]));
    puts("TMR-09 independent instances PASS");
    puts("TMR-10 delayed update PASS");
}

int main(void) {
    initialization();
    expiration_and_consumption();
    restart_and_stop();
    remaining_and_zero();
    wraparound();
    independent_and_delayed();
    printf("Portable timer suite PASS; context size=%u bytes\n", (unsigned)sizeof(SoftwareTimer));
    return 0;
}
