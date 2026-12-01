# M5 implementation and verification

## Verified baseline and scope

Baseline: **44c4d2b621a9f7ff6da0064bf5e6d58a32572183**, the integrated M4 head of open Draft PR #4. Before implementation, the working tree was clean; M1-M4 host tests, six-mode lifecycle tests, 6259 observable M3/M4 trace snapshots and the complete ARM build passed. The M4 resource report is in [m4-verification.md](m4-verification.md). The baseline ELF/build log were retained under ignored `build/m5-baseline/` for direct target comparison. No physical hardware verification was performed or established by these checks.

All changes stay on `refactor/framework-development`, the same source branch of PR #4. The last remote inspection before delivery found PR #4 draft/open at 44c4d2b and main at **3d948b23d4ccdc6a4b7c5af7f0f20fc82918609b**. Main is untouched; no merge, new PR, tag, M1-M4 redesign or M6 composition work is part of M5. The user explicitly removed Logger/ByteSink from the [agreed M5 scope](m5-spec.md). Existing `uart_log.c/.h` remain unchanged, rather than adding a new logger requirement.

Focused implementation commits: `c6432db` DeviceIO/STM32 boundary, `e7fdbfb` DHT20 extraction, `c02f497` LCD1602 extraction and `2aa6f50` atomic TrafficPair/device-reuse verification. Documentation and additional contract checks follow these commits. The final delivery hash is reported in the PR and delivery response, avoiding a self-referential commit ID in this file.

## Architecture audit and migration

| Baseline owner | Coupling/state found | M5 boundary |
|---|---|---|
| `dht20.c/.h` | Global mutable measurement, private pending flag, hi2c1, HAL I2C/GetTick/delays, CRC/protocol/conversions, Scheduler fetch registration and uart_log | Portable `DHT20Device` owns protocol/measurement/pending. Core owns periodic/one-shot policy, registration-failure handling and messages. Legacy measurement is a const view of the sole instance. |
| `lcd.c/.h` | Desired/confirmed row arrays, next row, retry state, manual notice/deadline, direct HAL I2C/time/delay, all traffic/environment text | `LCD1602Device` owns encoding/init/buffers/cache/retry/fairness. Core retains traffic and environmental presentation plus notice state. Clock/bus/delay injected. |
| `traffic_light.c/.h` | Two cached road bytes, GPIOB pin macros, BSRR write and logical safety/mode mapping | `TrafficPair` owns road states/safety; STM32 adapter owns validated pins/one BSRR write. Core keeps only application pair-mode mapping and legacy functions. |
| `uart_log.c/.h` | UART2, 96-byte formatting buffer, 10 ms synchronous transmit | Unchanged existing application facility; excluded from reusable-library scope. |
| `main.c`, FSM modules | HAL startup, GPIO/I2C/UART config, task registration, environmental display guard, six-mode policies/internal enums | Unchanged production code. Composition, remaining app singletons and presentation coordination stay for M6. |
| Existing platform adapters | PRIMASK, digital inputs and board pins | M1-M4 adapters unchanged; a separate DeviceIO STM32 boundary is added. |

Dependency map:

```text
main / traffic FSMs (unchanged)
  +-- dht20 compatibility -> DHT20Device -> I2CBus
  |        +-- Scheduler (fetch policy), uart_log (messages)
  +-- LCD presenter -> LCD1602Device -> I2CBus + Clock
  |        +-- DHT20 const measurement view (formatting only)
  +-- traffic compatibility -> TrafficPair -> TrafficPairOutput

DeviceIO STM32 adapters -> HAL I2C / HAL tick / startup delay / GPIOB BSRR
Portable device libraries -> DeviceIO headers + standard C only
```

The copied interfaces have caller-owned borrowed contexts, not singleton transports inside the reusable libraries. The Core compatibility layer deliberately still creates one application instance per device and one shared I2C1 handle binding. There is no second measurement authority, timer/pool, road-state cache or LCD algorithm in Core. No heap allocation was added. The portable public API, static memory/lifetime requirements, callback result conventions and standalone example are documented in [DeviceIO README](../Libraries/DeviceIO/README.md) and public headers.

Generated HAL/CMSIS sources, `.ioc`, startup assembly, linker layout, pin definitions, I2C1 100 kHz/UART2 config, timer registration and Cube-generated initialization routines are unchanged. `.cproject` adds include paths for DeviceIO/DHT20/LCD1602/TrafficPair and source roots for the three compiled drivers in both Debug/Release. Header-only DeviceIO has no source root. Example mains are excluded. The independent build enumerates each new driver once; there are no duplicate object stems or symbols.

## Compatibility and focused corrections

