# M4 verification and delivery — 2026-12-01

## Baseline, Git and scope

Actual baseline: **`4a93541f37951ce05d6fea56a636fe8bcf6b44ba`**, the M1–M3 snapshot on `refactor/framework-development` / Draft PR #4. Its tree matches the committed M3 snapshot `1119c13`. The older requirement reference to main at `1119c13` was stale: main now intentionally retains the PR #1 submission after restoration PR #3. M4 was initially implemented on **`refactor/framework-m4`**, created without tracking main, then consolidated into **`refactor/framework-development`** at the user's request. Framework milestones continue on this one branch and Draft PR #4; the additional M4 PR #5 is closed. No main merge, reset, force-push or submission tag is part of M4.

The initial working tree was clean. Before source edits, all M1–M3 tests/examples, Scheduler model test, Button differential test and full ARM build were rerun successfully. Recorded M3 section sizes below were reproduced exactly. Baseline source/ELF/log snapshots remain in ignored `build/m4-baseline/`; no build artifacts belong in the source change. Subsequent commit/PR metadata is reported with delivery; this document records the reproducible baseline and implementation evidence without embedding a self-referential final commit hash.

Scope: portable FSM plus top-level mode coordination only. Auto/Manual phase enums and tuning/Night substate enums remain. M1–M3 libraries/adapters, Button behavior, DHT20, LCD, traffic outputs, pin mapping, MCU clock, 10 ms TIM2 and Scheduler registrations are unchanged. Main only replaces the old direct Auto initialization with one `fsm_global_init()` call in USER CODE. No M5 or M6 implementation is begun.

## Pre-M4 transition ownership audit

`global.c` owned a writable `uint8_t system_mode`; tuning also assigned/incremented it. Global BTN1 processing handled 1→2, 2→3, 6→1, cleared all button events, stopped mode timers and initialized the destination **before** the switch dispatched that destination in the same invocation. Auto→Manual inherited the current Auto phase. Manual→Red started a fresh session from active values.

Tuning separately owned 3→4→5 advancement, 5→6 Night entry, Error Wait retry/rollback to Red and correction back to its original step. These paths returned without running destination update. Step advance called tuning Init without resetting confirmed drafts; Green exit directly initialized Night. Manual Error Wait retry retained drafts. Timeout correction resumed Saved directly, bypassing Edit initialization. Impossible timeout reset drafts from active, then entered Red. A same-mode return to Red or correction to Green was a lifecycle restart despite its numeric mode not changing.

Main initialized Auto directly; global invalid-mode default also initialized Auto but did not clear all stale buttons/timers. Mode-specific state remains in existing modules: Auto phase/countdowns/start timestamp; Manual phase; tuning edit/confirmed drafts/candidate/error/Saved/blink state; Night submode/blink state. LCD desired rows and error/manual notices are owned by the existing display driver. Active R/A/G are shared mutable globals. These are application policy/state, not generic FSM concerns.

## Integration and single source of truth

The generic API and lifecycle/ownership diagrams are documented once in the [FSM README](../Libraries/FSM/README.md).

The application now owns six `static const FSMState` descriptors in one immutable table, one FSM and one small mode-transition context. Red/Amber/Green share callbacks. `FSM_Current` is the authoritative mode; `system_mode` is a read-only macro projection through `fsm_global_mode()`. No mutable integer mirror remains. A negative compilation test confirms independent mode assignment is rejected. This preserves read-source compatibility, not ABI compatibility with external code expecting the old writable symbol.

`fsm_global_transition(destination, reason)` owns normal mode routes. Distinct reasons select:

- ADVANCE from Manual: fresh tuning session, drafts initialized from active exactly once.
- ADVANCE between tuning steps: preserve confirmed drafts, discard unconfirmed edit, initialize selected step once.
- TUNE_EDIT: Error Wait retry to Red preserving drafts, including explicit Red→Red reentry.
- TUNE_ROLLBACK: caller intentionally resets drafts from active, then Red Edit entry, including Red→Red reentry.
- TUNE_CORRECTED: candidate revalidated/committed by unchanged tuning logic, explicit reentry directly into Saved, without an Edit initialization or duplicated Saved/blink timer start.
- REENTER: restart the current tuning step deliberately; retain confirmed drafts, discard live edit.
- Green→Night: stop tuning timers/suppress buttons, initialize Amber ON once; no Night update in the same invocation.

