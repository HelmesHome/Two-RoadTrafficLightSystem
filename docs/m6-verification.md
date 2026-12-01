# M6 verification and target resources

Baseline **a77f2f5309cf5195d208c9305084c3693c2c8837** was verified clean locally and on open Draft PR #4 before changes. Stable main remains **3d948b23d4ccdc6a4b7c5af7f0f20fc82918609b**. Work stays on `refactor/framework-development` and that same PR, without merge/tag/new PR. Focused steps: f69e360 ownership/config, 5677acd mode/native component binding, 59f76cf initialization/native callbacks/isolation, 09338f7 composition root/adapter retirement/differential, 7ef4f20 constructor guard/resource evaluator, followed by documentation. Final delivery hash is reported in the PR/response rather than self-referencing this file.

The [architecture report](m6-architecture.md) contains the complete pre-migration ownership audit, final dependency graph, public API, lifecycle contracts and explicit policy differences. M1-M5 library implementations are unchanged. Generated HAL/CMSIS, .ioc, linker script, pins, clock/I2C/UART/TIM2 configuration remain unchanged. No heap, C++, RTOS, event bus or Logger abstraction was introduced.

## Actual checks

Baseline and final command: `python tests/run_tests.py` with GCC 13.2 MinGW. All existing reusable-library examples and regression targets execute. The new composed application test target uses C99 `-pedantic -Wall -Wextra -Werror`, standard/library/application/diagnostic-header include paths only: **no HAL/CMSIS or mock HAL headers**. Existing diagnostic function is stubbed, not replaced with a new abstraction. Historical test formatting retains its existing misleading-indentation exception. Sanitizers were not executed because this host toolchain lacks their runtimes.

| Verification | Result |
|---|---|
| M1 timer initialization/expiry/consumption/restart/stop/remaining/zero/wrap/delay/independent instances and historical ID adapter | PASS |
| M2 Scheduler library, 20,000-operation reference model, wrap/critical hooks/adapters/examples | PASS |
| M3 Button library, 100,000-sample differential, GPIO adapter and input-mode assertions/examples | PASS |
| M4 generic FSM lifecycle/guards/reentry/two-instance example and historical application lifecycle/timer-start assertions | PASS |
| M5 DHT20/LCD1602/TrafficPair protocol, error/stale/cache/fairness/backoff/wrap/safety/two-instance tests, STM32 adapters and portable lab-display example | PASS |
| Original complete traffic-controller assertions, Amber jitter/delayed green/wrap and peripheral regressions | PASS; retained in historical target, not deleted |
| M6 public construction/config validation, init-once/recursive Init, recoverable I2C startup failure and default output/startup count | PASS |
| M6 native app/trigger/fetch schedule | PASS: trigger not pending at tick 4, pending at 5 and 14, successful fetch at 15; separate periodic library and differential coverage retained |
| M6 full/partial task registration failure | PASS: no leaked controller task, unrelated task preserved, all-red, later Start retry succeeds |
| M6 sensor full-capacity one-shot failure/recovery, Stop cancellation and repeated Stop/Start | PASS |
| M6 six modes, phase inheritance/Manual advancement, unconfirmed edit versus confirmed draft, explicit tuning reentry, Error Wait/correction/Saved/Night/Warning and timer stop/restart | PASS |
| M6 actual callback recursive Update / nested transition in entry | PASS: rejected, TC_FAULT latched, commanded and captured outputs all-red, no non-returning Error_Handler dependency |
| M6 unknown descriptor recovery | PASS: all-red then one Auto initialization, no same-invocation destination Update |
| Two independent controllers | PASS: separate clocks/input contexts/buses/output captures/Schedulers; 5/3/2 vs 9/6/3; independent phases/modes/drafts/events/measurements/LCD/output. Mutating/driving one leaves the other's entire controller object and I/O counters unchanged |
| Committed M5/current normalized differential | PASS: 6,835 matching lines, including original 6,259 snapshots, physical held/repeat/simultaneous/wrapping inputs, sensor errors/CRC/stale/recovery/registration failure and both LCD failure sites/post-transaction backoff |
| M3/M5/current original observations | PASS: original 6,259-snapshot hash preserved: `1b7cae6b0d856721d2f8cd72a6b8ff59fa84f28822a79be027f452dca283a22d` |
| Managed Debug/Release roots/includes, startup all-red placement, portable application boundary and single BSRR write site | PASS |
| ARM symbol rejection of old bridge/pools/devices/mode globals | PASS |

