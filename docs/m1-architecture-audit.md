# M1 architecture audit and migration plan

Audit date: 2026-12-01. Scope: all application `.c`/`.h` modules in `Core`, generated integration files, host tests and firmware build inputs. Only Software Timer and its build/tests/docs are changed in M1. Findings below distinguish reusable mechanics from intentional traffic-controller policy; they are not requests to rewrite those policies now.

## Baseline and boundaries

[PR #1](https://github.com/HelmesHome/Two-RoadTrafficLightSystem/pull/1) was verified through the connected GitHub read API as merged. Its final head is `d5856ccf0ad65b2aa4fd61d0bf8983e5192a2d26`, merged as `3b399b50b12c94b30385a0a893f5ee0b2b0a9ef6`. Local `origin/main` initially pointed to older `938ed82`; it was fetched before work. The requested branch `refactor/reusable-embedded-framework` was created from the merge commit, leaving local `main` untouched. The working tree was initially clean. Both final PR head and merge commit have tree `2b687561e5c246bda15f094b8da0b31da27b3d05`; baseline tests/build ran against that identical stable tree before any architectural source edits. Test/build details are in [m1-verification.md](m1-verification.md).

## State and dependency inventory

| Component / public header | Mutable state and singleton ownership | Dependencies / reuse constraints |
|---|---|---|
| `main.c`, `main.h` | `hi2c1`, `htim2`, `huart2`; one board, startup sequence and task wiring | HAL/CMSIS, every application service; pin macros, fatal handler, TIM2 callback, heartbeat GPIO. Composition root belongs to board/application, not generic libraries. |
| `scheduler.c/h` | Public volatile `SCH_tasks_G[10]`; count, next ID, ticks, accounted ticks, overflow count | Header includes `main.h`; implementation uses CMSIS PRIMASK and `Error_Handler`. Fixed singleton callbacks `void(void)` have no caller context. Delta algorithm is reusable; locking, error policy and static registry require separation in M2. Algorithm untouched in M1. |
| `software_timer.c/h` before M1 | Five private contexts in a module-global pool, fixed traffic IDs | Header included `main.h`; Start/poll read HAL tick. Reusable elapsed-time mechanics mixed with app ID allocation and clock acquisition. |
| Software Timer after M1 | Caller-owned `SoftwareTimer` contexts; no library global state. Legacy pool stays in adapter | `sw_timer.h/c` uses only C standard headers. Adapter acquires HAL tick and delegates. Legacy header now needs only `<stdint.h>`. |
| `button.c/h` | Four debounced levels, three sample buffers, press/hold flags, counters, release suppression | GPIO reads via hard-coded index→board-pin switch; `main.h` transitively in API. Generic debounce/repeat mechanics mixed with board mapping and fixed four-input storage. Sampling-based timing is intentional baseline behavior. |
| `traffic_light.c/h` | Two cached AB road codes | Header is HAL-free but singleton APIs implicitly target fixed GPIOB pins. Implementation includes `main.h`, BSRR. Atomic two-road/no-double-green policy is traffic-specific and must survive any later transport abstraction. |
| `global.c/h` | Shared `system_mode`, `red_duration`, `amber_duration`, `green_duration` | `main.h`, buttons, all FSMs, timers, display, traffic outputs and logging. Application orchestration and timing policy; should remain an application service, not a generic library. |
| `fsm_automatic.c/h` | Phase, both countdowns, phase-start timestamp | Reads/writes shared durations, direct `HAL_GetTick()`, legacy timer stop, traffic driver, LCD. Public header has no HAL type but implementation receives HAL through `global.h`. Amber protection is application safety policy. |
| `fsm_manual.c/h` | Inherited/current manual phase | Button, shared globals header, LCD, traffic driver, UART logger. Application-specific; public header is HAL-free. |
| `fsm_tuning.c/h` | Substate, confirmed R/A/G drafts, live edit, LED toggle, error-return mode, correction flag/reason, pending candidate | Shared config, button events, timer IDs, Night entry, traffic driver, LCD, UART, formatting. Header includes `main.h`. Three-level editing and correction/rollback are application policy. |
| `fsm_night.c/h` | Night/Warning submode and blink ON/OFF | Buttons, timers, traffic driver, display, logging; header includes `main.h`. Mode 6 policy is application-specific. |
| `dht20.c/h` | Public `DHT20_Data` measurement/validity/error count; private pending-fetch latch | `main.h`, external `hi2c1`, blocking I2C, HAL tick delays at init, Scheduler for fetch, UART logging. Public task entry points are tied to the application's scheduling pattern. CRC/conversion/measurement state are reusable; scheduling/logging should be injected later. |
| `lcd.c/h` | Desired/confirmed rows, row cursor, manual notice/deadline, retry flag/deadline | External `hi2c1`, HAL transmit/BUSY/tick/delays, `DHT20_Data`, formatting. Driver contains traffic mode names, tuning FIX/REV/EDIT/SAVED messages and environment formatting. These UI policies should later move to an AppDisplay layer, with reusable transport/panel/cache beneath. Public header includes `main.h`. |
| `uart_log.c/h` | No mutable persistent module buffer; local formatting buffer per call; implicit shared USART2 | External `huart2`, blocking HAL transmit, variadic formatting. No instance/transport/error policy injection; public header includes `main.h`. |
| `stm32f1xx_it.c/h` | No independent app context; references global `htim2` | SysTick→HAL tick, TIM2→HAL handler→main callback→scheduler update, EXTI→HAL. Fault handlers and IRQ entry points remain board glue. |
| `stm32f1xx_hal_msp.c`, `stm32f1xx_hal_conf.h` | Peripheral resource configuration, global HAL runtime state in vendor code | HAL/CMSIS, RCC, NVIC, JTAG disable, I2C remap. Platform-specific; preserve mapping and generated USER CODE boundaries. |
| `system_stm32f1xx.c` | Mutable `SystemCoreClock`; const prescaler tables | CMSIS/system initialization. Not a framework component. |
| `sysmem.c`, `syscalls.c` | `_sbrk` heap-end pointer; C runtime environment/stubs and external weak IO hooks | Linker symbols/newlib/system calls; runtime support. M1 adds no allocation even though the existing toolchain includes heap support. |

All FSM modules already avoid direct GPIO/I2C operations; direct HAL **time** access in Automatic is a separate remaining dependency. Most ostensibly hardware-neutral headers include `main.h` simply for integer types and thereby expose STM32 headers transitively. This should be removed only as each component is migrated, not by a broad header cleanup in M1.

## Shared variables and coupling

- `global.h` exports mode and active duration globals. Automatic validates them, tuning commits them, and global mode routing/logging reads them. Session drafts remain private to tuning.
- `DHT20_Data` is shared from sensor to LCD formatting; there is no explicit immutable environment-view input.
- I2C1 is shared by sensor and LCD through external `hi2c1`; cooperative dispatch currently serializes access. USART2 is implicit in the logger. `htim2` is shared with interrupt glue.
- Scheduler's public task array exposes mutable implementation representation. Existing host regression includes real `.c` files to inspect some private state. Preserve that suite, but new libraries should gain independently linked tests through public APIs (as M1 does).
- Fixed global timer IDs, fixed button indexes, direct Night entry from tuning, display calls from FSMs, and fatal handling from Scheduler couple otherwise modular files to one application.

## Dependency map (after M1)

Arrows mean calls/reads/dependencies, not ownership transfer.

```mermaid
flowchart TD
    Main[main: board composition + scheduled app] --> Scheduler[Scheduler singleton]
    IRQ[TIM2 IRQ + HAL callback] --> Scheduler
    Main --> Buttons[Button singleton]
    Main --> Global[Global mode routing]
    Main --> Adapter[Legacy timer-ID adapter]
    Global --> FSMs[Auto / Manual / Tuning / Night]
    FSMs --> Config[Shared mode and active timings]
    FSMs --> Buttons
    FSMs --> Traffic[Atomic traffic driver]
    FSMs --> LCD[LCD transport + application display]
    FSMs --> Logger[UART logger]
    FSMs --> Adapter
    Auto[Auto phase clock] --> HAL[STM32 HAL / CMSIS / board pins]
    Adapter --> HAL
    Adapter --> Timer[SoftwareTimer instances: standard C only]
    Main --> Sensor[DHT20 measurement + trigger/fetch tasks]
    Sensor --> Scheduler
    Sensor --> Logger
    LCD --> Data[DHT20_Data singleton]
    Sensor --> Data
    Sensor --> HAL
    LCD --> HAL
    Buttons --> HAL
    Traffic --> HAL
    Logger --> HAL
    Scheduler --> HAL
```

The Auto node denotes the time access inside the Auto member of FSMs. The reusable timer has no outgoing platform or application dependency.

## Migration sequence and M2 readiness

| Milestone | Suggested component boundary | Compatibility and acceptance gate |
|---|---|---|
| M1 (implemented) | One `SoftwareTimer` object per timer; injected milliseconds; app adapter owns legacy IDs | Standalone C99 tests + adapter tests + unchanged system regression + complete ARM build; identical settings memory comparison |
| M2 | `Scheduler` context with caller-owned fixed task storage, explicit self and callback user data; small platform enter/exit-critical hooks retaining previous mask; application error reporting outside portable algorithm | Preserve delta-list ordering, IDs, release coalescing, slot reservation and strictly O(1) ISR tick. Keep legacy SCH API adapter/TIM2 wiring initially. Independent scheduler tests plus existing suite and ARM/memory comparison. No algorithm change in M1. |
| M3 | Per-button debounce/repeat context with input-read injection; board owns pin configuration and array | Preserve four assignments, event priorities, release suppression and baseline hold timing until explicitly changing behavior |
| Later drivers | DHT20 measurement object with transport and clock inputs; caller owns scheduling. LCD transport/panel/cache object separate from AppDisplay. Logger gets transport context | Preserve CRC, conversion, failure/backoff/cache behavior and bounded update work; demonstrate two instances without shared measurement/display buffers |
| Later controller | Traffic controller context owns config/drafts/mode state; dependencies supplied through services; retain board-specific atomic paired output adapter | Preserve all six modes, timing validity, all-red recovery and no-double-green invariant; do not move traffic policy into generic libraries |

**M2 can start from the M1 software evidence.** Before implementation, agree on context/callback/critical-section API contracts and retain the baseline scheduler as the behavioral oracle. No M2 source work was performed here. Hardware evidence is still absent: no flash, scope timing, physical peripheral reconnection or measured worst-case latency was claimed. Existing blocking HAL/UART and board safety verification requirements remain unchanged.

## CubeIDE and generated files

`.cproject` is the managed build source of truth: both Debug and Release now include `../Libraries/SoftwareTimer/Inc` and source root `Libraries/SoftwareTimer/Src`. The example directory is intentionally outside the source roots, avoiding a second `main()`. `Core` and `Drivers` roots, MCU defines, clock/pin selections, linker script and optimization settings are retained. Refresh/clean-build in CubeIDE after checkout so managed makefiles are regenerated; do not edit/commit `Debug/` or `Release/` makefiles/objects. The independent script explicitly includes the new library source rather than relying on stale makefiles.

`ChipProject.ioc`, `.project`, startup assembly, linker script, generated HAL/MSP/IRQ/runtime files and `.settings` are unmodified by M1. CubeMX regeneration may rewrite build settings: retain/recheck the custom include and source entries after regeneration. CubeIDE GUI build/flash was not performed; configuration entries were XML-checked and the independent complete ARM build passed.

## Subsequent M4 architecture boundary

The historical inventory above describes M1. Top-level mode coordination now composes six immutable descriptors with the portable FSM engine; numeric mode reads derive from its current descriptor. Mode transition reasons own fresh-session, step, retry, rollback, correction and reentry behavior. Existing phase/substate enums, active timing globals, tuning drafts and peripheral contexts remain application-owned; full controller-context migration is still deferred to M6. See the [current FSM structure/sequence diagrams and policy](../Libraries/FSM/README.md) and [M4 evidence](m4-verification.md); M1–M3 implementations are preserved.