Global routes still explicitly call destination Update once afterward. Tuning routes occur inside the source Update and return; engine transition never dispatches destination Update. Lifecycle callbacks centralize timer/button cleanup and cross-mode initialization. Invalid application requests/lifecycle failures select all-red and use the existing fatal handler.

Unknown/uninitialized top-level descriptors are handled at a quiescent boundary: select all-red, suppress stale inputs, stop mode timers, reconstruct the known Auto FSM and return without update. This **deliberately hardens** the old invalid integer recovery. No unknown descriptor callback is dereferenced. It is not a general claim of arbitrary memory-corruption recovery.

Remaining mutable application globals are active durations and existing private phase/substate/draft/peripheral contexts. The new coordination context stores only reason/previous mode, not a duplicate current mode. A full TrafficController context migration is deferred to M6.

## Files added/modified

Added `Libraries/FSM/Inc/reusable_fsm.h`, `Src/reusable_fsm.c`, `examples/standalone.c`, library README; `tests/test_reusable_fsm.c`, `tests/run_mode_differential.py`; this verification record.

Modified `Core/Src/global.c`, `Core/Inc/global.h` (state descriptors, mode projection, lifecycle/transition API); `Core/Src/fsm_tuning.c`, `Core/Inc/fsm_tuning.h` (remove direct mode writes/Night initialization, expose distinct entry variants); `Core/Src/main.c` (single top-level startup Init); `.cproject` (Debug+Release FSM roots/includes); `tools/build_firmware.py`; `tests/run_tests.py`; `tests/test_system.c` (equivalent fixtures plus lifecycle observers/tests); root README and historical architecture/M3 evidence notes.

The test fixtures replace raw integer mode assignment with an explicit test-only zero-initialized engine lifetime. They preserve the prior draft/session setup and assertions. Test-only function wrappers count timer starts/stops, mode init/update and fresh sessions; they call original production implementations and add no target state or instrumentation.

## Build, compiler and reproduction

```sh
python tests/run_tests.py
python tests/run_mode_differential.py
python tools/build_firmware.py --cc "C:/path/to/bin/arm-none-eabi-gcc.exe"
```

Host: GCC **13.2.0** MinGW-W64 x86_64-ucrt-posix-seh (Strawberry C). Portable FSM unit/example executables use strict **C99, -pedantic -Wall -Wextra -Werror**, default O0, with only the FSM include/source. They compile without Core, HAL/CMSIS, Scheduler, Button or SoftwareTimer. `gcc -MM` reports only the FSM source/header as non-system dependencies. Existing test flags are retained.

ARM baseline and M4 use the identical GCC **9.3.1 20200408**, GNU Tools for STM32 9-2020-q2-update.20201001-1621 from CubeIDE 1.7.0, Cortex-M3/Thumb/soft float, `-std=gnu11 -g3 -O0`, DEBUG/USE_HAL_DRIVER/STM32F103xB, function/data sections, nano/nosys, same linker script/GC/printf-float settings. Only the FSM source/include are added. Baseline **39 units PASS**; M4 **40 units PASS**, ELF/BIN linked. Both produce the same **21 existing unused-parameter warnings in generated syscalls.c**, no changed/new application/library warnings. GUI CubeIDE build/flash was not performed. Debug/Release XML includes/source roots are checked; examples are excluded; generic source is compiled exactly once.

Full runner and ARM logs are local ignored `build/m4-final-tests.txt`, `build/m4-refactor-console.txt`, `build/firmware/build.log`, with baseline artifacts under `build/m4-baseline/`. Optional `--sanitize` covers FSM on supporting toolchains; current host lacks ASan/UBSan runtimes (known M2 limitation), so sanitizer execution is **not claimed**.

## Generic tests and actual results

