# M3 verification and delivery — 2026-12-01

## Baseline and revision

Branch: `refactor/reusable-embedded-framework`. Baseline/HEAD: **`514da3cc39b34a40c1e6ca15631bde08cafa6cfb`**, committed reusable Scheduler M2. Initial working tree was clean. Before M3 edits, all existing host tests plus Timer/Scheduler examples and the full ARM firmware were rerun: PASS. Measured M2 section sizes exactly match the supplied baseline table below. Baseline ELF/log are retained locally under ignored `build/m3-baseline/`.

M3 is delivered as **uncommitted working-tree changes**; no new final commit hash exists and HEAD remains the baseline hash. No commit, push, merge or final submission tag was created. Neither main nor unrelated implementation files were changed.

Canonical API/ownership/algorithm/state-machine documentation is the [Button README](../Libraries/Button/README.md). This record contains baseline audit, actual evidence and resource comparison without duplicating that API guide.

## Baseline behavior audit and preservation

The old module had **eight mutable global arrays**: debounced `buttonBuffer`, three raw sample-history arrays, block flags, press flags, shared hold/repeat flags and uint16 hold counters. Four fixed active-low inputs were read through a pin-index switch. GPIO initialization already used pull-ups at PA8/PA9/PC7/PB6; `main.app_task_10ms` read all inputs before global/FSM event processing.

- Init seeded raw history and debounced state released, with no GPIO read and no startup block. Initially held input generated PRESS after three matching pressed samples.
- Three equal consecutive raw samples qualified as stable. Transient bounce paused state/hold processing; it did not reset the existing hold counter.
- A stable transition to pressed latched one press and zeroed its hold counter. Repeated stable pressed samples incremented while counter <100, then emitted hold and set counter to 50. Consequently the actual initial hold was on the **101st eligible stable held poll after PRESS**, and repeats occurred every **51 eligible polls**, not exactly the nominal 100/50.
- Stable release reset hold progression and cancelled the pending shared hold flag, but did not discard a pending press flag. Events coalesced as latches.
- `button_clear_all` cleared events, reset hold counters and blocked each input until stable release. Raw history/debounce continued while blocked. An already-stable released input could unblock on the next poll; a held one stayed blocked without actions.
- Multiple inputs had independent processing. Priorities were decided by existing FSMs: BTN1 over save, inc+dec cancel, Manual phase and Night toggle single-press only. Error Wait drained irrelevant events and BTN1 returned to Red preserving drafts. Mode transitions invoked block-until-release.
- Delayed app execution stretched polling/debounce/hold durations; no HAL timestamp was used for button processing. M3 preserves this policy, rather than claiming exact physical millisecond delays.

The new adapter supplies configuration debounce=3 / hold=101 / repeat=51, active-low and repeat enabled. Its legacy hold query consumes generic HOLD and REPEAT **together**, preserving the old single latch. The generic library owns all processing. A frozen pre-M3 algorithm exists only in a differential test oracle; no duplicate production algorithm remains.

## Delivered files and dependency changes

Added portable code:

- `Libraries/DigitalInput/Inc/digital_input.h`: raw boolean callback/context interface, no read-failure channel.
- `Libraries/Button/Inc/reusable_button.h`, `Src/reusable_button.c`: instance state/config and validated Init, Update, IsPressed, ConsumeEvent, ClearEvents, BlockUntilRelease.
- `Libraries/Button/examples/standalone.c`, `examples/scheduler_poll.c`, library README: direct reuse and optional single-task M2 integration.

Added platform/test code:

- `Core/Inc/digital_input_stm32.h`, `Core/Src/digital_input_stm32.c`: caller-owned GPIO context and HAL read adapter.
- `tests/test_reusable_button.c`, `tests/test_button_adapter.c`: public API tests and 100,000-sample differential trace against the stable baseline.
- This verification record.

Modified `Core/Src/button.c` into a four-instance compatibility adapter; `Core/Inc/button.h` retains all original function signatures and now includes only standard integer types. `.cproject`, host runner and independent ARM script include the new headers/source exactly once. `tests/test_system.c` retains original assertions, adapts four press-flag injection locations to equivalent generic PRESS bits, and adds mock electrical traces through the actual adapter and unchanged FSMs. Root README links M3 documentation.

M1 SoftwareTimer, M2 Scheduler and their existing adapters/bridges are unchanged. No Scheduler redesign, FSM migration, event bus, GPIO output abstraction, RTOS, C++ or heap use is introduced. No `.ioc`, main task registration/polling cadence, GPIO pull-up, board pin, generated HAL/CMSIS, or other peripheral implementation was changed. Only one existing app task polls four objects. A future FSM engine remains outside M3.

## Executed verification

```sh
python tests/run_tests.py
python tools/build_firmware.py --cc "C:/path/to/bin/arm-none-eabi-gcc.exe"
```

