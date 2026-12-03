#include "reusable_button.h"
#include <stddef.h>

bool Button_Init(Button *self, const ButtonConfig *config) {
    if (!self || !config || !config->input.read || !config->debounce_samples ||
        (config->repeat_enabled && (!config->hold_samples || !config->repeat_samples))) return false;
    ButtonConfig copy = *config;
    *self = (Button){0};
    self->config = copy;
    self->raw_level = copy.active_low;
    self->stable_samples = copy.debounce_samples;
    return true;
}

void Button_Update(Button *self) {
    self->raw_level = self->config.input.read(self->config.input.context);
    bool pressed = self->config.active_low ? !self->raw_level : self->raw_level;
    if (pressed != self->candidate_pressed) {
        self->candidate_pressed = pressed;
        self->stable_samples = 1;
    } else if (self->stable_samples < self->config.debounce_samples) {
        self->stable_samples++;
    }
    if (self->stable_samples < self->config.debounce_samples) return;
    if (self->blocked) {
        self->pressed = pressed;
        if (!pressed) self->blocked = false;
        return;
    }
    if (self->pressed != pressed) {
        self->pressed = pressed;
        self->held_samples = 0;
        self->hold_generated = false;
        if (pressed) self->events |= BUTTON_EVENT_PRESS;
        else {
            self->events &= (uint8_t)~(BUTTON_EVENT_HOLD | BUTTON_EVENT_REPEAT);
            self->events |= BUTTON_EVENT_RELEASE;
        }
        return;
    }
    if (!pressed || !self->config.hold_samples ||
        (self->hold_generated && !self->config.repeat_enabled)) return;
    uint32_t threshold = self->hold_generated ? self->config.repeat_samples : self->config.hold_samples;
    if (self->held_samples < threshold) self->held_samples++;
    if (self->held_samples == threshold) {
        self->events |= self->hold_generated ? BUTTON_EVENT_REPEAT : BUTTON_EVENT_HOLD;
        self->hold_generated = true;
        self->held_samples = 0;
    }
}

bool Button_IsPressed(const Button *self) { return self->pressed; }
uint8_t Button_ConsumeEvent(Button *self, uint8_t mask) {
    uint8_t events = self->events & mask;
    self->events &= (uint8_t)~events;
    return events;
}
void Button_ClearEvents(Button *self) { self->events = 0; }
void Button_BlockUntilRelease(Button *self) {
    Button_ClearEvents(self);
    self->held_samples = 0;
    self->hold_generated = false;
    self->blocked = true;
}
