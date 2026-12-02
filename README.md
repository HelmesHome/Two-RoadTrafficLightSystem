# CO3009 — Two-Road Traffic Light System

STM32F103RB course project for XNUCLEO-F103RB, with six operating modes, a cooperative delta-list scheduler, DHT20 and a 16x2 I2C LCD. Existing teammate module boundaries and button assignments are preserved.

## Hardware and wiring

| Function | MCU pins / configuration |
|---|---|
| Road 1 signals A / B | PB3 / PB5 |
| Road 2 signals A / B | PB4 / PB10 |
| BTN1 / BTN2 / BTN3 / BTN4 | PA8 / PA9 / PC7 / PB6; active low, pull-up |
| I2C1 SCL / SDA | PB8 / PB9; remapped, 100 kHz |
| DHT20 / LCD backpack | 7-bit addresses 0x38 / 0x21 |
| USART2 TX / RX | PA2 / PA3; 115200, 8N1 |
| Heartbeat LED | PA5 |
| Debug | SWD PA13 / PA14; JTAG disabled to free PB3/PB4 |

Each traffic module decodes **AB** as 00=Off, 01=Amber, 10=Green, 11=Red. All four signals are GPIOB outputs. The driver writes both roads through one BSRR write, preserving unrelated pins; invalid pair states and conflicting individual green requests fall back to all-red. GPIO output latches are preloaded all-red before output configuration and before peripheral initialization. Physical reset-time behavior still needs measurement.

## Build and flash

```sh
git clone https://github.com/HelmesHome/Two-RoadTrafficLightSystem.git
cd Two-RoadTrafficLightSystem
git switch refactor/framework-development
```

Import with STM32CubeIDE: **File → Import → General → Existing Projects into Workspace**, select the repository, then **Build Project**. Use the existing STM32F103RB configuration. The 64 MHz timer clock, TIM2 prescaler 7999 and period 79 give a 10 ms interrupt. Do not change the pin mapping or clock to match a different board.

Connect ST-LINK, choose **Run As → STM32 Cortex-M C/C++ Application**, select ST-LINK/SWD, and verify the download. Reset the board and run the demo checklist below. The supplied launch configuration may need local probe/path selection.

An isolated build is available without changing generated `Debug/` files:

```sh
python tools/build_firmware.py --cc "C:/path/to/bin/arm-none-eabi-gcc.exe"
```

With the compiler on PATH, omit `--cc`. This builds `Application/Src`, native library sources, Core platform/diagnostic files, enabled HAL modules and startup assembly exactly once; historical adapters and example mains are excluded. Outputs: `build/firmware/traffic_light.elf`, `.bin`, `.map`, `build.log`. Retain the managed include/source roots when regenerating CubeMX settings. For board testing, use the frozen artifacts and verify checksums from [the test plan](docs/hardware-test-plan.md).

## Modes and buttons

| Mode | BTN1 | BTN2 | BTN3 | BTN4 |
|---|---|---|---|---|
| 1 Automatic | Manual, inherit current phase | unused | unused | unused |
| 2 Manual | Tune Red, start session | next phase | unused | unused |
| 3 Tune Red | Tune Amber, discard unconfirmed edit | increase | decrease | confirm Red draft |
| 4 Tune Amber | Tune Green, discard unconfirmed edit | increase | decrease | confirm Amber draft |
| 5 Tune Green | Night, discard unconfirmed edit | increase | decrease | confirm Green draft and validate all drafts |
| 6 Night / Warning | Automatic, restart RED_GREEN | toggle blinking amber / all-red warning | unused | unused |

Automatic and Manual share the sequence **RED_GREEN → RED_AMBER → GREEN_RED → AMBER_RED → RED_GREEN**. Default R=5, G=3, A=2 seconds gives a nominal 10-second cycle. Manual holds the inherited phase until BTN2 advances it.

Tuning lights blink every 250 ms: both red, both amber, or road 1 green while road 2 stays red. Green OFF keeps road 2 red. Night starts with both amber ON, toggles every 500 ms, and Warning holds both red with the blink timer stopped. Switching back to blinking starts ON. Mode 6 is manually selected; no extra sensor or RTC is required.

BTN2/BTN3 in tuning repeat after approximately 1 second, then every 500 ms of button sampling. Values saturate at 1 and 99. Simultaneous increase/decrease cancels; BTN1 wins over save in the same iteration. A mode transition clears pending events and requires held buttons to be released before they act again. Sampling delays can stretch debounce and repeat times.

## Timing adjustment and recovery

