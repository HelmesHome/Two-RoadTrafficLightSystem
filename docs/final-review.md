# Final implementation review — 2026-11-30

## Executive summary

Applied focused hardening to the existing six-mode design. Kept teammate FSM structure, Manual implementation, tuning drafts/correction policy, Night feature, pin mapping, clock, button assignments, HAL drivers and public interfaces wherever practical. No commits, merges, pushes or submission tags were created. Existing local `.settings/language.settings.xml` and `Debug/` changes were left untouched. Isolated verification artifacts live under ignored `build/`.

Host regression and an isolated STM32 ARM compile/link pass. Physical validation is still required; this is not a claim of measured board safety or hard real-time behavior. Detailed requirement mapping and individual test outcomes are in [verification.md](verification.md), diagrams in [fsm.md](fsm.md), and operation/build instructions in [README](../README.md).

## Confirmed defects and corrections

| Priority | Confirmed problem | Implemented correction |
|---|---|---|
| P0 | Separate GPIO writes could create intermediate decoded green; invalid pair fell back OFF | Complete two-road set/reset masks through one GPIOB BSRR write, invalid/conflicting green requests all-red; intentional blink OFF retained |
| P0 | Startup latched traffic outputs OFF and essential task failures were ignored | Preload all-red before output init; check application registration and timer start; fatal handler maintains all-red when GPIOB clock exists |
| P0 | Ready head prevented later deadlines from advancing during stalled dispatch | ISR increments volatile elapsed tick clock; main consumes elapsed time through delta list under existing PRIMASK scheme |
| P0 | Periodic reinsertion after callback drifted and could silently lose its slot | Reinsert before callback on original release grid, retain ID, coalesce missed releases; reserved slot and fatal handling for invariant failure |
| P0 | Startup and DHT fetch task registration return values unchecked | Check every call; log optional failures, mark failed fetch as sensor error, permit subsequent retry |
| P1 | Auto restarted a one-second timer on each poll and lost elapsed seconds | Derive both countdowns from phase elapsed time; preserve sub-tick jitter; rebase on >=10 ms lateness; at most one transition per run |
| P1 | Shared timer poll timestamp could charge time from before a timer was set | Per-timer sample timestamp initialized at timer_set_ms; wrap-safe elapsed subtraction |
| P1 | Error UI always showed FIX even for impossible correction | Add recovery-aware LCD API with FIX/REV; manual EDIT notice; retain SAVED/SET behavior |
| P1 | Held buttons could continue repeating in another tuning step; short-circuit OR could leave a hold flag pending | Clear/suppress until debounced release on step/mode entry; consume press and hold with non-short-circuit OR; preserve BTN1 priority |
| P1 | Correction candidates lacked a final full commit guard | Validate all ranges and equality at commit; timeout revalidates before correction, otherwise rolls back |
| P1 | Fetch could be scheduled twice or registration failure ignored; status checked only busy | Pending flag, failed-registration recovery, busy/calibration status check, previous measurement replaced only after CRC/status validation |
| P1 | Eight-tick fetch could wait only about 70?80 ms due to tick phase, leaving no margin against datasheet's >80 ms conversion wait | Fetch after 10 ticks (100 ms nominal), keep existing 4-second trigger interval |
| P1 | LCD could emit 34 transactions in one application iteration | Queue desired rows, one changed character per service (at most two transactions), alternate rows, cache and 500 ms backoff retained |
| P1 | HAL can wait 25 ms for initial I2C BUSY independent of supplied timeout | Precheck BUSY in runtime drivers; shorten ordinary LCD/DHT timeout arguments to 2/3 ms; document residual blocking |
| P2 | Warning submode left unused blink timer active | Stop it on Warning entry, restart ON when returning |

## Investigated and retained

- Scheduler successor-delay condition is correct with the original pre-increment count and capacity guard. No out-of-bounds defect found; retained.
- Deletion adds the removed delta to its successor, including head/middle/tail; retained and tested.
- Existing PRIMASK save/restore and callbacks outside critical sections were sound; retained, with new shared clock/list access declared volatile and accounting locked.
- Existing tuning edit/draft/active separation, BTN4 confirmation, BTN1 discard and manual-correction draft preservation were sound; retained.
- Early invalid-Amber policy was intentional; retained even when a different global correction policy could have fixed Red.
- Existing four-second DHT interval is slower than the datasheet recommendation and does not need shortening. CRC polynomial 0x31 / initial 0xFF and conversion equations retained.
- Manual phase inheritance, six-mode sequence, environment countdown guard and row retry concept already existed; retained.
- Existing JTAG disable and I2C1 remapping match PB3/PB4 outputs and PB8/PB9 I2C. No clock/pin changes required.
- Existing one-green-only tuning display is intentional. Both green LEDs are never enabled together.

## Modified files and reasons

