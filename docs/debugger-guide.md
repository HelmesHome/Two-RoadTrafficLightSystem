# STM32CubeIDE board-test debug guide

Use the exact framework ELF and commit/checksums recorded in [hardware-test-plan.md](hardware-test-plan.md) and ignored `build/board-test/manifest.json`. The planned board session is **December 2, 2026**, for the STM32F103RB target (repository XNUCLEO-F103RB; confirm the physical board label against the configured NUCLEO-F103RB target at the bench). This guide is preparation, not a record of a debug session performed here. UART logging is optional and not an acceptance dependency.

## Load the frozen candidate

1. Power down, confirm the connection table and logic voltage/pull-ups in the test plan, then connect the ST-LINK USB/SWD interface. Do not attach a second conflicting power source.
2. Import the project if necessary. In the existing STM32 C/C++ debug launch configuration select the **frozen candidate ELF**, not an automatically rebuilt Debug ELF. Disable automatic rebuilding for this frozen-artifact launch, or verify that it has not replaced the selected file. Keep SWD selected; JTAG pins PB3/PB4 are traffic outputs.
3. Verify the selected file SHA-256 before programming (`Get-FileHash -Algorithm SHA256 -LiteralPath '<ELF path>'` in PowerShell). Confirm the debugger/download output identifies that exact ELF and a successful verify. Record the path/checksum in the test record.
4. Preserve source lookup for `build/board-test/sources/framework/<RC commit>`: that archived source tree matches the ELF debug paths. Workspace documentation may have later commits; do not substitute a different firmware build.
5. Reset and run freely for normal visible/measurement tests. For functional inspection, pause once or place a breakpoint in main after initialization/before dispatch. Do not leave repeated breakpoints active during timing measurements.

The GNU Arm 9.3.1 build includes -g3 -O0. No debugger-only writable mode variable, logging sink or runtime instrumentation was added. If the local launch configuration needs a probe serial number/path selection, record it locally without changing board mappings or the frozen artifact.

## Expressions using actual production owners

| Expression | Expected interpretation after startup |
|---|---|
| `traffic_controller.initialized`, `.started`, `.faulted` | true, true, false |
| `traffic_controller.updating` | false at a quiescent main boundary; true inside a controller operation |
| `traffic_controller.timing` | Active red/green/amber = 5/3/2 after reset; commits only after valid full confirmation/correction |
| `traffic_controller.mode_fsm.current` | Authoritative immutable descriptor pointer; no writable numeric mode exists |
| `traffic_controller.mode_fsm.context` | Address of traffic_controller |
| `traffic_controller.mode_fsm.updating`, `.transitioning` | false at a quiescent boundary; guards active during lifecycle callbacks |
| `traffic_controller.change` | Transition reason and source; coordination metadata, not a second current mode |
| `traffic_controller.automatic` | state, count1/count2, started_ms; phases 1 RG, 2 RA, 3 GR, 4 AR |
| `traffic_controller.manual` | state 1..4, inherited on entry and advanced only by BTN2 press |
| `traffic_controller.tuning` | substate 0 Edit / 1 Error Wait / 2 Saved; draft_red/green/amber versus edit_val; pending_* candidate and err_* metadata |
| `traffic_controller.night` | submode 0 blinking Amber / 1 Warning; blink_on selects Amber/Off in blinking mode |
| `traffic_controller.buttons[0..3]` | Instance state/config, events, blocked and held_samples; indices BTN1..BTN4 |
| `traffic_controller.timers[0..4]` | Auto compatibility slot, tuning blink, Error Wait, Saved, Night blink; remaining_ms/sampled_ms/active/expired |
| `traffic_controller.sensor` | pending/startup_status and measurement.Temperature/Humidity/valid/error_count; last values retained on failure |
| `traffic_controller.display` | desired/confirmed rows, confirmed_mask, next_row, backoff/backoff_until_ms; updates are incremental |
| `traffic_controller.traffic` | Commanded road1/road2: 0 Off / 1 Amber / 2 Green / 3 Red; not physical feedback |
| `traffic_controller.app_task`, `.trigger_task`, `.fetch_task` | Native IDs local to runtime; fetch is normally zero except while the one-shot is pending |
| `traffic_controller.sensor_init_result`, `.display_init_result` | Recoverable startup transaction status; inspect enum values in source |
| `runtime_scheduler` | tasks/count/ticks/accounted_ticks/overflow_count/dispatching; capacity 10, callbacks are native context functions |
| `runtime_scheduler.tasks[0..count-1]` | Delta delays, period/deadline/id/ready, callback and context; do not edit list internals |

Inspect `mode_states` while in `Application/Src/traffic_modes.c` (for example a functional breakpoint in tc_modes_run). Match the pointer to `&mode_states[0]` through `[5]`: **1 Automatic, 2 Manual, 3 Tune Red, 4 Tune Amber, 5 Tune Green, 6 Night/Warning**. The six descriptors are shared const Flash storage. If symbol scope is ambiguous, select the traffic_modes.c frame/source or locate mode_states in the symbol browser. Pointer equality is sufficient; avoid automatic function calls in watch expressions. A pointer not matching any descriptor is invalid and triggers the documented fail-safe recovery on Update.

Event bits are PRESS=1, RELEASE=2, HOLD=4, REPEAT=8. Event consumption is destructive; observing a zero mask after an action is normal. BlockUntilRelease suppresses actions until a stable released sample. Initial hold requires 101 eligible polls after press, then repeats every 51; debugger pauses stretch physical timing.

## Functional versus real-time evidence

Pause inspection can establish ownership/configuration, draft retention, error flags, cached text and commanded output. It cannot establish actual Green/Amber/Night duration, debounce time, TIM2 period, I2C latency or electrical atomicity. CPU halt and debug timer-freeze settings disturb elapsed execution and interrupt delivery. After breakpoint experiments, reset/run freely and use a stopwatch for coarse observations or a logic analyzer/oscilloscope for measured evidence. Never label a breakpoint-paused trace a real-time pass.

GPIOB ODR shows output latch bits PB3/PB5 (road1 A/B) and PB4/PB10 (road2 A/B), not the external traffic module's optical/electrical behavior. BSRR is a command register, not a saved output readback. Use the device register view and optional probes for electrical tests. Visual absence of double-green is not proof of sub-millisecond safety or startup waveforms.

Start/Stop are administrative APIs, not mode buttons: M7 restricts them to a quiescent foreground boundary outside all callbacks/dispatch; busy calls return TC_BUSY without applying Stop. Stop cancels owned tasks/fetch, does not pause phase time, and restart reasserts current mode output without entry/reset. Prefer read-only debugger inspection; do not write controller fields or manufacture mode changes to satisfy a physical test. Any deliberate fault injection must have its method/evidence recorded, followed by reset/retest of the frozen artifact.