Three separate layers are retained: the live editing value, confirmed session drafts, and the active configuration. BTN4 on Red/Amber confirms only that draft. The one-second `SET` message acknowledges confirmation. Only Green confirmation can commit the complete configuration. BTN1 advances without saving the live edit.

Active values must be 1–99, G and A positive, and **R = G + A** (thus valid R is at least 2). On invalid final confirmation, both roads stay red for Error Wait (10 seconds):

- If R < G+A and the sum fits 99, propose R=G+A.
- If R > G+A, propose G=R−A, provided the result is valid.
- Otherwise keep the previous active values and roll drafts back on timeout.
- An Amber confirmation with draft R < A retains the existing early error/rollback policy.
- Every candidate is revalidated immediately before commit.

The LCD shows `FIX:10s B1:EDIT` for a possible correction or `REV:10s B1:EDIT` for rollback. BTN1 during Error Wait returns to Tune Red with confirmed drafts preserved; `EDIT:DRAFTS KEPT` appears for one second. `SAVED R..G..A..` indicates a complete commit. The countdown occupies the environment row until Error Wait ends. Timeout correction returns to the original tuning step with a saved message; rollback returns to Tune Red. Neither path automatically exits tuning.

## Scheduler and timing behavior

A fixed 10-slot delta list supports periodic and one-shot tasks. **Only `Scheduler_UpdateISR(&runtime_scheduler)` is strictly O(1)**: the ISR increments a volatile tick counter. Main-context operations account elapsed ticks across the delta list, including ready heads. Insertion/deletion and elapsed accounting traverse at most 10 slots; task-ID collision handling is also bounded by the occupied IDs. No heap allocation or callback execution occurs in the timer ISR.

PRIMASK critical sections restore the previous mask. Callbacks run after the section is released. Periodic tasks retain their IDs and are reinserted before callbacks, reserving their slots and anchoring the next release to the prior schedule. Missed releases are coalesced, not replayed for every missed tick. Each dispatch processes at most 10 callbacks before returning to the main loop. A callback can delete its own already-reinserted periodic registration. Registration failures are checked: essential application/timer startup failures enter all-red fatal handling; optional heartbeat registration failure is logged; sensor fetch failures increment sensor errors and retry on a later trigger.

Automatic mode derives countdowns from phase elapsed milliseconds. On entry to either Amber phase, the start timestamp is sampled after applying the Amber output, so previous-phase jitter is never deducted from its configured interval. Sub-tick lateness below 10 ms is carried only when entering Green. Lateness of 10 ms or more also rebases Green. Amber protection can extend the cycle by the entry jitter. These intervals use the HAL millisecond clock; physical timing still needs measurement. Each invocation advances at most one phase, so a long stall extends the cycle rather than rapidly skipping amber. There is no hard real-time guarantee.

## Peripherals and latency limits