| Cases | Observed coverage | Result |
|---|---|---|
| FSM-R01..04 | Zero-initialized valid Init; NULL self/initial rejection; entry once; Current during/after Init; null/uninitialized queries | PASS |
| FSM-R05..07 | Active Update only; empty optional callbacks; invalid transition leaves bytes/current/context unchanged | PASS |
| FSM-R08..10 | Exit/assign/entry trace; old Current in exit, new Current in entry; same-state NO_CHANGE with no lifecycle callbacks | PASS |
| FSM-R11..12 | Transition from Update; no automatic destination Update; next explicit Update runs new state | PASS |
| FSM-R13..15 | Entry/exit nested Transition/Reenter rejected; recursive Update and Init during callbacks rejected | PASS |
| FSM-R16..17 | Correct caller context; guards unchanged by rejection and restored after normal callbacks | PASS |
| FSM-R18..19 | 2000 repeated transitions preserve entry/exit counts; initialized Init rejected; explicit Reenter restarts exit/entry | PASS |
| FSM-R20..24 | Independent objects/contexts sharing immutable descriptors; strict standalone C99 build | PASS |
| FSM-R25 | Two-device Idle/Running/Error standalone example, deterministic lifecycle and independent state | PASS |

Additional edge cases: NULL Reenter, uninitialized Update/Transition/Reenter, NULL context with empty state, rejection precedence, unchanged context on attempted reinitialization, no destination-update recursion and explicit lifetime reconstruction with fresh zero-initialized storage. No thread/ISR safety is advertised or tested.

## Application tests and actual results

All existing SCH/TMR/TL/FSM/Button/PER assertions remain and PASS, including 20,000 Scheduler reference operations, 100,000 Button differential samples, Amber jitter/wrap and held-button mode traces. The new suite verifies:

| Transition/requirement | Evidence | Result |
|---|---|---|
| Startup | One Auto Init, zero Auto updates on top-level Init; static main call-site check | PASS (host/source) |
| Auto→Manual | All four phases inherited by retained regression; destination update once in same call; all mode timers/flags cleaned | PASS |
| Manual→Red | Dirty drafts replaced from active; fresh-session count +1, blink starts once, same-call Edit update | PASS |
| Red→Amber→Green | Confirmed drafts retained; live edit discarded; BTN1+BTN4 cannot save; blink starts once; source Update only | PASS |
| Same tuning mode | Explicit Reenter retains drafts/reloads edit, no destination update or fresh session | PASS |
| Error Wait→Red | Retry, including Red→Red, retains drafts; BTN1 beats simultaneous timeout/save; one blink start; EDIT notice owns row | PASS |
| Early invalid Amber rollback | REV/all-red until timeout, active configuration retained, drafts reset from active, Red entry once | PASS |
| Valid correction / Saved | Red and Green corrections from existing tests/trace; candidate revalidation retained; one blink/Saved start, no spurious Edit reset | PASS |
| Impossible rollback | Prior active timing retained and drafts restored; existing tests and differential trace | PASS |
| Saved transitions | Mode advancement and unconfirmed action priorities retained, correction enters Saved directly | PASS |
| Green→Night | Both Edit and Saved origins: Amber ON, one 500 ms start, cleanup, zero same-call Night updates | PASS |
| Night/Warning→Auto | Both submodes: stop Night timer, RED_GREEN/countdowns, one Init and one same-call Update | PASS |
| Repeated modes | 120 transitions match descriptor/numeric projection; no logical double green | PASS |
| Stale events / configuration / LCD | Original held-input traces plus lifecycle/recovery row assertions and trace comparison | PASS |
| Invalid state/request | Unknown descriptor resets safely without invoking unknown callbacks; invalid destination invokes all-red/fatal policy without state change | PASS (host fault injection) |
| Read-only projection | A probe attempting `system_mode = 2` fails compilation specifically as non-lvalue | PASS (expected failure) |

**M3/M4 observable differential:** `tests/run_mode_differential.py` reconstructs the committed M3 source via read-only `git archive` at `4a93541...` into ignored build storage. It compiles the baseline/current production modules against identical mocks and runs scripted correction/rollback/retry/Night paths plus 6000 deterministic mixed event/time steps. All **6259 snapshots match exactly**, including mode, both road codes, active R/G/A, drafts/edit, tuning/Night states, pending candidates, timer remaining/sample/active/expiry fields, button events/block/hold counters and LCD desired rows. Normalized trace SHA256: `1b7cae6b0d856721d2f8cd72a6b8ff59fa84f28822a79be027f452dca283a22d`.

