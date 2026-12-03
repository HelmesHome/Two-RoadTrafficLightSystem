#include "reusable_fsm.h"
#include <stddef.h>

FSMStatus FSM_Init(FSM *self, const FSMState *initial, void *context) {
    if (!self || !initial) return FSM_INVALID_ARGUMENT;
    if (self->updating || self->transitioning) return FSM_BUSY;
    if (self->current) return FSM_ALREADY_INITIALIZED;
    self->context = context;
    self->current = initial;
    self->transitioning = true;
    if (initial->enter) initial->enter(self, context);
    self->transitioning = false;
    return FSM_OK;
}

FSMStatus FSM_Update(FSM *self) {
    if (!self) return FSM_INVALID_ARGUMENT;
    if (self->updating || self->transitioning) return FSM_BUSY;
    if (!self->current) return FSM_NOT_INITIALIZED;
    self->updating = true;
    if (self->current->update) self->current->update(self, self->context);
    self->updating = false;
    return FSM_OK;
}

static FSMStatus change_state(FSM *self, const FSMState *destination) {
    self->transitioning = true;
    if (self->current->exit) self->current->exit(self, self->context);
    self->current = destination;
    if (destination->enter) destination->enter(self, self->context);
    self->transitioning = false;
    return FSM_OK;
}

FSMStatus FSM_Transition(FSM *self, const FSMState *destination) {
    if (!self || !destination) return FSM_INVALID_ARGUMENT;
    if (self->transitioning) return FSM_BUSY;
    if (!self->current) return FSM_NOT_INITIALIZED;
    if (self->current == destination) return FSM_NO_CHANGE;
    return change_state(self, destination);
}

FSMStatus FSM_Reenter(FSM *self) {
    if (!self) return FSM_INVALID_ARGUMENT;
    if (self->transitioning) return FSM_BUSY;
    if (!self->current) return FSM_NOT_INITIALIZED;
    return change_state(self, self->current);
}

const FSMState *FSM_Current(const FSM *self) { return self ? self->current : NULL; }