DHT20 trigger remains every 4 seconds, with one fetch after 10 scheduler ticks (nominally 100 ms; at least about 90 ms allowing tick phase). This conservatively exceeds the >80 ms conversion wait in the [Aosong DHT20 datasheet](https://www.aosong.com/userfiles/files/media/Data%20Sheet%20DHT20%20%20A1.pdf). The same document recommends measurements every two seconds; the existing slower four-second interval is retained. Busy/uncalibrated status and CRC-8 are checked before replacing measurements. The previous reading survives one failure; two consecutive failures mark it stale. A successful later reading restores validity. A pending-fetch flag prevents overlapping requests.

LCD updates are cached and queued. `LCD1602_Service()` writes at most one dirty character (cursor plus data: two I2C transactions) per application invocation, alternating rows, with 500 ms retry backoff. A full two-row repaint needs up to 32 invocations, nominally 320 ms. Display changes may appear incrementally. Native immediate LCD APIs exist for explicit use; old singleton wrappers are test-only. Normal runtime uses queued row updates.

The system still uses **blocking HAL I2C and UART**. Board I2C timeout arguments are 10 ms for LCD and 3 ms for DHT20; UART event logging retains a 10 ms timeout (95 bytes take about 8.25 ms at 115200). The STM32 adapter lets HAL wait for a pending STOP before both reads and writes. The bundled HAL has a fixed initial BUSY wait of 25 ms; a bus fault appearing after the precheck can still reach it. HAL timeouts are tick-based, with overhead, and are not exact execution bounds. Combined peripheral/logging work can exceed the nominal 10 ms application period. TIM2 continues accounting ticks while cooperative execution is delayed. Initialization-only `HAL_Delay()` calls remain in LCD/DHT20 setup before scheduling starts. A permanently stuck bus is not electrically recovered; a power-cycled LCD may require reset/reinitialization.

## Source layout

| Location | Responsibility |
|---|---|
| `Core/Src/main.c` | hardware/board/runtime composition, foreground dispatch and TIM2 tick binding |
| `Application/Inc`, `Application/Src` | TrafficController context, separate mode handlers and presenter |
| `Libraries/SoftwareTimer`, `Scheduler`, `Button`, `DigitalInput`, `FSM` | native instance timing/runtime/input/lifecycle components |
| `Libraries/DeviceIO`, `DHT20`, `LCD1602`, `TrafficPair` | portable hardware interfaces, protocols/cache and paired-output safety |
| `Core/Src/*_stm32.c`, `scheduler_platform.c`, `uart_log.c` | explicit STM32 adapters and existing application diagnostics |
| `Drivers/`, `Core/Startup/`, linker script | vendor support, startup and memory layout |
| `tests/legacy` | historical adapter/mode oracle, never compiled into firmware |
| `tests/`, `tools/`, `examples/environment_monitor` | regressions, build/audit/freeze tools and integrated non-traffic reuse demo |
| `docs/` | architecture, verification and pending physical test/debug guides |

## Verification and demo

Run host tests with Python 3 and GCC on PATH:

```sh
python tests/run_tests.py
```

## M1 reusable Software Timer

The instance-based C99 timer is in [`Libraries/SoftwareTimer`](Libraries/SoftwareTimer/README.md). Each context owns its state and accepts caller-provided millisecond timestamps; the library has no HAL/CMSIS dependency, global pool or heap allocation. Existing timer IDs and FSMs continue using a thin STM32 compatibility adapter.

`python tests/run_tests.py` runs portable timer tests, a standalone example, adapter compatibility tests and the existing system regression. Both CubeIDE configurations include the new library; refresh/clean-build after checkout. The independent ARM build script also compiles it.

See the [architecture/dependency audit and migration plan](docs/m1-architecture-audit.md) and [baseline, test/build results and memory comparison](docs/m1-verification.md). M1 changes only Software Timer; Scheduler, FSMs, Button, DHT20 and LCD remain at the stable PR #1 implementation. Physical hardware verification is still pending.

## M2 reusable Scheduler

[`Libraries/Scheduler`](Libraries/Scheduler/README.md) now provides caller-owned instances/task storage, configurable capacity, context callbacks and injected critical sections. The existing SCH API delegates through a type-safe bridge and STM32 PRIMASK adapter; TIM2, application task registrations and the six modes remain unchanged. Only the ISR tick update is O(1).

`python tests/run_tests.py` includes portable Scheduler tests, the two-instance example and legacy compatibility tests alongside M1/system regression. See [Scheduler contracts and limitations](Libraries/Scheduler/README.md). M1 audit/results remain historical baseline documents. Hardware validation is still pending.

## M3 reusable Button and Digital Input

[`Libraries/Button`](Libraries/Button/README.md) adds independent configurable button contexts over a small raw `DigitalInput` callback interface. The four-button adapter retains the board mapping, three-sample debounce, exact legacy hold/repeat polling behavior and block-until-release handling. FSM priorities and the M1/M2 implementations are unchanged.

`python tests/run_tests.py` includes portable Button tests, standalone/direct Scheduler demos, a 100,000-sample legacy differential trace and simulated mode-transition inputs. See [M3 verification and ARM memory comparison](docs/m3-verification.md). Physical hardware verification remains pending.

## M4 generic FSM and operating-mode coordination

[`Libraries/FSM`](Libraries/FSM/README.md) provides caller-owned lifecycle dispatch with immutable descriptors, explicit reentry and per-instance recursion guards. The six top-level application modes now use it; internal phases/substates remain enum-based. `system_mode` is a read-only projection of the authoritative descriptor. The application preserves the distinct global-versus-tuning same-invocation execution paths and tuning draft/recovery ownership.

See [M4 verification](docs/m4-verification.md) for baseline audit, transition tests, M3 differential traces, memory comparison and remaining limitations. Main remains the stable submission baseline; M4 is developed separately. No physical hardware verification is claimed.

## M5 reusable device libraries

[DHT20, LCD1602, TrafficPair and DeviceIO](Libraries/DeviceIO/README.md) now separate portable instance-owned protocol/state from STM32 hardware access and application scheduling/presentation. Legacy APIs delegate through thin adapters; I2C1/pin mappings, six modes, sensor scheduling and paired single-write GPIO output remain in place. Logger/ByteSink abstraction is excluded from M5; the existing UART implementation is retained.

`python tests/run_tests.py` includes portable fault/two-instance tests and the standalone environmental-display example. See [M5 scope](docs/m5-spec.md) and [verification/resource report](docs/m5-verification.md). Work continues in the same Draft PR #4 on `refactor/framework-development`; main remains the stable fallback. Hardware verification is pending. M6 composition has not started.

## M6 TrafficController composition

[`Application`](Application/Inc/traffic_controller.h) now composes native M1-M5 components into an application-specific `TrafficController`. Each instance owns timing, modes, drafts, timers, buttons, devices and presentation state. `main.c` wires board dependencies and a native Scheduler runtime; TIM2 performs only its O(1) tick update. Obsolete singleton adapters are isolated in `tests/legacy`, outside firmware roots. Earlier milestone sections describe historical checkpoints; production uses this composition.

See the [ownership/API/architecture diagram](docs/m6-architecture.md) and [M6 test, differential and ARM resource report](docs/m6-verification.md). `python tests/run_tests.py` includes two-controller isolation, native scheduling/failure/lifecycle tests and committed-M5 differential traces. No Logger abstraction, main merge or M7 work is included. Hardware verification is pending.

## M7 frozen board-test candidate

Software preparation is complete for **December 2, 2026**. Physical verification remains **PENDING**, PR #4 remains draft/unmerged, and stable main remains the fallback. Frozen source: `89c911023eb673a402499af9b23c635117a6888f`; subsequent documentation changes do not redefine the board image. No final submission tag is created.

```sh
python tests/run_tests.py
python examples/environment_monitor/run.py
python tools/build_firmware.py --cc "<toolchain>/arm-none-eabi-gcc.exe"
python tools/audit_production.py --cc "<toolchain>/arm-none-eabi-gcc.exe"
python tools/prepare_board_firmware.py --cc "<toolchain>/arm-none-eabi-gcc.exe" --framework-ref 89c911023eb673a402499af9b23c635117a6888f --verify-repeat
```

The [integrated environment monitor](examples/environment_monitor/README.md) reuses timer, Scheduler, Button, FSM, DHT20 and LCD1602 without TrafficController/HAL/UART. [M7 verification](docs/m7-verification.md) records lifecycle fixes, full regressions, architecture/target audit and cumulative resources. [Physical test plan](docs/hardware-test-plan.md) identifies the exact framework/fallback ELF/BIN paths and SHA-256 checksums; [debugger guide](docs/debugger-guide.md) explains actual watch expressions and read-only mode interpretation. Framework: 50,868 B Flash estimate / 3,160 B allocated SRAM. Firmware and command/checksum manifests stay in ignored build directories.

Administrative Start/Stop now require a quiescent foreground boundary and report TC_BUSY during callbacks/dispatch. Restart reapplies current output without resetting phases/timers; Stop is not a timed pause. Existing synchronous I2C/UART latency, explicit LCD recovery, caller lifetime/cadence/wrap and sensor conversion-wait assumptions remain. A visual or breakpoint-paused observation cannot establish precise timing/electrical atomicity. Logger stays outside the reusable framework.


## LCD pending-STOP correction (2026-12-02)

The bundled HAL requests STOP then returns without waiting for BUSY to clear.
An immediate BUSY rejection could accept a cursor command but skip its data,
then retry the cursor on every service call without painting the character.
LCD transactions now reach HAL's bounded BUSY wait and use a 10 ms board transfer
timeout. Queued one-character display service, traffic policy and pin mapping
are preserved. A permanently stuck bus still returns a HAL error; this is not
electrical bus recovery. The legacy HAL's initial BUSY wait can take 25 ms,
independent of the transfer timeout, so hard real-time latency is not claimed.

The portable display remains configurable; only the STM32 board composition
overrides its timeout to 10 ms. Adapter regressions distinguish transient BUSY
with successful HAL completion from genuine HAL_BUSY/HAL_TIMEOUT/HAL_ERROR.
Legacy HAL mocks model genuine BUSY at the HAL boundary. Existing frozen image
hashes document older candidates and do not describe this corrected source;
rebuild a new candidate for further physical acceptance. The stable-driver fix
was flashed and the user confirmed visible LCD countdown on the connected board.
The framework correction has host/ARM validation; separate physical framework
acceptance remains pending. PR #4 stays draft and is not merged into main.
