# FSM — reusable C99 state lifecycle engine

Current production ownership: [M6 TrafficController composition](../../docs/m6-architecture.md) uses this library's native instance API. Compatibility-wrapper sections below describe historical milestones; those adapters now live only in `tests/legacy`, outside firmware source roots. The portable library API/examples remain unchanged.

`Inc/reusable_fsm.h` and `Src/reusable_fsm.c` implement the State Pattern in C: each immutable `FSMState` supplies optional enter/update/exit function pointers; a caller-owned `FSM` holds the current descriptor and application context. There is no HAL/CMSIS, Timer, Scheduler, Button, mode number, dynamic allocation, mutable library global, event queue or hierarchical/asynchronous state machinery.

## Ownership and initialization contract

```c
struct FSMState { FSMAction enter, update, exit; };
struct FSM {
    const FSMState *current;
    void *context;
    bool updating, transitioning;
};
/* FSMAction: void action(FSM *self, void *context) */
FSM machine = FSM_INITIALIZER; /* Required zeroed storage before first Init. */
```

Caller-owned storage must survive every operation. Descriptors and the application context must outlive the FSM callbacks that use them. Descriptors can be shared between independent instances and should be `static const` when appropriate. NULL context is allowed if callbacks handle it. Fields are exposed for allocation/diagnostics, private by convention; do not edit/copy a live instance or mutate descriptors during callbacks. The engine does not own/free any context.

`FSM_Init` requires zero-initialized storage. A valid Init sets current/context and invokes initial entry once; it never updates the initial state. NULL self/initial is rejected without mutation. The initial descriptor is current during entry. Calling Init on an initialized object returns ALREADY_INITIALIZED, without exit/entry/reset; during a callback it returns BUSY. To restart the active lifecycle use Reenter. Ending an object's lifetime and constructing another zero-initialized object is the caller's responsibility; no shutdown/destructor or automatic exit at C scope end is provided. This avoids an unsafe attempt to inspect uninitialized C storage or silently reset a running instance.

## Public API and statuses

| API | Semantics |
|---|---|
| `FSM_Init(self, initial, context)` | Initialize once, initial enter exactly once; see zero-initialization requirement above. |
| `FSM_Current(const self)` | Current descriptor, or NULL for NULL/uninitialized self. Readable during callbacks. |
| `FSM_Update(self)` | Invoke only the active state's optional update once; reject recursive updates and updates during entry/exit. |
| `FSM_Transition(self, destination)` | Validate, old exit, assign destination, destination entry. Same pointer returns NO_CHANGE without callbacks. |
| `FSM_Reenter(self)` | Explicit old exit + entry of the same current descriptor; no update. Required when a same-mode lifecycle restart is intended. |

Statuses: OK, NO_CHANGE, INVALID_ARGUMENT, NOT_INITIALIZED, BUSY, ALREADY_INITIALIZED. NULL self/destination validation precedes lifecycle checks. A non-NULL descriptor must point to valid storage: the engine cannot validate arbitrary dangling/corrupt pointers or callback code. Empty descriptors (all callbacks NULL) are valid states. A failed validation/guard check leaves state and context unchanged.

All lifecycle actions return void; hardware/action failures and rollback policy are application responsibilities. Callbacks must return normally (non-local jumps, corrupted guards and invalid pointers are outside the contract). An accepted synchronous transition has no automatic rollback if an application action fails.

## Ordering, visibility and re-entry restrictions

Transition performs:

1. Validate self/destination and guard state.
2. Set transition guard; run old exit while old state is still current.
3. Assign destination; run new entry while destination is current.
4. Clear transition guard and return.

A transition or explicit Reenter from an active update is supported. A transition/Reenter from entry or exit returns BUSY, including attempts back to the same state. Recursive Update is BUSY; Init during lifecycle/update is BUSY. Guards are per instance and are restored after normal return or rejected calls. Only serialized foreground use is supported; there are no locks or ISR/thread/multicore guarantees.

**Transition never invokes the destination update.** The original update callback can continue after requesting a transition, so it must return explicitly when appropriate. No transition chain is scheduled or followed by the engine. User callbacks can explicitly make sequential transitions, so the engine does not bound arbitrary application work. Each engine method has constant bookkeeping and invokes at most one update or one exit/entry pair, excluding arbitrary callback execution time. There is no hard real-time guarantee.

```mermaid
sequenceDiagram
    participant Caller
    participant FSM
    participant Old
    participant New
    Caller->>FSM: Transition(destination)
    FSM->>Old: exit(self, context)
    Note over FSM,Old: Current == Old; nested lifecycle/Update rejected
    FSM->>FSM: current = destination
    FSM->>New: enter(self, context)
    Note over FSM,New: Current == New; nested lifecycle/Update rejected
    FSM-->>Caller: OK
    Note over Caller,New: No destination Update unless caller explicitly invokes it
```

## State Pattern structure and dependency boundary

