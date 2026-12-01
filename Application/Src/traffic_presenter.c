#include "traffic_internal.h"
#include "uart_log.h"
#include <stdio.h>

static int clamp_int(int val, int min_val, int max_val) {
    if (val < min_val) return min_val;
    if (val > max_val) return max_val;
    return val;
}

void tc_present_update_traffic_info(TrafficController *self, uint8_t mode, int time1, int time2) {
    char buffer[24];
    int t1 = clamp_int(time1, 0, 99);
    int t2 = clamp_int(time2, 0, 99);

    if (mode == 1) {
        snprintf(buffer, sizeof(buffer), "AUTO T1:%02d T2:%02d", t1, t2);
    } else if (mode == 2) {
        switch (time1) {
            case 1: snprintf(buffer, sizeof(buffer), "MANUAL: RED-GRN"); break;
            case 2: snprintf(buffer, sizeof(buffer), "MANUAL: RED-AMB"); break;
            case 3: snprintf(buffer, sizeof(buffer), "MANUAL: GRN-RED"); break;
            case 4: snprintf(buffer, sizeof(buffer), "MANUAL: AMB-RED"); break;
            default: snprintf(buffer, sizeof(buffer), "MANUAL: ERR ST"); break;
        }
    } else if (mode == 3) {
        snprintf(buffer, sizeof(buffer), "TUNE RED:    %02d", t1);
    } else if (mode == 4) {
        snprintf(buffer, sizeof(buffer), "TUNE YELLOW: %02d", t1);
    } else if (mode == 5) {
        snprintf(buffer, sizeof(buffer), "TUNE GREEN:  %02d", t1);
    } else if (mode == 6) {
        if (time1 == 0) {
            snprintf(buffer, sizeof(buffer), "NIGHT: BLINK AMB");
        } else {
            snprintf(buffer, sizeof(buffer), "WARN: ALL RED");
        }
    } else {
        snprintf(buffer, sizeof(buffer), "ERR: UNKNOWN MD");
    }

    tc_row(self, 0, buffer);
}

void tc_present_show_tuning_drafts(TrafficController *self, uint8_t active_mode, int r, int a, int g) {
    char row0[24];
    int rr = clamp_int(r, 0, 99);
    int aa = clamp_int(a, 0, 99);
    int gg = clamp_int(g, 0, 99);

    if (active_mode == 3) {
        snprintf(row0, sizeof(row0), ">R%02d< A%02d G%02d", rr, aa, gg);
    } else if (active_mode == 4) {
        snprintf(row0, sizeof(row0), "R%02d >A%02d< G%02d", rr, aa, gg);
    } else if (active_mode == 5) {
        snprintf(row0, sizeof(row0), "R%02d A%02d >G%02d<", rr, aa, gg);
    } else {
        snprintf(row0, sizeof(row0), "ERR: UNKNOWN MD");
    }
    tc_row(self, 0, row0);
}

void tc_present_show_tuning_step_confirmed(TrafficController *self, uint8_t mode, int val) {
    char row0[24];
    int v = clamp_int(val, 0, 99);
    if (mode == 3) {
        snprintf(row0, sizeof(row0), "SET RED:     %02d", v);
    } else if (mode == 4) {
        snprintf(row0, sizeof(row0), "SET YELLOW:  %02d", v);
    } else {
        snprintf(row0, sizeof(row0), "SET GREEN:   %02d", v);
    }
    tc_row(self, 0, row0);
}

void tc_present_show_tuning_error(TrafficController *self, const char *reason, uint8_t remaining_sec) {
    tc_present_show_tuning_recovery(self, reason, remaining_sec, 1);
}

void tc_present_show_tuning_manual(TrafficController *self) {
    self->presenter.manual_notice = 1;
    self->presenter.manual_notice_until = tc_now(self) + 1000U;
    tc_row(self, 1, "EDIT:DRAFTS KEPT");
}

void tc_present_show_tuning_recovery(TrafficController *self, const char *reason, uint8_t remaining_sec, uint8_t can_fix) {
    char row1[24];
    uint8_t sec = (remaining_sec > 99) ? 99 : remaining_sec;
    tc_row(self, 0, (reason != NULL) ? reason : "ERR: INVALID");
    snprintf(row1, sizeof(row1), "%s:%02us B1:EDIT", can_fix ? "FIX" : "REV", (unsigned int)sec);
    tc_row(self, 1, row1);
}

void tc_present_show_tuning_saved(TrafficController *self, uint8_t r, uint8_t g, uint8_t a) {
    char row0[24];
    uint8_t rr = (r > 99) ? 99 : r;
    uint8_t gg = (g > 99) ? 99 : g;
    uint8_t aa = (a > 99) ? 99 : a;
    snprintf(row0, sizeof(row0), "SAVED R%02uG%02uA%02u", (unsigned int)rr, (unsigned int)gg, (unsigned int)aa);
    tc_row(self, 0, row0);
}

void tc_present_update_environment(TrafficController *self) {
    if (self->presenter.manual_notice) {
        if ((int32_t)(tc_now(self) - self->presenter.manual_notice_until) < 0) return;
        self->presenter.manual_notice = 0;
    }
    char row1[24];
    if (!(*DHT20_Latest(&self->sensor)).valid) {
        tc_row(self, 1, "T:--.-C H:--.-%");
        return;
    }

    float temp = (*DHT20_Latest(&self->sensor)).Temperature;
    float hum = (*DHT20_Latest(&self->sensor)).Humidity;
    if (temp < -40.0f) temp = -40.0f;
    if (temp > 99.9f) temp = 99.9f;
    if (hum < 0.0f) hum = 0.0f;
    if (hum > 100.0f) hum = 100.0f;

    int32_t t10 = (int32_t)(temp * 10.0f + ((temp >= 0.0f) ? 0.5f : -0.5f));
    int32_t h10 = (int32_t)(hum * 10.0f + 0.5f);
    if (t10 < -400) t10 = -400;
    if (t10 > 999) t10 = 999;
    if (h10 < 0) h10 = 0;
    if (h10 > 1000) h10 = 1000;

    const char *sign = (t10 < 0) ? "-" : "";
    int32_t abs_t10 = (t10 < 0) ? -t10 : t10;

    snprintf(row1, sizeof(row1), "T:%s%ld.%ld H:%ld.%ld%%",
             sign,
             (long)(abs_t10 / 10), (long)(abs_t10 % 10),
             (long)(h10 / 10), (long)(h10 % 10));
    tc_row(self, 1, row1);
}