This is finite deterministic coverage, not formal equivalence for all traces. UART timing/payload, electrical GPIO skew, real I2C latency and hardware behavior are not established by these mocks. The deliberate invalid-mode hardening and the new explicit Reenter API are tested separately; they are outside the valid M3 trace comparison. Reconstructing the oracle requires the baseline Git object (a shallow export lacking it cannot run that comparison).

## Target resources and descriptor placement

Measured from target ELF `size -A`, `nm -S` and an ignored Cortex-M3 sizeof probe; host pointer sizes are not used for target overhead.

| Object | ARM bytes / placement | Host x86-64 diagnostic |
|---|---|---:|
| `FSM` | 12 | 24 |
| `FSMState` | 12 | 24 |
| App `mode_fsm` | 12 B, BSS | Not target estimate |
| App `mode_context` | 2 B, BSS | Not target estimate |
| Six `mode_states` descriptors | 72 B, `.rodata` / Flash | Not target estimate |

Symbols: `mode_fsm` 0x0c bytes at SRAM address `0x20000324`; `mode_context` 0x02 bytes at `0x20000330`; `mode_states` 0x48 bytes, read-only symbol at Flash address `0x0800adcc`. There is no writable `system_mode` symbol. The actual application uses one FSM plus reason/previous-mode coordination (14 B named mutable storage); descriptor pointers account for 72 B immutable storage. Section alignment and removal of the old integer variable yield the measured SRAM delta below, not merely the sum of host struct sizes. No peak runtime stack/heap measurement was taken.

| Metric, bytes | Verified M3 | M4 | Delta |
|---|---:|---:|---:|
| GNU text | 44108 | 45596 | +1488 |
| GNU data | 612 | 612 | 0 |
| GNU bss | 2548 | 2564 | +16 |
| Flash estimate, text+data | 44720 | 46208 | +1488 |
| GNU data+bss aggregate | 3160 | 3176 | +16 |
| Actual `.text` | 41172 | 42588 | +1416 |
| Actual `.rodata` | 2668 | 2740 | +72 |
| Actual `.data` in SRAM | 604 | 604 | 0 |
| Actual `.bss` | 1012 | 1028 | +16 |
| `._user_heap_stack` | 1536 | 1536 | 0 |
| Allocated SRAM section sum | 3152 | 3168 | +16 |

The increase buys guarded lifecycle dispatch, centralized mode mapping/policy and immutable function-pointer descriptors. Compiler settings are identical; no guard was removed to reduce size. GNU aggregate data includes 8 B Flash init/fini arrays; aggregate bss includes the heap/stack reservation. Flash estimates sum section sizes, excluding alignment gaps. Configured heap/stack reservation and all M1–M3 storage are unchanged; these are allocated sections, not peak runtime usage.

## Confirmed limits, defects and next milestone

No confirmed valid-path regression remains in executed coverage. Known invalid-mode stale-event/timer cleanup was hardened intentionally. The former writable mode interface is intentionally restricted to a read-only projection; external consumers that assigned or linked the old variable must migrate through the mode transition API and rebuild.

Generic Init requires zero-initialized storage; repeated Init is rejected rather than serving as reset. Callback/context lifetime, descriptor validity and normal callback return are caller contracts. Actions return void, so generic entry/exit failure rollback is not provided. Foreground serialization only; callbacks can explicitly perform sequential transitions and consume arbitrary time. Application reason variants expect the tuning handler to prepare drafts/candidates before requesting lifecycle changes. Remaining static application phase/draft/peripheral state is deferred to M6, not fully instance-isolated by M4.

Physical verification remains **pending**: no board flash, startup/output waveform, measured tick/phase/hold timing, UART/I2C fault timing or physical mode/recovery demo. Mock/source/build results must not be relabeled hardware passes or hard real-time guarantees. M4 software evidence is ready to support **M5 — Reusable Device Libraries**, while hardware checks, field measurements and independent review remain open.