- DHT20 keeps the initial trigger at five 10 ms ticks, 400-tick period, ten-tick one-shot fetch, status/CRC checks, exact conversion equations, humidity bounds, retention, invalid-after-two policy and saturated errors. Trigger failure and fetch-registration failure leave no pending conversion. Future successful measurements restore validity. No driver calls Scheduler or logging.
- Conversion timing is a caller contract (>80 ms), explicitly tested with a mock-ready early fetch; no timing enforcement is claimed inside DHT20. The sole measurement owner is the device context. Legacy readers use a const macro/getter view; external writers/linkers of the former global must migrate and rebuild.
- A focused startup defect is fixed: failed final calibration-reset writes now produce `DHT20_INIT_INCOMPLETE` and an application diagnostic instead of being ignored. All three reset registers are still attempted. There is no added final status readback.
- LCD encoding/init command order and nominal delays, padding/truncation, alternating rows, maximum cursor+character per Service, zero transfers when unchanged, two ms timeout and 500 ms post-transaction backoff are preserved. Explicit confirmation bits support character zero. Immediate legacy cursor/string operations now invalidate the cache, preventing silent stale assumptions. Subsequent Service restores desired text. Clear retains the original two ms initialization delay.
- The Core presenter retains labels, formatting, Saved/FIX/REV messages and one-second Manual notice. The unchanged main guard preserves Error Wait ownership. The existing void LCD startup API still ignores startup transaction errors; the portable API returns the first failure while attempting all commands.
- All nine legacy traffic pair mappings and eight individual functions delegate to the sole TrafficPair. Invalid raw codes and Green/Green resolve to all-red; intentional all-off, all-amber and Off/Red remain valid. Exactly one paired callback is emitted per operation. GPIOB set/reset masks are disjoint; startup all-red is latched before enabling pins.

## Executed verification

Command: `python tests/run_tests.py`, host GCC **13.2.0 MinGW**. Portable device targets compile as **C99, -pedantic -Wall -Wextra -Werror**, with only their library include directories (and portable test helpers). No Core, HAL mock, CMSIS or scheduler headers are in those standalone compile commands. Test formatting in the older DHT harness uses the existing misleading-indentation warning exception; production device code and other standalone tests pass strict warnings. Sanitizers were not run: this host toolchain lacks the ASan/UBSan runtimes.

| Coverage | Result |
|---|---|
| M1 timer standalone/example/all-ID adapter | PASS |
| M2 Scheduler lifecycle, 20,000-operation model, critical-section adapter/examples | PASS |
| M3 Button lifecycle, 100,000-sample differential, adapters/input-mode regressions/examples | PASS |
| M4 generic FSM lifecycle/guards, two-instance example, mode ownership/drafts/reentry/recovery/Saved/timer/LCD tests | PASS |
| Original complete traffic-controller and peripheral regressions, Amber jitter/wrap tests | PASS |
| M3/current observable mode trace | PASS: 6259 matching snapshots, SHA256 `1b7cae6b0d856721d2f8cd72a6b8ff59fa84f28822a79be027f452dca283a22d` |
| DHT20 initialization/probe/calibration faults, fixed CRC vector/command, valid/negative/boundary frames, status/CRC/read/write errors, stale/saturation/retention/recovery, cancel/duplicate/no-pending/early-fetch, two instances | PASS |
| DHT20 Core registration, full Scheduler failure/cancel and subsequent recovery, display behavior | PASS, prior assertions retained |
| LCD1602 all initialization command encodings/delays, data encoding, padding/truncation/bounds, cache/no-change/fairness/two-transfer limit, both failure sites, post-transaction backoff/tick wrap, immediate API invalidation, two instances | PASS |
| TrafficPair every raw pair, double-green/invalid fallback, individual setters, one callback, two instances | PASS |
| STM32 mock seven-bit address shifts, BUSY precheck/status mapping, clock/delay, BSRR masks/unrelated bits/startup latch/config rejection | PASS |
| Portable lab-monitor example | PASS: fixed 25 C / 50% RH frame, non-traffic formatting, 32 bounded refreshes, no unchanged-content writes |
| Mode/sensor read-only views | PASS: attempted writes rejected by expected compile failures |
| Static main startup order/environment guard/sensor registration/FSM driver boundaries/single BSRR write site; CubeIDE Debug and Release roots/includes | PASS |

This is finite host/source/build evidence, not formal equivalence, an electrical atomicity measurement, actual sensor/display readback or proof of every possible trace. The trace oracle requires the committed M3 Git object; a shallow source export without it cannot run this differential test. HAL status and faults are injected mocks. Hardware reconnect, bus latency and physical startup/flicker remain unverified.

## ARM build and memory

Command: `python tools/build_firmware.py --cc <STM32CubeIDE toolchain>/arm-none-eabi-gcc.exe`. Both baseline/final use **GNU Arm 9.3.1 20200408**, Cortex-M3 Thumb soft-float, `-std=gnu11 -O0 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32F103xB`, function/data sections, nano/nosys specs, GC sections and float printf, the same linker script and heap/stack settings. **Compile/link PASS, 44 translation units** versus baseline 40. The 21 warnings are the same pre-existing unused parameters in `syscalls.c`; no new compiler warnings were added. This validates the independent build, not a GUI-launched CubeIDE build; both managed configurations are inspected by automated XML assertions.

