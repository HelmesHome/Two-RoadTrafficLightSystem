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

With the compiler on PATH, omit `--cc`. This builds `Application/Src`, native library sources, Core platform/diagnostic files, enabled HAL modules and startup assembly exactly once; historical adapters and example mains are excluded. Outputs: `build/firmware/traffic_light.elf`, `.bin`, `.map`, `build.log`. Retain the managed include/source roots when regenerating CubeMX settings. For board testing, select an exact revision, rebuild its artifacts and verify the checksums as described below.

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

The system still uses **blocking HAL I2C and UART**. The LCD library default is 2 ms; current STM32 board composition overrides it to 10 ms, while DHT20 uses 3 ms. UART event logging retains a 10 ms timeout. The STM32 adapter allows HAL to wait for a preceding STOP to complete rather than rejecting transient BUSY immediately. The bundled HAL has a separate initial BUSY wait of 25 ms, independent of the ordinary transfer timeout. These tick-based timeouts are not exact execution bounds; combined peripheral/logging work can exceed the nominal 10 ms app period. TIM2 continues accounting ticks while foreground work is delayed. Initialization-only blocking delays run before scheduling. A stuck bus is not electrically recovered; a power-cycled LCD may require explicit reset/reinitialization.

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

## Verification and examples

Run host tests with Python 3 and GCC on PATH:

```sh
python tests/run_tests.py
```

The suite includes native library tests, historical compatibility targets, controller lifecycle/two-instance isolation, deterministic mode/sensor/display traces and standalone reuse examples. The historical targets under `tests/legacy` preserve regression assertions; they are excluded from production builds. Differential tests require the referenced historical Git commits to exist locally.

Run the integrated non-traffic reuse demonstration:

```sh
python examples/environment_monitor/run.py --cc gcc
```

The host example reuses SoftwareTimer, Scheduler, Button, FSM, DHT20 and LCD1602 through native APIs. One caller-owned Monitor contains its component contexts and fake board. A scripted clock, active-low input and I2C frames exercise Monitoring -> Paused -> Error -> Recovered, including CRC/status rejection and bounded LCD refresh. It includes no TrafficController, legacy adapters, STM32 HAL/CMSIS, UART or dynamic allocation. Its executable stays under ignored `build/examples/environment_monitor`; host success is not physical sensor/display evidence.

## Reusable component inventory

The portable C99 libraries use explicit instance pointers and caller-owned storage. Public headers contain the complete API contracts; context fields are exposed for allocation/inspection and are private by convention.

| Component | Public API | Ownership and behavior |
|---|---|---|
| SoftwareTimer | [sw_timer.h](Libraries/SoftwareTimer/Inc/sw_timer.h) | Independent one-shot contexts; caller-provided millisecond timestamps; restart/stop/remaining and expiry consumed once; zero duration expires immediately. |
| Scheduler | [reusable_scheduler.h](Libraries/Scheduler/Inc/reusable_scheduler.h) | Caller-owned Scheduler/task array, native context callbacks and injected critical hooks; delta-list scheduling with constant-work tick ISR. |
| Button / DigitalInput | [reusable_button.h](Libraries/Button/Inc/reusable_button.h), [digital_input.h](Libraries/DigitalInput/Inc/digital_input.h) | Independent debounce/press/hold/repeat/block state; electrical reads supplied by callbacks; timings depend on poll cadence. |
| FSM | [reusable_fsm.h](Libraries/FSM/Inc/reusable_fsm.h) | Instance current descriptor/context, immutable shared descriptors, explicit Init/Update/Transition/Reenter; guards reject recursive Update and nested entry/exit transitions. |
| DeviceIO | [device_io.h](Libraries/DeviceIO/Inc/device_io.h) | Synchronous I2CBus, Clock, initialization-only DelayProvider and TrafficPairOutput interfaces; no STM32 types. |
| DHT20 | [reusable_dht20.h](Libraries/DHT20/Inc/reusable_dht20.h) | Protocol/status/CRC/conversion/pending/measurement state per instance; no Scheduler, traffic or logging dependency. |
| LCD1602 | [reusable_lcd1602.h](Libraries/LCD1602/Inc/reusable_lcd1602.h) | Fixed 2x16 expander encoding, initialization, desired/confirmed buffers, fair incremental service, cache invalidation and retry backoff per instance. |
| TrafficPair | [traffic_pair.h](Libraries/TrafficPair/Inc/traffic_pair.h) | Logical road codes and invalid/double-green all-red policy; injected complete-pair output without physical feedback. |

Interfaces are copied by value but borrow their context pointers. Referenced contexts/configuration must outlive every callback and registration using them. Shared buses require caller serialization; there is no general thread/RTOS safety. An active SoftwareTimer update gap must be less than one uint32 millisecond revolution; LCD retry comparisons require gaps below the uint32 half-range. Use the time domain/interval limits documented in each header.

For DHT20: Configure -> Initialize -> Trigger -> caller waits more than 80 ms -> Fetch -> Latest. The driver cannot detect an early fetch. Two consecutive measurement failures invalidate the retained numeric data; a good frame restores validity. Multiple fixed-address physical sensors require separate buses or multiplexing. For LCD: Configure -> Initialize -> SetRow/SetCharacter -> repeatedly Service; direct Clear/Cursor/WriteString invalidate confirmation cache while retaining desired content. Partial transfers or power loss can require explicit panel reinitialization.

## Application composition and lifecycle