```mermaid
classDiagram
    class FSM {
        const FSMState* current
        void* context
        bool updating
        bool transitioning
        Init()
        Update()
        Transition()
        Reenter()
        Current()
    }
    class FSMState {
        enter(self, context)
        update(self, context)
        exit(self, context)
    }
    class ApplicationContext
    FSM --> FSMState : immutable descriptor
    FSM --> ApplicationContext : borrowed context
    class ModeController {
        six immutable mode descriptors
        ModeChange reason
        previous mode
        transition policy
    }
    ModeController --> FSM : owns one instance
```

The generic engine knows no traffic-controller services. The application owns numeric mapping, legal mode routes, timers, button suppression, safety response and per-mode actions. Existing enum-based Auto/Manual phases and tuning/Night substates remain unchanged. M1–M3 are composed by the application, not dependencies of this library.

## Traffic-controller integration

`Core/Src/global.c` owns one FSM and six immutable descriptors (Auto, Manual, Red, Amber, Green, Night). The three tuning descriptors share callbacks. `FSM_Current` is authoritative. `system_mode` is now a **read-only source-level projection macro** invoking `fsm_global_mode()`; there is no mutable numeric mirror or exported writable mode symbol. Old source readers still compile; old direct assignments and binary references to the former variable do not. Tests replace integer writes with explicit test-only engine fixtures.

`fsm_global_init()` is called exactly once in main, replacing its old direct Auto init. It enters Auto once before scheduling. `fsm_global_transition(destination, reason)` centralizes mode changes and validates the six-mode sequence/reason shape; invalid requests or unexpected lifecycle failures select all-red through the traffic driver and invoke the existing fatal handler. Entry variants consume already-prepared tuning data; this is an internal application coordination API, not a remote command interface.

| Application path | Entry reason and behavior | Destination update this invocation? |
|---|---|---|
| Startup -> Auto | STARTUP: Auto RED_GREEN, one init | No |
| Auto -> Manual | ADVANCE: suppress buttons/stop mode timers, inherit Auto phase | Yes, explicit dispatch in global controller |
| Manual -> Red | ADVANCE from Manual: fresh drafts from active, Red entry/blink once | Yes |
| Red -> Amber -> Green | ADVANCE from tuning: retain confirmed drafts, discard live edit, step entry once | No |
| Error Wait -> Red | TUNE_EDIT: retain drafts, enter Edit, show manual notice; Reenter if already Red | No |
| Error Wait rollback -> Red | TUNE_ROLLBACK: caller restores drafts from active, enter Edit; Reenter if already Red | No |
| Error Wait correction -> same step | TUNE_CORRECTED: caller validates/commits candidate; explicit Reenter resumes Saved directly, not Edit | No |
| Same tuning step restart | REENTER: preserve drafts, discard live edit, restart Edit/blink once | No |
| Green -> Night | ADVANCE: clean tuning timers/buttons; Amber ON and 500 ms timer | No |
| Night/Warning -> Auto | ADVANCE: stop mode timers/suppress buttons; restart RED_GREEN | Yes |
| Unknown top-level descriptor | Quiescent recovery: all-red, clear stale events/timers, rebuild known Auto state without dereferencing unknown descriptor | No |

The last row explicitly hardens M3's invalid integer recovery, which restarted Auto without clearing all stale state. It does not claim to repair arbitrary memory corruption. Known valid transitions match baseline deterministic traces. Generic guards reject illegal entry/exit nesting; the controller adds safe application error handling. Direct cross-mode writes and tuning-owned Night initialization are removed. Tuning helpers remain enum-based and contain editing/validation policy; their entry functions are selected by the mode controller.

The global controller deliberately transitions before calling FSM_Update for routes it owns. Tuning transitions occur inside the source update and return, so no destination update follows automatically. This preserves M3's different same-invocation behaviors without weakening generic lifecycle semantics. Timer-start and update counters in tests verify no duplicate entry initialization. Confirmed drafts reset only for the fresh Manual session (or intentional rollback to active), not for step advance/retry/re-entry.

## Standalone use

```sh
gcc -std=c99 -pedantic -Wall -Wextra -Werror -ILibraries/FSM/Inc Libraries/FSM/examples/standalone.c Libraries/FSM/Src/reusable_fsm.c -o fsm_example
./fsm_example
python tests/run_tests.py
python tests/run_mode_differential.py
```

On Windows use `fsm_example.exe`. The example uses Idle/Running/Error descriptors shared by two devices with independent caller contexts and checks that a transition does not run the new update automatically. It needs only FSM headers/source. Optional `--sanitize` in the full runner also covers FSM tests on toolchains with ASan/UBSan runtimes; those runtimes are unavailable in the verified current MinGW installation.

On the measured Cortex-M3 ABI, FSM=12 B and FSMState=12 B. The app owns a 12 B FSM and 2 B mode-coordination context in BSS plus six descriptors=72 B in read-only Flash. Host x86-64 sizes are 24/24 B and are not used for target estimates. Exact linked resource comparison, test traceability and limitations are in [M4 verification](../../docs/m4-verification.md). Remaining mutable durations, drafts, phase/substate variables and peripheral singletons are deferred to later explicitly scoped work; no full M6 controller-context migration is attempted here.
