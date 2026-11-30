# Verification record — 2026-11-30

Evidence levels: **H** = production C run on host with mocked HAL; **S** = source assertion/review; **B** = ARM compilation/link; **P** = physical hardware pending. Test IDs describe assertion groups, not independent hardware runs.

## Commands and actual results

- `python tests/run_tests.py`: PASS, SCH-01..12, TL-01..05, FSM-01..17, PER-01..07 as qualified below. Host compilation uses `-Wall -Wextra -Werror` (test formatting warning suppressed). Scheduler repeats 10,000 deterministic operation rounds; this is not exhaustive formal verification.
- `python tools/build_firmware.py --cc <STM32 GCC path>`: PASS, 34 translation units, GNU Arm GCC 9.3.1 (STM32CubeIDE 1.7.0). Full log and ELF/BIN/MAP are in ignored `build/firmware/`.
- ARM build uses `-Wall -Wextra`; 21 unused-parameter warnings are confined to the existing generated `Core/Src/syscalls.c`. No warnings from modified application modules. Vendor/generated files were retained.
- No board was flashed or physically exercised in this review. Actual electrical behavior, real elapsed times and bus recovery remain **P**.

## Requirement traceability

| Requirement | Implementation / evidence | Status |
|---|---|---|
| 10 ms tick, strictly O(1) update | TIM2 64 MHz / 8000 / 80; ISR increments tick only | S+B; physical period P |
| Delta list, periodic and one-shot, bounded capacity | scheduler elapsed accounting, reserved periodic slot, PRIMASK | H+B |
| Atomic pair outputs, no double green | one BSRR write, disjoint masks, pair/individual guards | H+S+B; pin skew P |
| Safe startup and fatal registration failure | all-red latch before output init; fatal handler all-red | S+B; reset waveform P |
| No GPIO/I2C in FSM, scheduled application | source assertions, main task registration | S+B |
| No runtime HAL_Delay | normal call paths reviewed; delays only in peripheral init/raw clear | S+B |
| Valid active timing, drafts preserved | commit validation, correction, rollback and editing tests | H+B |
| Accurate default Auto cycle, safe delayed dispatch | elapsed phase accounting, one transition per run | H+B; physical accuracy P |
| All six modes and button mapping | production FSM/button regression | H+B; switch bounce P |
| DHT20 failures, overlap and registration | CRC/status/validity and task injection tests | H+B; reconnect P |
| LCD backoff, caching and recovery messages | bounded service and desired/confirmed character caches | H+S+B; panel appearance P |
| README and exact FSM diagrams | README, docs/fsm.md, final-review.md | S |

## Scheduler cases

All expected outcomes below were observed (**H**).

| ID | Action and expected result |
|---|---|
| SCH-01 | Insert empty: task stored with requested delay/ID |
| SCH-02 | Insert tail/head/middle: deadlines 3/6/9 retain deltas 3/3/3 |
| SCH-03 | Equal deadlines: all three execute exactly once |
| SCH-04 | Delete head/middle/tail: surviving deadlines remain 3/6/9 |
| SCH-05 | Dispatch one-shot twice: callback count stays one |
| SCH-06 | Period 3: delayed run at tick 8 then next at 9; callback consuming 2 ticks with period 5 stays on ticks 0/5 |
| SCH-07 | Fill 10 entries: 11th returns NO_TASK_ID, overflow counter increments |
| SCH-08 | Delay zero: ready on first dispatch without a timer tick |
| SCH-09 | Hold dispatch until tick 9: all due one-shots execute; missed periodic releases coalesce |
| SCH-10 | Stable periodic ID, preserved relative deadlines, tick-counter wrap |
| SCH-11 | Null callback, excessive delay, invalid deletion rejected; reserved periodic slot survives callback filling array |
| SCH-12 | 10,000 add/tick/delete/dispatch rounds keep counts/deadlines valid; full array stays bounded; PRIMASK restores masked state; callbacks observe interrupts enabled in normal dispatch |

The successor condition `(insertIndex + 1) <= SCH_count` uses the **old** count after shifting. For middle/head insertion the successor is at most old count, which is below capacity because a full list is rejected first. For tail insertion the condition is false. It was retained; no out-of-bounds defect was found there.

## Traffic cases