[TrafficController](Application/Inc/traffic_controller.h) is the application-specific composition of the libraries. Each instance owns active timing, mode coordination, Automatic/Manual phases, tuning drafts/edit/recovery candidates, Night state, five timers, four buttons, sensor/display/output contexts and presentation state. Six shared immutable top-level descriptors are the sole mode authority; internal phases/substates remain enum state machines. The presenter owns traffic/environment text and Error Wait display priority.

```mermaid
flowchart TD
    Main[main: board and runtime composition] --> Board[STM32 adapters]
    Main --> Runtime[Scheduler and caller-owned slots]
    Main --> Controller[TrafficController instance]
    TIM2[TIM2 IRQ: 10ms] --> Runtime
    Runtime -->|native callbacks with context| Controller
    Controller --> Modes[Mode handlers and presenter]
    Controller --> Libraries[Native component instances]
    Libraries --> Interfaces[Clock / I2CBus / DigitalInput / paired output]
    Interfaces -. implementation .-> Board
    Monitor[Independent environment monitor] --> Libraries
```

Main constructs explicit I2C1/input/GPIOB adapter contexts, configures the Scheduler with PRIMASK hooks, wires dependencies and calls TrafficController_Init/Start before starting TIM2. Each application Update samples timers, samples buttons, runs mode policy, updates allowed presentation and services one LCD character. The sensor callback schedule is trigger5/400 ticks and fetch10/0; main owns heartbeat0/50, while controller app runs0/1. No global current-controller pointer or service locator exists. Generic libraries do not depend on application policy or UART logging. The existing uart_log remains application diagnostics; no Logger/ByteSink abstraction is included.

| Operation | Contract |
|---|---|
| Init | Start from TRAFFIC_CONTROLLER_INITIALIZER with valid dependencies and quiescent scheduling. Validate config before mutation/I/O; initialize the FSM once. Repeated/recursive Init is rejected. Sensor/display communication failure is recorded without unnecessarily stopping traffic. |
| Start | Register app/trigger transactionally; roll back partial registration on failure. Reassert current mode/phase/blink output without entry or timer/draft reset. |
| Update | Drive one application invocation; recursive Update or prohibited transition reentry latches fault/all-red. Manual driving without Start is supported at the documented cadence. |
| Stop | Cancel owned tasks and pending sensor fetch, command all-red. Start/Stop require a quiescent foreground boundary outside operations/callbacks/dispatch; otherwise return TC_BUSY without applying the operation. Stop does not pause elapsed phase time. |
| GetMode / GetTiming | Read-only descriptor-derived mode and borrowed active timing view. |
| Transition | Validate destination/reason; explicitly distinguish fresh tuning session, next step, recovery, Saved and reentry. The generic engine never automatically runs destination Update. |

Do not copy/move a configured controller or destroy its storage/dependencies while callbacks are executing or tasks remain registered. Stop is available after a latched fault at a quiescent boundary; reconstruct only after tasks/ISR/callbacks are quiescent. The portable core reports statuses instead of depending on a non-returning Error_Handler; main applies the platform fatal all-red policy.

## Board artifacts and verification status

Build inputs and exact compiler/linker argument vectors are written to `build/firmware/commands.json`. Check managed Debug/Release source/include roots and target architecture/storage evidence with:

```sh
python tools/audit_production.py --cc "<toolchain>/arm-none-eabi-gcc.exe"
python tools/prepare_board_firmware.py --cc "<toolchain>/arm-none-eabi-gcc.exe" --framework-ref HEAD --stable-ref origin/main --verify-repeat
```

The preparation tool archives immutable revisions into separate ignored directories without switching the active working tree. It fully compiles framework/fallback snapshots with the same recipe and commit-derived source epochs, then compares repeated ELF/BIN SHA-256 values. `build/board-test/manifest.json` records exact revisions, paths, checksums, compiler, sizes and warnings. Existing manifests describe their recorded revisions, not later source changes. Debug paths can affect ELF identity on a different machine; verify rather than assume matching artifacts. Keep ELF/BIN/map/log/commands generated artifacts out of Git.

Physical acceptance must identify the exact flashed revision/checksum. Use the frozen ELF in STM32CubeIDE/ST-LINK SWD and verify programming; a raw BIN uses address 0x08000000 from the linker script. Confirm the actual board label and peripheral power/pull-up compatibility, common ground and preserved pin mapping before power-up. Power down before rewiring or disconnect/reconnect unless the hardware explicitly supports safe hot-plug. UART is optional: ordinary checks use visible LEDs/LCD, read-only debugger state and optional timing instruments.

Useful debugger owners are traffic_controller.initialized/started/faulted, timing, automatic, manual, tuning, night, buttons, timers, sensor, display, traffic and runtime_scheduler. The authoritative traffic_controller.mode_fsm.current points to mode_states[0..5] in traffic_modes.c (Auto, Manual, Red, Amber, Green, Night). Prefer address comparison/read-only inspection; do not introduce a writable duplicate mode or edit internal state. Breakpoint-paused execution is not timing evidence.

At the board, record startup/output safety, all four Auto phases/default timing, all six modes, inherited Manual phase, debounce/hold/suppression, tuning confirmation/discard/validity, Error Wait/manual recovery/auto-fix/rollback, Night/Warning, sensor/display ownership, safe fault recovery and extended operation. Record actual observations, PASS/FAIL/BLOCKED/PENDING, evidence and retests; visual observation alone does not prove electrical atomicity or precise timing. Do not attribute an older image's hardware pass to a new commit. Runtime stack peaks, bus-fault latency and reconnect behavior require physical verification; compiler stack estimates/static SRAM reservation do not establish them.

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