Host GCC **13.2.0**, MinGW-W64 x86_64-ucrt-posix-seh from Strawberry C. New portable executables use C99, `-pedantic -Wall -Wextra -Werror`, default O0; the original system test flags remain unchanged. Generic Button tests and direct example compile with only Button/DigitalInput include paths, no STM32, CMSIS, Core, mock-HAL, Timer or Scheduler. The separate integration example also links M2 Scheduler; the Button library itself does not depend on it.

Baseline ARM: **37 translation units PASS**. M3 ARM: **39 translation units PASS**, ELF/BIN linked. Compiler and optimization are identical to M2: GNU Tools for STM32 9-2020-q2-update.20201001-1621, **GCC 9.3.1 20200408**, Cortex-M3/Thumb/soft float, `-std=gnu11 -g3 -O0`, DEBUG/USE_HAL_DRIVER/STM32F103xB, function/data sections, nano/nosys, existing linker script, section GC and float-printf setting. Only Button source, STM32 input adapter and required include directories are added. Both builds report **21 existing unused-parameter warnings in generated syscalls.c**; no new application/library warnings. No GUI CubeIDE build/flash was performed. Debug and Release source/include entries are XML-checked by the runner, with examples excluded from managed source roots.

All M1 timer tests/examples, M2 Scheduler tests/examples, 20,000-operation Scheduler oracle test, original SCH/TL/FSM/PER regression and Amber jitter/wrap checks still PASS. M3 adds the following:

| Case | Verification | Result |
|---|---|---|
| BTN-R01 | Valid config; Init reads no GPIO, creates released/no-event state | PASS |
| BTN-R02 | NULL self/config/read, zero debounce, invalid hold/repeat combination; failed Init preserves bytes | PASS |
| BTN-R03 | Repeated released samples create no actions | PASS |
| BTN-R04 | Initially held input requires full debounce before PRESS | PASS |
| BTN-R05 | Active-low normalization | PASS |
| BTN-R06 | Active-high normalization | PASS |
| BTN-R07 | Stable press latches once | PASS |
| BTN-R08 | Alternating bounce produces no false press | PASS |
| BTN-R09 | Stable release latches RELEASE | PASS |
| BTN-R10 | Release bounce cannot create a fresh press | PASS |
| BTN-R11 | Sample counts 1..7 and UINT16_MAX | PASS |
| BTN-R12 | Unchanged pressed/released samples do not duplicate press/release | PASS |
| BTN-R13 | HOLD at configured eligible poll; legacy exact 101 boundary | PASS |
| BTN-R14 | REPEAT at configured interval; legacy exact 51 boundary | PASS |
| BTN-R15 | Repeat disabled: one HOLD only; hold=0 disables both | PASS |
| BTN-R16 | Release cancels hold/repeat and stops generation | PASS |
| BTN-R17 | A delayed invocation counts once; no catch-up behavior | PASS |
| BTN-R18 | No timestamp policy is used anywhere in Button/adapter | N/A; no timestamp wrap arithmetic |
| BTN-R19 | Selective destructive event query returns each pending bit once | PASS |
| BTN-R20 | ClearEvents preserves debounced state and hold progression | PASS |
| BTN-R21 | Held blocked button suppresses all events | PASS |
| BTN-R22 | Bounce during blocked release does not unblock early | PASS |
| BTN-R23 | Stable release then repress yields a fresh press | PASS |
| BTN-R24 | Repeated pending bits coalesce; release cancels HOLD/REPEAT but retains PRESS | PASS |
| BTN-R25 | Independent active-low/high contexts | PASS |
| BTN-R26 | Different per-instance debounce counts | PASS |
| BTN-R27 | Different per-instance hold/repeat counts | PASS |
| BTN-R28 | Shared read function with distinct input contexts | PASS |
| BTN-R29 | Blocking first instance leaves second's events intact | PASS |
| BTN-R30 | Strict C99 test/direct demo compile without HAL/CMSIS/platform paths | PASS |
| BTN-R31 | All four original physical pin/index mappings plus invalid indices 4..255 | PASS (mock GPIO) |
| BTN-R32 | Simultaneous inc/dec press and hold cancel in actual tuning FSM | PASS (mock GPIO) |
| BTN-R33 | BTN1 + BTN4 advances without saving unconfirmed Red | PASS (mock GPIO) |
| BTN-R34 | Held BTN1/BTN2/BTN3/BTN4 across modes cannot produce stale actions | PASS (mock GPIO) |
| BTN-R35 | Error Wait BTN1 recovery preserves drafts; held inputs stay suppressed | PASS (mock GPIO) |
| BTN-R36 | Holding Manual BTN2 advances only one phase | PASS (mock GPIO) |
| BTN-R37 | Holding Night BTN2 toggles once; Night→Auto holds do not change mode again | PASS (mock GPIO) |
| BTN-R38 | Original full traffic-controller regression retained, plus new traces | PASS |

