# SoftwareTimer (C99)

Current production ownership: [M6 TrafficController composition](../../docs/m6-architecture.md) uses this library's native instance API. Compatibility-wrapper sections below describe historical milestones; those adapters now live only in `tests/legacy`, outside firmware source roots. The portable library API/examples remain unchanged.

An instance-based one-shot software timer with an explicit `SoftwareTimer *self` parameter. This is composition in C: state belongs to each object; functions operate on that object. No C++, inheritance, virtual methods, heap, hardware clock, HAL, CMSIS or mutable library globals are involved.

## Files and integration

- `Inc/sw_timer.h`: context and public API; only standard `<stdint.h>` and `<stdbool.h>` dependencies.
- `Src/sw_timer.c`: the single timer implementation.
- `examples/standalone.c`: executable example with injected timestamps.

Copy this directory to another C99 project, add `Inc` to its include path, and compile `Src/sw_timer.c`. Do not compile the example's `main()` into an application that already has one.

```sh
gcc -std=c99 -pedantic -Wall -Wextra -Werror -ILibraries/SoftwareTimer/Inc Libraries/SoftwareTimer/examples/standalone.c Libraries/SoftwareTimer/Src/sw_timer.c -o timer_example
./timer_example
```

On Windows, run `timer_example.exe`. `python tests/run_tests.py` also builds and executes this example with no STM32 or mock-HAL include paths.

## Ownership and context

```c
typedef struct {
    uint32_t remaining_ms;
    uint32_t sampled_ms;
    bool active;
    bool expired;
} SoftwareTimer;
```

The caller supplies storage: a static object, a member of an application context, an array, or a local whose lifetime covers all operations. The library never allocates memory, keeps a pointer after a call, or maintains an instance registry. Each object measures 12 bytes with the verified host/ARM compilers, including alignment padding; size is ABI-dependent. Application storage is five contexts (60 bytes), the same as before M1.

Fields are exposed to allow static allocation but are private by convention. Use the API to change them. Every `self` must point to valid storage; initialize it before other operations. NULL and dangling pointers violate the contract. Operations on separate instances share no state. Serialize calls on the same instance yourself; the library adds no locks, volatile qualification or interrupt masking. The current adapter is used only in the cooperative main context.

## API and semantics

| Function | Behavior |
|---|---|
| `SoftwareTimer_Init(self)` | Stopped, remaining=0, sampled=0, no expiry. Reinitialization cancels any previous run/event. |
| `SoftwareTimer_Start(self, duration_ms, now_ms)` | Replace any run or pending expiry; use `now_ms` as this object's time origin. Positive duration starts running. |
| `SoftwareTimer_Stop(self)` | Cancel the run and pending expiry, set remaining=0. Safe repeatedly after initialization. |
| `SoftwareTimer_Update(self, now_ms)` | Subtract unsigned elapsed time since start/last active update. Saturate at zero and latch one expiry. Inactive objects are unchanged. |
| `SoftwareTimer_Remaining(const self)` | Read-only snapshot from the latest start/update, zero when stopped/expired. Does not advance time. |
| `SoftwareTimer_ConsumeExpiry(self)` | Return true once for a pending expiry and clear it; otherwise false. Does not advance time. |

**Zero duration:** Start latches expiry immediately and leaves the timer inactive. Consumption returns true once even without Update. Stop, Init or a later Start discards that pending event. There is no automatic restart; a blinking application explicitly consumes and starts again. No callbacks execute in the library. All operations are O(1) per instance.

## Timestamp injection and limits

Use a monotonic millisecond counter supplied by the caller. Start and active Updates for an instance must use the same clock, in chronological order. Sampling the clock, sleeping and deciding when to update are platform/application responsibilities. Queries do not poll a clock. A timer started between application polls receives its full interval starting at Start, preserving the stable controller's behavior.

Supported duration is **0..UINT32_MAX ms**; positive durations range from 1 ms to 4,294,967,295 ms (about 49.71 days). Elapsed arithmetic is `uint32_t elapsed = now_ms - sampled_ms`, so crossing zero works. Every gap from Start/last active Update to the next active Update must be **strictly less than 2^32 ms**. A whole clock revolution, a clock reset, backward time or mixing clock sources cannot be detected from a 32-bit timestamp and is unsupported. A half-range deadline restriction is unnecessary because this implementation subtracts elapsed durations rather than ordering absolute deadlines.

A delayed update expires once if the elapsed time covers the remaining interval. The event stays latched through further updates until consumed/cancelled. Resolution/accuracy depend on the injected clock and polling latency; this component does not guarantee physical minimum intervals or hard real-time execution.

## Minimal usage

```c
#include "sw_timer.h"

SoftwareTimer timer; /* Or an application-context member. */
SoftwareTimer_Init(&timer);
SoftwareTimer_Start(&timer, 500, 1000); /* Caller supplies current time. */
SoftwareTimer_Update(&timer, 1499);
/* Remaining == 1; ConsumeExpiry == false. */
SoftwareTimer_Update(&timer, 1500);
if (SoftwareTimer_ConsumeExpiry(&timer)) {
    /* Handle expiry once; restart explicitly if needed. */
}
```

The complete standalone example uses two independent instances and exits nonzero if expectations fail. For real repeated work, call Update with your current timestamp on each cooperative iteration before querying/consuming.

## CO3009 compatibility adapter

`Core/Inc/software_timer.h` retains `timer_init`, `timer_set_ms`, `timer_stop`, `timer_run`, `timer_get_remaining_ms`, `timer_is_expired` and the same five IDs. `Core/Src/software_timer.c` owns five static `SoftwareTimer` objects **outside the reusable library**. It validates IDs and delegates every operation. Only this adapter calls `HAL_GetTick()`: once per Start and once for a whole `timer_run()` poll. Invalid IDs are ignored by mutations and return zero for queries, as before.

No FSM has been migrated to direct instance calls. Existing intervals, polling, event consumption, mode transitions and hardware mapping are unchanged. The old timer algorithm was removed rather than retained alongside the new implementation. Future applications can use the library without this adapter, its IDs, or its STM32 dependencies.