| ID | Expected / actual result | Level |
|---|---|---|
| TL-01 | All nine defined pair codes match AB mapping; observed | H |
| TL-02 | Set/reset masks disjoint, union exactly four output bits; observed. One BSRR write site | H+S |
| TL-03 | Every pair safe; conflicting individual green calls produce all-red; observed | H |
| TL-04 | Applying BSRR to an ODR model preserves unrelated bits; observed | H |
| TL-05 | Invalid enum 9 falls back to all-red; observed | H |
| TL-06 | All-red command precedes GPIOB output configuration; assertion passed | S+B; waveform P |

## FSM and extension cases

All expected outcomes below were observed on production logic (**H**).

| ID | Action and expected result |
|---|---|
| FSM-01 | R5/G3/A2: transitions at 3000/5000/8000/10000 ms; one nominal cycle 10000 ms |
| FSM-02 | Enter Manual from each Auto phase: inherited phase unchanged |
| FSM-03 | Manual BTN2: next phase with fourth wrapping to first |
| FSM-04 | Increase at 99/decrease at 1: saturate |
| FSM-05 | Edit Red=99 without confirmation then BTN1: draft Red stays 5 |
| FSM-06 | Confirm R5/G3/A2: successful saved state, valid active values |
| FSM-07 | R5/G6/A2: Error Wait all-red then timeout commits R8/G6/A2 |
| FSM-08 | R10/G3/A2: timeout commits R10/G8/A2 |
| FSM-09 | R90/G80/A30: impossible; timeout retains prior R5/G3/A2 |
| FSM-10 | BTN1 plus BTN4 in Error Wait: Tune Red, confirmed G6 retained, active unchanged |
| FSM-11 | Confirm Amber 5 with Red 3: early unfixable Error Wait |
| FSM-12 | Mode 6 entry amber ON; still ON at 499 ms; OFF at 500 ms |
| FSM-13 | BTN2 from Night: all-red, blink timer inactive |
| FSM-14 | BTN2 from Warning: blinking restarts ON |
| FSM-15 | BTN1 from mode 6: Auto RED_GREEN, Night timer inactive |
| FSM-16 | 60 repeated mode advances return to Auto without invalid mode |
| FSM-17 | Inc+dec cancels; BTN1+save advances without confirming; held BTN2 suppressed across clearing until debounced release; new press and hold work afterward |

Additional timing assertions: Auto delayed green exit at 3050 ms gives Amber until 5050 ms (full 2000 ms). Jumping clock to 50000 ms advances only one phase. Millisecond timers started after an earlier poll receive their full duration; wrap across UINT32_MAX expires correctly. These are simulated values, not board measurements. Physical hard real-time behavior is not established.

## Peripheral cases

| ID | Expected / actual result | Level |
|---|---|---|
| PER-01 | Valid status+CRC frame converts to 25 C / 50% RH; only one pending fetch; fetch waits 10 ticks | H |
| PER-02 | Bad CRC retains previous reading; error count increments | H |
| PER-03 | Mock disconnect after CRC failure reaches second failure and clears valid; busy status also rejected | H; physical P |
| PER-04 | Later valid frame restores validity/error count after injected failure | H; physical reconnect P |
| PER-05 | Full scheduler rejects fetch; no pending latch; after space is restored next trigger succeeds | H |
| PER-06 | LCD failure retries no sooner than 500 ms; service issues at most two transactions; 32 services reconcile both rows; unchanged cache causes no writes; BUSY precheck avoids HAL transaction | H; electrical fault/reconnect P |
| PER-07 | REV/FIX strings fit; error run owns countdown row; main environment guard asserted; manual-edit notice survives environment call | H+S; panel display P |

## Hardware work before submission

Use the README checklist and record measured values/screenshots here after execution. Required: startup/transitions on four channels, no double green, pin decoding, tick/cycle/amber duration, all button interactions, six modes, all recovery paths, DHT20 and LCD reconnection, stuck bus, LCD readability, worst application latency with UART/I2C failures. A HAL mock cannot establish any of these physical results.

Known limitations: cooperative execution; blocking HAL/UART; tick-granularity timeouts; residual HAL BUSY-wait race after precheck; no bus-line recovery; sensor requiring calibration after reconnection may require reset; LCD power loss may require reinitialization. See README for timing and recovery policies.