| Bytes | M4 baseline | M5 final | Delta |
|---|---:|---:|---:|
| GNU text | 45596 | 48124 | +2528 |
| GNU data | 612 | 588 | -24 |
| GNU bss | 2564 | 2668 | +104 |
| Flash estimate, GNU text+data | 46208 | 48712 | +2504 |
| GNU data+bss aggregate | 3176 | 3256 | +80 |
| Actual `.text` | 42588 | 45052 | +2464 |
| Actual `.rodata` | 2740 | 2804 | +64 |
| Actual `.data` | 604 | 580 | -24 |
| Actual `.bss` | 1028 | 1132 | +104 |
| `._user_heap_stack` | 1536 | 1536 | 0 |
| Allocated SRAM `.data + .bss + heap/stack` | 3168 | 3248 | +80 |

Flash estimate sums section sizes, not address alignment gaps. GNU data also includes eight Flash init/fini-array bytes; GNU bss includes the heap/stack reservation. The linker retains 512 bytes heap and 1024 bytes stack reservation; these are **static allocations, not measured peak runtime stack or heap usage**. No runtime heap use is added.

Intermediate GNU text/data/bss: after DHT20 (including DeviceIO) **46940/616/2584**; after LCD1602 **47604/580/2652**; after TrafficPair **48124/588/2668**. Production source is unchanged after the final build; subsequent changes add documentation/contract checks only.

Target `sizeof` probes compiled for ARM and checked with `nm -S`:

| Type | ARM bytes |
|---|---:|
| I2CBus | 12 |
| Clock / DelayProvider / TrafficPairOutput | 8 each |
| DHT20Measurement | 12 |
| DHT20Device | 32 |
| LCD1602Device | 108 |
| TrafficPair | 12 |
| STM32I2CBus | 4 |
| STM32TrafficOutput | 12 |

Actual named target symbols: `application_sensor` **32 B** BSS, `application_display` **108 B** BSS, `application_traffic` **12 B** BSS; lazy-configuration flags **1 B each**; shared `application_i2c` **4 B** data; `traffic_pins` **12 B** data. These sum to **171 B named device/configuration storage**, before linker padding. The LCD presenter retains `manual_notice` **1 B** and `manual_notice_until` **4 B**, adding five named bytes outside the device. Compatibility measurement projection costs **zero additional storage**. Embedded bus copies (24 B), LCD clock (8 B), pair interface (8 B) and measurement (12 B) are already included in the device sizes: do not add them a second time. Startup DelayProvider and temporary factory return values have no separate static symbol; runtime stack usage was not measured. The old per-device globals were removed, so the aggregate SRAM delta is +80 B, not +171 B.

## Changed files and remaining work

New components: `Libraries/DeviceIO/Inc/device_io.h`, DeviceIO README/environment example, `Libraries/DHT20/Inc/reusable_dht20.h` and `Src/reusable_dht20.c`, `Libraries/LCD1602/Inc/reusable_lcd1602.h` and `Src/reusable_lcd1602.c`, `Libraries/TrafficPair/Inc/traffic_pair.h` and `Src/traffic_pair.c`, and `Core/Inc/device_io_stm32.h` / `Core/Src/device_io_stm32.c`.

Compatibility changes: `Core/Inc/dht20.h`, `Core/Inc/lcd.h`, `Core/Src/dht20.c`, `Core/Src/lcd.c`, `Core/Src/traffic_light.c`. Build/test/docs changes: `.cproject`, `tools/build_firmware.py`, `tests/run_tests.py`, `tests/run_mode_differential.py`, `tests/test_system.c`, `tests/mocks/stm32f1xx_hal.h`, portable `tests/device/mock_device_bus.h`, three new device test files and STM32 DeviceIO test, README and M5 scope/report. No generated build artifacts are committed.

No confirmed valid-path regression remains in the executed tests. Confirmed limitations: serialized synchronous HAL and BUSY race; explicit caller-owned conversion wait and context lifetime; same-address physical sensor restriction; no output feedback; uncertain panel state after partial transfer/power loss and explicit reinitialization; legacy void LCD startup error handling; singleton Core adapters/application globals remain. Existing logger remains outside this milestone, with its synchronous UART latency unchanged.

**Hardware verification: pending.** No board flash, physical mode/recovery demonstration, measured phase/hold timing, I2C/UART fault latency, sensor/display reconnection or GPIO waveform measurement was performed. Host pass labels must not be relabeled hardware passes.

M5 provides a tested software baseline for **M6 ? TrafficController Composition**: device contexts and narrow interfaces are ready to be supplied by a controller owner. M6 has not begun. Keep PR #4 draft/unmerged until the framework and required hardware review are complete; stable main remains available as the fallback submission.
