# Scheduler (C99, instance-based delta list)

Current production ownership: [M6 TrafficController composition](../../docs/m6-architecture.md) uses this library's native instance API. Compatibility-wrapper sections below describe historical milestones; those adapters now live only in `tests/legacy`, outside firmware source roots. The portable library API/examples remain unchanged.

`Inc/reusable_scheduler.h` and `Src/reusable_scheduler.c` form a platform-independent cooperative scheduler. The implementation has no mutable file-scope state, HAL/CMSIS/application includes, logging or allocation. All state belongs to a `Scheduler` object and its caller-owned task array. See [M2 verification](../../docs/m2-verification.md) for test/resource evidence; M1's [architecture audit](../../docs/m1-architecture-audit.md) is the historical pre-M2 inventory.

## Ownership and API

A task contains `SchedulerCallback callback` (`void (*)(void *)`), `void *context`, `uint32_t delay, period, deadline, id`, and `uint8_t ready`. A scheduler contains the storage pointer, capacity/count, next ID, volatile tick counter, accounted tick counter, overflow count, copied synchronization interface and dispatch-in-progress flag. Fields are visible for static allocation/diagnostics, but application code must not modify them or sorted task entries.

The caller owns non-overlapping scheduler and task storage for the entire initialized lifetime. Task storage must not be shared between instances or modified during operation. The library never retains a pointer beyond these explicit objects. Callback contexts and synchronization context must remain valid throughout registration and execution, even after a callback deletes its own registration. Task entries move when sorted; do not use a pointer into the movable task array as callback context. NULL callback context is allowed if that callback handles it.

| API | Contract |
|---|---|
| `bool Scheduler_Init(self, storage, capacity, critical)` | Reject NULL self/storage, capacity outside 1..65535 or missing enter/exit hook. Invalid arguments leave memory untouched. Clear all tasks/stats, next ID=1, ticks=0. |
| `uint32_t Scheduler_AddTask(self, callback, context, delay, period)` | Return nonzero instance-local ID, or 0 on NULL callback, unsupported interval or full capacity. Full capacity increments this instance's overflow statistic. Invalid arguments do not increment it. |
| `bool Scheduler_DeleteTask(self, id)` | Delete registered task by ID, preserving successor deadlines. Return false for zero/unknown ID. |
| `void Scheduler_UpdateISR(self)` | Increment the initialized instance's tick counter; sole ISR-safe operation. |
| `SchedulerStatus Scheduler_Dispatch(self)` | Account elapsed ticks and run at most `capacity` callbacks. Return OK, DISPATCH_BUSY for recursive dispatch of this instance, or INVARIANT_ERROR if periodic reservation unexpectedly fails. |
| `uint32_t Scheduler_GetOverflowCount(self)` | Foreground read of full-storage failures under injected critical section; counter wraps modulo 2^32. |

Every operation except Init requires a valid initialized object. Initialize before enabling the tick source. Reinitialization is supported only with dispatch/callbacks/tick execution quiescent; it discards all registrations and invalidates old IDs. Init is not allowed from a callback. Capacity is bounded by 65535, not by a global compile-time task pool. An implementation can use capacity 1, 7, 256, etc. without source changes; allocate enough memory for the actual target.

IDs belong to a particular instance. Both instances can legitimately allocate ID 1. Passing an ID from another instance cannot be distinguished from a local ID with the same value: the caller must track the owner. Live-ID collisions are avoided when allocation wraps from UINT32_MAX to 1. IDs may eventually be reused after wrap, so old deleted IDs must not be treated as permanent handles.

## Tick and delta-list semantics

Tick units are abstract. The STM32 application keeps TIM2 at 10 ms; other applications choose their own fixed tick duration. Delay and period must be 0..INT32_MAX ticks. Period 0 is one-shot. Delay 0 is ready on the first dispatch without an ISR call. Equal release times preserve insertion order (a newly inserted equal-deadline task follows existing ones).

At each foreground accounting point, cumulative relative delays give the nonnegative time until each release. Already-overdue entries have zero deltas and retain their chronological order. Inserting subtracts its delta from the shifted successor; deleting adds the removed delta to the successor. Only the first future entry absorbs any remaining elapsed time. ISR ticks keep accumulating while ready tasks wait, so a ready head cannot freeze later releases.

One-shots are removed before callback execution. Periodic tasks are removed and reserved again with the same ID/context **before** callback execution:

```text
next_delay = period - ((current_tick - old_deadline) % period)
```

This stays on the original release grid, coalesces missed releases, and prevents callback duration from shifting the schedule or stealing the periodic slot. A callback may add/delete registrations (including its own reserved periodic task). A slow callback can become due again during the same dispatch; the per-invocation capacity budget still bounds callback count. This bounds callback count, not callback runtime or interrupt-off latency. No hard real-time execution guarantee is implied.

All elapsed accounting uses unsigned 32-bit subtraction. Ticks may wrap through zero. Both the gap between foreground accounting operations and the age of an overdue task's original release must stay below one full revolution (2^32 ticks); a complete revolution or reset is ambiguous. At 10 ms this is approximately 497 days. Frequent accounting alone cannot rescue a task left overdue for a full revolution. Period/delay limits and bounded context lifetimes still apply. This is not a wall-clock/date scheduler.