| Files | Reason |
|---|---|
| `Core/Src/traffic_light.c` | Atomic pair driver and safe individual APIs |
| `Core/Src/scheduler.c`, `Core/Inc/scheduler.h` | Elapsed tick accounting, release timestamp, reserved periodic registration, ID wrap collision avoidance |
| `Core/Src/main.c`, `ChipProject.ioc` | Safe startup latch, registration/timer-start checks, LCD service, fatal output |
| `Core/Src/fsm_automatic.c` | Elapsed phase/countdown accounting |
| `Core/Src/software_timer.c` | Correct timer origin at set time |
| `Core/Src/button.c`, `Core/Src/global.c` | Held-event suppression and mode timer cleanup |
| `Core/Src/fsm_tuning.c` | Guarded commits, candidate revalidation, correct recovery text, event consumption |
| `Core/Src/fsm_night.c` | Stop unused blink timer in Warning |
| `Core/Src/dht20.c` | Fetch overlap/failure handling, status checks, timing margin, bounded ordinary I2C wait |
| `Core/Src/lcd.c`, `Core/Inc/lcd.h` | Incremental cached service, recovery/manual messages, BUSY check and timeout |
| `tests/test_system.c`, `tests/mocks/stm32f1xx_hal.h`, `tests/run_tests.py` | Reproducible production-code host regression with mocked hardware |
| `tools/build_firmware.py`, `.gitignore` | Full isolated build, preserve local generated outputs |
| `README.md`, `docs/verification.md`, `docs/fsm.md`, `docs/final-review.md` | Final operation guide, traceability, diagrams and findings |

`fsm_manual.c`, UART logger, vendor HAL and MCU initialization clock/pin selections were not rewritten. The original traffic driver header/API remains compatible; LCD adds APIs while retaining the existing error API as a wrapper. Scheduler exposes the same functions; the internal task struct adds a release timestamp and the shared array is volatile. Normal scheduler units remain 10 ms ticks.

## Build and test evidence

ARM GCC 9.3.1 from STM32CubeIDE 1.7.0 compiled **34 translation units** and linked the STM32F103RB ELF/BIN successfully. Final size: text **43316**, data **584**, bss **2272** bytes. FLASH text+data is 43900 bytes; static RAM data+bss is 2856 bytes, excluding dynamic stack/heap use. Existing linker heap/stack reservations remain. The build retains the original float printf link option.

With stronger `-Wextra`, the only warnings are existing unused parameters in generated `syscalls.c`. No warning from changed application modules. Full log: `build/firmware/build.log`. This was an isolated toolchain build, not execution of the CubeIDE GUI build or a board flash.

Host command: `python tests/run_tests.py`. Actual results: all SCH-01..12, TL-01..05, FSM-01..17 and PER-01..07 assertion groups pass, with TL-06 and part of PER-07 covered statically. Scheduler includes 10,000 deterministic operation rounds, tick wrap, delayed dispatch and callback-time grid checks. Default Auto cycle simulation is 10000 ms. With a green dispatch at 3050 ms, amber lasts until 5050 ms. A jump to 50000 ms advances only one phase. Full per-case details and evidence levels are in verification.md.

## Updated FSM behavior and report changes

The global mode sequence remains Auto → Manual → Red → Amber → Green → Night/Warning → Auto. Confirmation stays in the tuning mode; it does not advance the mode. Error Wait remains all-red. BTN1 returns to Red with confirmed drafts, correction timeout saves at the original step, impossible timeout restores active drafts at Red. Night/Warning entry and return behavior are unchanged except explicit blink timer stop.

Update the academic report to distinguish O(1) **ISR update** from bounded main-list operations; describe periodic missed-release coalescing and pre-callback reinsertion; show phase elapsed accounting and deliberate cycle extension on stalls; add atomic pair BSRR masks and early all-red startup; document three configuration layers and FIX/REV/EDIT messages; describe one-character LCD service and remaining blocking HAL/UART; include mode 6 and the new FSM diagrams. Label simulation results as host results, not hardware timing measurements.

## Remaining blockers and priorities

| Priority | Remaining work | Submission implication |
|---|---|---|
| P0 | Execute physical startup and every transition with a scope/logic analyzer; confirm actual AB decoder and no simultaneous green | Required before claiming hardware safety or final submission readiness |
| P0 | Build/flash the final source in CubeIDE on the target board; verify TIM2 tick and no missing FSM/timer modules in generated build | Isolated build passes; target integration/demo still needs sign-off |
| P1 | Measure Auto/amber/blink accuracy, application worst latency, all button/tuning/Night scenarios on hardware | Required demo evidence; cooperative deadlines are not guaranteed |
| P1 | Exercise physical DHT/LCD unplug/replug and stuck SDA/SCL; assess shortened timeout margin | Mock recovery passes; no electrical bus recovery or automatic LCD power-cycle init is implemented |
| P2 | Optional later interrupt/DMA UART and I2C, electrical bus recovery, elapsed-time button repeat, remove unused printf-float link option | Outside focused hardening; current blocking limits documented |
| P2 | Optional cleanup of generated syscalls unused-parameter warnings | Retained to avoid unrelated teammate/generated edits |

No remaining confirmed P0 software defect was observed in this review's coverage. The P0 hardware/integration checks above remain open. Before merging, review the source diff separately from the pre-existing local IDE/Debug changes; do not include unrelated generated artifacts in a focused source change. No merge or final tag has been performed.