`tests/run_controller_differential.py` reconstructs committed M5 via read-only git archive in ignored build storage. It compares normalized mode/outputs/active timings/drafts/edit/candidates/substates/phases/Night/timer/event/block/hold/LCD observations and extended sensor measurement/validity/pending/cache/retry/task-list observations. Mock-only timing/failure hooks are added to the archived transport stubs, not baseline production algorithms. Pointer addresses/layouts and numeric task-ID allocation order are not treated as application observations. During physical input traces the composed side drives the public Update API; the original injected-event trace uses an observation fixture for post-sampling event injection. New public tests separately execute real native scheduled callbacks.

`tests/run_mode_differential.py` retains the historical M3/M5 oracle. The original matching observation hash then also matches composed M6; coverage was not reduced to accommodate the migration. Historical adapters stay isolated with unchanged algorithms. These are finite deterministic tests, **not formal equivalence or hardware validation**. Oracle runs require the committed Git objects; shallow source exports without them cannot execute that comparison.

## ARM firmware and reproducibility

Baseline and final: GNU Arm **9.3.1 20200408**, Cortex-M3 Thumb soft-float, `-std=gnu11 -O0 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32F103xB`, function/data sections, nano/nosys specs, GC sections, float printf and unchanged STM32F103RBTX_FLASH.ld. Command: `python tools/build_firmware.py --cc <toolchain>/arm-none-eabi-gcc.exe`.

**Complete compile/link PASS: 40 translation units**, versus M5's 44. Each production source compiles once; there are no duplicate object stems/symbols and no legacy/example source roots. The 21 pre-existing unused-parameter warnings remain confined to syscalls.c; no new application/library warning. Both CubeIDE configurations are checked through XML; a GUI-launched IDE build was not performed.

Baseline ELF/map/log were saved immediately after baseline verification under ignored `build/m6-baseline`. `tools/evaluate_m6_firmware.py --cc <toolchain>/arm-none-eabi-gcc.exe --baseline build/m6-baseline/traffic_light.elf` evaluates `size -A`, `nm -S`, target sizeof probes and compiler stack-usage files. It writes ignored JSON/probes/objects under `build/m6-resource`, rejects obsolete linked state and identifies actual named owners. To reproduce from another checkout, build the committed M5 snapshot in an isolated directory first and pass that ELF as --baseline, then build current firmware with the identical settings. No generated ELF/BIN/map/log/object/stack artifact is committed.

| Bytes | M5 | M6 | Delta |
|---|---:|---:|---:|
| GNU text | 48124 | 49616 | +1492 |
| GNU data | 588 | 532 | -56 |
| GNU bss | 2668 | 2636 | -32 |
| Flash estimate, text+data | 48712 | 50148 | +1436 |
| GNU data+bss | 3256 | 3168 | -88 |
| Actual `.text` | 45052 | 46552 | +1500 |
| Actual `.rodata` | 2804 | 2796 | -8 |
| Actual `.data` | 580 | 524 | -56 |
| Actual `.bss` | 1132 | 1096 | -36 |
| Actual `._user_heap_stack` span | 1536 | 1540 | +4 alignment |
| Allocated SRAM sections | 3248 | 3160 | -88 |

Configured heap/stack remain **512/1024 bytes**, total 1536; the final user-heap-stack section includes four alignment bytes. GNU data includes eight Flash init/fini-array bytes; GNU bss includes the reserved heap/stack section. Allocated SRAM is actual .data+.bss+heap/stack span. Flash estimate sums section sizes without alignment gaps. These are static allocation measurements, not runtime stack/heap peaks.

ARM sizeof, measured rather than inferred from host pointers:

| Type | Bytes |
|---|---:|
| TrafficController | 484 |
| TrafficControllerConfig | 112 |
| TrafficTiming | 12 |
| AutomaticContext | 16 |
| ManualContext | 1 |
| TuningContext | 52 |
| NightContext | 2 |
| TrafficPresenter | 8 |
| ModeContext | 2 |
| Scheduler | 44 |
| SchedulerTask | 28 |
| STM32I2CBus / STM32TrafficOutput / STM32DigitalInput | 4 / 12 / 8 |

Actual named ELF objects: traffic_controller **484 B**, runtime_scheduler **44 B**, runtime_tasks[10] **280 B** (808 B total application/runtime); board_i2c **4 B**, board_outputs **12 B**, board_inputs[4] **32 B** (48 B board configuration). Generated hi2c1/htim2/huart2 remain **84/72/72 B**. Six shared immutable mode_states remain **72 B Flash**, not per-instance SRAM.

Embedded timers, buttons, devices, presenter and copied interfaces are already included in 484 B; do not add their sizes again. Software timer/button/device state is **relocated**, not eliminated. Scheduler/task storage likewise moves ownership without being freed. The **120-byte legacy_callbacks bridge is actually absent**, as are legacy_scheduler/legacy_tasks, sw_timers/app_buttons, all old singleton device/lazy-init objects, global mode/context/timing symbols and the default platform I2C binding. Production compatibility wrapper storage is **zero**. Remaining Core modules are actual board adapters/diagnostics and generated platform runtime. Net section reduction is 88 B after new lifecycle/task-ID metadata and alignment, not a sum of every removed symbol.

Compiler -fstack-usage with identical O0 target settings reports individual frames: main **184 B**, DefaultConfig **144 B**, presenter environment formatter **88 B**, Controller_Init **80 B**, SensorFetch **72 B**. The first constructor version used a large compound-literal context copy and reported 568 B; direct memset removed it before delivery. These are individual compiler estimates, not complete call-chain bounds or measured peak runtime usage; printf/HAL/interrupt stacking still need board measurement. No stack reservation change was made.

## Changed files and remaining limits

New `Application/Inc/traffic_controller.h` and internal declarations plus seven separate application sources provide instance state/handlers/presenter/runtime callbacks. `Core/Src/main.c` now composes native runtime and board contexts; device_io_stm32 removes its default singleton binding. uart_log header/source only relocate main.h inclusion; diagnostic behavior is unchanged. Twenty-two original mode/adapter headers/sources move from Core to tests/legacy, plus a test-only legacy I2C binding/README, so prior assertions still execute without linked production singleton storage. Build roots/includes/scripts and existing harness include paths are updated. New public/isolation tests, observation fixture, committed-M5 differential runner and target resource evaluator provide M6 evidence. README/architecture/report describe the final composition. Reusable library C/H implementations, generated Drivers, hardware mappings, .ioc and linker file are unchanged; library READMEs now distinguish retired compatibility wrappers from current native composition.

No confirmed normal-path behavior regression remains in the executed coverage. Deliberate non-normal-path policies are explicit: transactional app/trigger Start, latched status/all-red instead of portable Error_Handler, constructor/update/transition reentry rejection, and opaque numeric task-ID allocation-order changes due to separate heartbeat wiring. Core output safety is reasserted after a failing nested callback returns.

Remaining limits: one serialized foreground owner; no thread/RTOS safety or callback lifetime enforcement; caller-provided matching ten ms clock/ticks/poll cadence; existing timer wrap/gap assumptions; synchronous I2C BUSY race and UART latency; caller-owned >80 ms conversion wait; physical same-address sensor restrictions; uncertain LCD state after partial transfer/power loss requiring explicit recovery; no physical output readback. Init records recoverable communication failure without automatically retrying full LCD hardware initialization. Production sensor/display error policies otherwise remain M5 behavior. Stop is scheduling cancellation, not an implicit mode reset. Public context fields are private by convention.

**Hardware verification remains pending.** No board flash, two physical systems, six-mode/recovery electrical demonstration, GPIO waveform/phase/hold timing, reconnect/partial-transfer behavior, I2C/UART latency or measured stack peak was performed. Software/mock/build results must not be described as those hardware passes.

M6 supplies a verified software baseline for **M7 ? Final Reusability Demonstration and Verification**. M7 examples/features have not begun. Keep the same Draft PR #4 unmerged and stable main available until the framework and required review are complete.