Additional tests: the uint32 hold-counter maximum boundary emits without overflow; invalid STM32 input contexts/zero masks are rejected by binding; legacy clear/reinit/hold/press queries are compared with a pre-M3 reference over **100,000 deterministic four-input samples**, including bounce, long holds, asynchronous/combined event consumption and mode clear. This is finite differential coverage, not proof for all traces. Direct standalone demo and optional M2 polling demo both execute PASS. No physical GPIO test result is claimed.

The existing `--sanitize` option now also covers direct Button tests/example on compiler installations with ASan/UBSan runtimes. The current MinGW environment lacks libasan/libubsan as established during M2; no sanitizer success is claimed and no toolchain install was introduced.

## Resource evaluation: ARM, not host estimates

Target `size -A`/`nm -S` evidence is preserved in ignored build outputs; a separate ignored ARM object `build/m3_size_probe.o` exports arrays whose lengths are `sizeof` each structure. It is compiled for the same Cortex-M3 ABI and not linked into firmware.

| Structure/object | ARM bytes | Host bytes (diagnostic only) |
|---|---:|---:|
| Button | 32 | 48 |
| ButtonConfig (embedded in each Button) | 20 | 32 |
| DigitalInput (embedded in config) | 8 | 16 |
| STM32DigitalInput context | 8 | Not used for ARM estimate |
| Four `app_buttons` (BSS, nm) | 128 | Not used for ARM estimate |
| Four `button_inputs` (initialized data, nm) | 32 | Not used for ARM estimate |
| Total named four-button adapter objects | 160 | Not used for ARM estimate |

Do not sum config/input size again on top of Button; they are embedded. There is no additional shared static ButtonConfig table: configuration is assembled during Init and copied into each object. GPIO contexts are initialized `.data`, fixed by application contract despite their writable C type. There is no global storage in generic Button/DigitalInput. Add/update allocates nothing.

The baseline's eight target arrays total **36 B**, confirmed by target symbols: four enum-state arrays of 4 B each, three flag arrays of 4 B each, one counter array of 8 B. M3 replaces them with 160 B named storage (**+124 B**). Linker heap/stack alignment drops 4 B, so net allocated SRAM rises **120 B**. These are target measurements, not assumptions about host enum sizes.

| Metric, bytes | Verified M2 baseline | M3 | Delta |
|---|---:|---:|---:|
| GNU size text | 43780 | 44108 | +328 |
| GNU size data | 580 | 612 | +32 |
| GNU size bss | 2460 | 2548 | +88 |
| Flash estimate, text+data | 44360 | 44720 | +360 |
| GNU data+bss aggregate | 3040 | 3160 | +120 |
| Actual `.text` | 40844 | 41172 | +328 |
| Actual `.data` in SRAM | 572 | 604 | +32 |
| Actual `.bss` | 920 | 1012 | +92 |
| `._user_heap_stack`, including alignment | 1540 | 1536 | −4 |
| Allocated SRAM section sum | 3032 | 3152 | +120 |

Configured minimum heap/stack sizes are unchanged (512+1024 B); only alignment padding changes. GNU aggregate data includes 8 B init/fini arrays placed in Flash; aggregate bss includes heap/stack reservation. Flash estimate sums sections, excluding inter-section padding. No peak runtime stack/heap usage or execution latency was measured. No validation or suppression behavior was removed to save memory.

Other compatibility objects remain unchanged: M1 timer pool=60 B; M2 default Scheduler/task/legacy-callback named objects=444 B on ARM. M3's four-button adapter=160 B includes all copied config/input context overhead. Their presence is an intentional migration boundary, not hidden singleton state inside reusable libraries.

## Limits, hardware status and M4 readiness

Single serialized foreground owner only. Input callback/context and Button lifetime are caller responsibilities; raw bool input has no failure status. Physical debounce/hold/repeat duration depends on sampling cadence; delayed polling and bounce stretch it. Pending events coalesce and are not counted; release drops pending hold/repeat by legacy policy. No timestamps means timestamp wrap testing is inapplicable rather than an unimplemented time guarantee.

Hardware remains **pending**: no board flash, scope, contact-bounce measurements or physical button/mode demo was performed. Source and mock tests verify the unchanged mapping/pull-up/cadence and behavior; they do not establish physical input quality or hard real-time accuracy. Hardware-only validation from M1/M2 remains open.

M3 software acceptance is complete and provides a stable base for **M4 — Generic FSM Engine**: input processing and events are reusable and isolated while priorities and all six modes stay in unchanged application FSMs. Define M4 transition/action/context semantics before migration; preserve these button event ownership rules and regression traces. No generic FSM implementation was introduced in M3.

### Subsequent provenance note — M4 baseline (2026-12-01)

The original M3 record above is retained as historical evidence. M3 was subsequently committed as `1119c13` and reapplied on the isolated framework branch as `4a93541`; these source trees match. M4 reran the full host suite/examples and ARM build at `4a93541`, reproducing the M3 memory table exactly before changes. See [M4 verification](m4-verification.md) for current branch and comparison metadata; main intentionally remains the PR #1 submission baseline.