## Synchronization and concurrency

`SchedulerCritical` contains `uintptr_t enter(void *context)`, `void exit(void *context, uintptr_t previous)`, and a caller-owned context pointer. The interface is copied into the scheduler. Both functions are required even for explicitly single-threaded hosts (where a documented no-op pair is sufficient).

Supported model: one serialized foreground owner plus one non-nesting tick ISR per instance, on a platform with atomic aligned uint32_t accesses. The ISR is the only writer of `ticks`; foreground samples it while the ISR is excluded. `ticks` is volatile; list state is foreground-only. Hooks must exclude the tick producer and supply appropriate compiler/memory visibility. Volatile alone does not establish portable C threads, multicore atomicity or RTOS synchronization. Foreground APIs are not generally thread-safe. Do not invoke Add/Delete/Dispatch/Init/GetOverflow from an ISR.

The dedicated STM32 adapter (`Core/Src/scheduler_platform.c`) saves PRIMASK, disables interrupts, then restores the saved PRIMASK using CMSIS. It does not unconditionally enable interrupts. Nested calls with an already-masked incoming state preserve masking. Callbacks execute after scheduler protection has been released, in the caller's restored interrupt state; a caller that entered Dispatch with interrupts already masked keeps that state. Do not recursively dispatch the same instance; this returns BUSY. Distinct instances still require the caller's single-foreground discipline.

## Complexity

- `Scheduler_UpdateISR`: strictly O(1), exactly `self->ticks++`; no task traversal, hooks, callbacks, logging or peripheral work. Verified ARM O0 disassembly is 28 bytes, with no helper calls or loop.
- Init/account/delete/list insertion: O(capacity) in foreground, under protection. Normal ID allocation scans O(capacity); collision search at ID wrap can take O(capacity²), bounded by count+1 candidates. This behavior preserves the existing ID policy.
- Dispatch: at most capacity callbacks per call; each can require O(capacity) list work, so scheduler overhead may be O(capacity²), excluding arbitrary user callback time and rare ID allocation inside callbacks. It is incorrect to call the whole scheduler O(1).
- Memory: one fixed context plus `capacity * sizeof(SchedulerTask)` caller storage. No heap allocation.

## Compatibility and error policy

Before M2, `Core/Src/scheduler.c` owned a global delta list, ID/tick/stat variables and called CMSIS/Error_Handler directly. After M2:

```mermaid
flowchart LR
    App[Unchanged main + DHT20 registrations] --> Legacy[Core scheduler.c: SCH API + default instance + callback bridge]
    Legacy --> Generic[Libraries/Scheduler: one delta-list implementation]
    Legacy --> Port[Core scheduler_platform.c: PRIMASK hooks]
    ISR[Unchanged TIM2 callback] --> Legacy
    Other[Other applications: owned instances/storage/contexts] --> Generic
```

The SCH function signatures, ID-zero failure semantics, 10-slot capacity, periodic policy and original void(void) callbacks stay intact. The former exported `sTask` representation/`SCH_tasks_G` array is intentionally removed; no production caller used it. Tests now inspect the default instance's corresponding fields without removing assertions. Clients needing direct storage ownership should use the new generic API, not the legacy adapter's private state.

The legacy adapter owns ten stable callback bridge objects. A type-safe `legacy_invoke(void *)` calls the stored `void(void)` function without a function-pointer cast. A one-shot bridge is released before user code; a periodic bridge lives until deletion. The callable is copied locally before invocation, so deleting itself and reusing its bridge slot cannot alter the currently executing call. Tests exercise these cases and full-slot callbacks. This extra bridge is deliberately outside the portable library and adds RAM overhead during incremental migration.

The generic implementation returns errors and never decides traffic safety. The SCH adapter calls the existing `Error_Handler()` on invariant/reentrant-dispatch failure; main's existing handler selects all-red. Application registration failures remain checked at their original main/DHT20 call sites. No application, GPIO, sensor or display implementation is refactored in M2.

## Standalone example and tests

```sh
gcc -std=c99 -pedantic -Wall -Wextra -Werror -ILibraries/Scheduler/Inc Libraries/Scheduler/examples/standalone.c Libraries/Scheduler/Src/reusable_scheduler.c -o scheduler_example
./scheduler_example
python tests/run_tests.py
# On a compiler installation with ASan/UBSan runtimes:
python tests/run_tests.py --sanitize
```

Use `scheduler_example.exe` on Windows. The example demonstrates two instances, capacities 2/4, periodic/one-shot tasks, context callbacks, independent clocks and deletion. Its no-op hooks are for a single-thread host only. Neither portable executable has STM32, CMSIS, Core or mock-HAL include paths. CubeIDE Debug/Release include only the Scheduler `Src` root, excluding example main. Refresh/clean-build after checkout, and retain custom source/include roots when regenerating CubeMX settings.
