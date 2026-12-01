#include "sw_timer.h"

void SoftwareTimer_Init(SoftwareTimer *self) {
    self->remaining_ms = 0;
    self->sampled_ms = 0;
    self->active = false;
    self->expired = false;
}

void SoftwareTimer_Start(SoftwareTimer *self, uint32_t duration_ms, uint32_t now_ms) {
    self->remaining_ms = duration_ms;
    self->sampled_ms = now_ms;
    self->active = (duration_ms != 0);
    self->expired = (duration_ms == 0);
}

void SoftwareTimer_Stop(SoftwareTimer *self) {
    self->remaining_ms = 0;
    self->active = false;
    self->expired = false;
}

void SoftwareTimer_Update(SoftwareTimer *self, uint32_t now_ms) {
    if (!self->active) return;

    uint32_t elapsed_ms = now_ms - self->sampled_ms;
    self->sampled_ms = now_ms;
    if (elapsed_ms >= self->remaining_ms) {
        self->remaining_ms = 0;
        self->active = false;
        self->expired = true;
    } else {
        self->remaining_ms -= elapsed_ms;
    }
}

uint32_t SoftwareTimer_Remaining(const SoftwareTimer *self) {
    return self->remaining_ms;
}

bool SoftwareTimer_ConsumeExpiry(SoftwareTimer *self) {
    bool expired = self->expired;
    self->expired = false;
    return expired;
}
