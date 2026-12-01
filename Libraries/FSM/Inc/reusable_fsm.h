#ifndef REUSABLE_FSM_H
#define REUSABLE_FSM_H
#include <stdbool.h>
typedef struct FSM FSM;
typedef struct FSMState FSMState;
typedef void (*FSMAction)(FSM *self, void *context);
struct FSMState { FSMAction enter, update, exit; };
struct FSM {
    const FSMState *current;
    void *context;
    bool updating, transitioning;
};
#define FSM_INITIALIZER {0}
typedef enum {
    FSM_OK = 0, FSM_NO_CHANGE, FSM_INVALID_ARGUMENT, FSM_NOT_INITIALIZED,
    FSM_BUSY, FSM_ALREADY_INITIALIZED
} FSMStatus;
/* Caller zero-initializes self with FSM_INITIALIZER before first Init.
 * NULL self/initial rejected unchanged. NULL context and action callbacks allowed.
 * Initial enter runs once, current already points at initial. Repeated Init is
 * rejected (BUSY during callbacks, otherwise ALREADY_INITIALIZED); no implicit
 * exit/reset. To restart the current state's lifecycle use explicit Reenter.
 */
FSMStatus FSM_Init(FSM *self, const FSMState *initial, void *context);
FSMStatus FSM_Update(FSM *self);
/* Exit sees old Current; entry sees destination. Same state => NO_CHANGE,
 * no callbacks. Allowed from update; nested entry/exit transitions rejected.
 * Transition never executes destination Update or queues another transition.
 */
FSMStatus FSM_Transition(FSM *self, const FSMState *destination);
/* Explicit same-state exit+enter, including from update; same guards as above. */
FSMStatus FSM_Reenter(FSM *self);
/* NULL self or uninitialized instance returns NULL; safe during callbacks. */
const FSMState *FSM_Current(const FSM *self);
/* Serialized foreground only. No allocation, global state, locks or ISR safety.
 * Descriptors/context must outlive all callbacks/registrations that use them.
 * Descriptors are immutable; any non-NULL pointer must designate valid storage.
 * Arbitrary dangling pointers cannot be validated. Callback failures/rollback
 * and transition policy belong to caller; callbacks return void.
 */
#endif
