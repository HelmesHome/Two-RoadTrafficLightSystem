# Physical STM32 board-test plan

Planned session: **December 2, 2026**. All physical tests below are **PENDING**. No board was flashed or observed during software preparation. Operator/date/location/board serial/probe serial: **not yet recorded**.

## Frozen artifacts and identity

Framework branch: `refactor/framework-development`; frozen board-test source **89c911023eb673a402499af9b23c635117a6888f**. Stable fallback main **3d948b23d4ccdc6a4b7c5af7f0f20fc82918609b**. The later documentation-only delivery commit is not a new firmware candidate. Always associate observations with the exact source hash and artifact checksum below; never transfer a pass to another commit.

| Image | Local artifact (repository relative) | SHA-256 |
|---|---|---|
| Framework ELF | `build\board-test\artifacts\framework\89c911023eb673a402499af9b23c635117a6888f\traffic_light.elf` | `ab80175a9680189cba25cd2b7fcf91b13f257a1d88f717ad3099e5f5e3e7b6cc` |
| Framework BIN | `build\board-test\artifacts\framework\89c911023eb673a402499af9b23c635117a6888f\traffic_light.bin` | `35e8a5c09fe82233c544f276bbd55e52d3089fa95ea892a5a63f441818b14664` |
| Fallback ELF | `build\board-test\artifacts\stable\3d948b23d4ccdc6a4b7c5af7f0f20fc82918609b\traffic_light.elf` | `c28ea48a9216590eba8bd7d7863e90b7a4260b87515c82920eee580873ce8373` |
| Fallback BIN | `build\board-test\artifacts\stable\3d948b23d4ccdc6a4b7c5af7f0f20fc82918609b\traffic_light.bin` | `b8f938aff0db7555022770c95c84a1674e364980036f7b1085d324508521cbf8` |

Machine-readable metadata, compiler and source epochs: ignored `build/board-test/manifest.json`. The artifacts were each rebuilt twice with identical ELF/BIN hashes in this workspace. ELF checksums include debug paths; a different machine/path/toolchain may change ELF bytes. Same-source BIN reproduction still must be verified rather than assumed. Do not commit binaries or create a final submission tag.

## Hardware and connections

Board: **STM32F103RB target**. Repository README names XNUCLEO-F103RB; CubeIDE metadata names NUCLEO-F103RB. Confirm the actual board model/label at the bench (PENDING), preserving the pin mapping below. Required peripherals: existing two-road AB decoder light modules, four active-low buttons, DHT20 and I2C 16x2 LCD backpack. Required: compatible power/USB, common ground, ST-LINK/SWD and working cables. Check the actual peripherals' power ratings and I2C pull-ups against the board's permitted logic levels before applying power; do not assume every backpack rail is the correct signal level.

| Function | Production mapping |
|---|---|
| Road1 A / B | PB3 / PB5 |
| Road2 A / B | PB4 / PB10 |
| Code AB | 00 Off, 01 Amber, 10 Green, 11 Red |
| BTN1 / BTN2 / BTN3 / BTN4 | PA8 / PA9 / PC7 / PB6; active low, pull-up |
| I2C1 SCL / SDA | PB8 / PB9 remap, 100kHz |
| DHT20 / LCD | Seven-bit 0x38 / 0x21 |
| Heartbeat | PA5 |
| SWD | PA13 / PA14; JTAG disabled to free PB3/PB4 |
| Optional UART2 | PA2 TX / PA3 RX, 115200 8N1; not required for acceptance |
| Ground/power | Common ground; board and peripherals powered within their actual ratings |

Required observation aids: visible traffic LEDs and LCD, stopwatch/clock for coarse timing, debugger for state checks if needed. Optional instruments: four-channel-or-better logic analyzer/oscilloscope and I2C decoder. Instrument availability/calibration/resolution: **PENDING**.

## Safe power-up and flash

1. Power off before rewiring, sensor/display disconnect or reconnect unless the exact hardware supports safe hot-plug. Verify pin mapping, ground, pull-ups, supply ratings and that GPIO outputs are not shorted. Keep road modules visible.
2. Connect ST-LINK/SWD and one intended power arrangement. Verify the chosen ELF SHA-256 with PowerShell Get-FileHash. Use the frozen ELF in STM32CubeIDE debug/run configuration (see [debugger guide](debugger-guide.md)), or program the ELF with STM32CubeProgrammer and enable verify. ELF embeds Flash addresses. If using BIN, its load address is **0x08000000**, from the linker script.
3. Confirm download/verify success, record exact file/checksum/probe settings, reset and run. Ensure an automatic IDE build has not substituted another image. If startup indication is incorrect, power down and inspect before continuing.
4. If framework testing is blocked, select the separately named **fallback** ELF/BIN/checksum, verify, reset and clearly start a new record for that image. Never overwrite the framework record with fallback observations.
5. Do not use breakpoint-paused execution for timing acceptance; reset/run freely after debugging. No UART connection is needed for ordinary tests.

Toolchain used: arm-none-eabi-gcc.exe (GNU Tools for STM32 9-2020-q2-update.20201001-1621) 9.3.1 20200408 (release), Cortex-M3 Thumb softfloat, GNU11 -O0 -g3, nano/nosys, section GC and float printf. Reproduce both images without switching the active working tree:

```sh
python tools/prepare_board_firmware.py --cc "<toolchain>/arm-none-eabi-gcc.exe" --framework-ref 89c911023eb673a402499af9b23c635117a6888f --verify-repeat
```

## Physical test records

Fill Actual, status, evidence, defect and retest only after the physical procedure. Status vocabulary: PENDING (not run), PASS (criterion observed with stated method), FAIL (criterion contradicted), BLOCKED (cannot safely/adequately run; explain why). A visual pass does not imply an instrumented electrical/timing pass. Default/reset between independent cases unless the procedure explicitly retains a draft/configuration.

| ID | Procedure | Expected behavior | Actual observation | Status | Evidence file/reference | Defect notes | Retest |
|---|---|---|---|---|---|---|---|
| HW01 | Power-up/reset with outputs visible; capture startup if instrument available. | All-red latch before enabling outputs, then Red/Green; no visually observed double-green. Electrical startup is a separate measurement. | ? | PENDING | ? | ? | PENDING |
| HW02 | Reset; leave Automatic running for two cycles. | RG -> RA -> GR -> AR -> RG; LCD AUTO countdowns correspond. | ? | PENDING | ? | ? | PENDING |
| HW03 | Run freely; time Green/Amber on both roads over ten cycles. | Nominal G=3s, A=2s, R=5s. Record min/max and measurement resolution; Green may carry <10ms jitter, Amber clock rebases after output. No stopwatch-based precise minimum claim. | ? | PENDING | ? | ? | PENDING |
| HW04 | Observe PA5 heartbeat and continuously changing AUTO LCD. | Heartbeat toggles every 50 ticks (~500ms); no frozen foreground. Debugger may inspect runtime ticks separately. | ? | PENDING | ? | ? | PENDING |
| HW05 | During each Auto phase press BTN1. | Manual inherits the same phase, without an unexpected phase advance. | ? | PENDING | ? | ? | PENDING |
| HW06 | In Manual press/release BTN2, then hold it. | Each new press advances one phase; a continuous hold does not repeatedly advance. | ? | PENDING | ? | ? | PENDING |
| HW07 | Release BTN1 between presses and cycle all modes. | Auto -> Manual -> Tune Red -> Tune Amber -> Tune Green -> Night -> Auto. | ? | PENDING | ? | ? | PENDING |
| HW08 | Tap/bounce buttons, then hold BTN2/BTN3 while tuning. | No repeated action from bounce; three stable samples; hold after 101 eligible polls, repeats each 51. Record coarse versus instrumented evidence separately. | ? | PENDING | ? | ? | PENDING |
| HW09 | Hold BTN2 in Manual, enter Tune Red using BTN1, keep BTN2 held >1s. | No stale tuning action until BTN2 has been stably released/repressed; repeat for other held buttons where applicable. | ? | PENDING | ? | ? | PENDING |
| HW10 | Tune Red: change live edit, press BTN1+BTN4 in same sample; separately press BTN2+BTN3 together. | Mode wins without confirming live Red; inc/dec cancel. Record input skew; manual approximate simultaneity alone cannot prove same-sample priority. | ? | PENDING | ? | ? | PENDING |
| HW11 | Tune Red: edit 5->6, inspect draft before/after BTN4. | Live edit changes first; draft changes only at confirmation; active timing stays 5/3/2 until full valid commit. | ? | PENDING | ? | ? | PENDING |
| HW12 | Edit Red without BTN4, advance to Amber and return on another session. | Unconfirmed edit is discarded; confirmed session drafts remain until new Manual session. | ? | PENDING | ? | ? | PENDING |
| HW13 | From reset confirm R6, A2, G4, saving Green last. | Active 6/4/2 committed, Saved message shown; new Auto cycle uses those values. | ? | PENDING | ? | ? | PENDING |
| HW14 | From reset confirm R5, A2, G4. | Invalid combination enters all-red Error Wait with FIX countdown for nominal ten seconds. | ? | PENDING | ? | ? | PENDING |
| HW15 | During HW14 Error Wait press BTN1 and release. | Return Tune Red retaining drafts 5/4/2; active timing still 5/3/2; EDIT:DRAFTS KEPT appears for ~1s; held press cannot advance again. | ? | PENDING | ? | ? | PENDING |
| HW16 | Reset between cases: (a) R5/A2/G4, (b) R6/A2/G3; allow timeout. | (a) Red becomes6, (b) Green becomes4; both active 6/4/2, candidate revalidated, original tuning step resumes Saved. | ? | PENDING | ? | ? | PENDING |
| HW17 | Reset: confirm R99/A30/G80 and wait; also exercise early R2<A3 on Amber confirmation. | Impossible final correction and early invalid Amber follow REV/all-red then rollback active 5/3/2, reset drafts and return Tune Red. | ? | PENDING | ? | ? | PENDING |
| HW18 | Enter Night with all buttons released. | Initial Amber ON; both roads alternate Amber/Off, nominal 500ms half-cycle. | ? | PENDING | ? | ? | PENDING |
| HW19 | In Night press/release BTN2, then hold; press again after release. | Warning stays all-red with blink timer stopped; hold does not toggle repeatedly; next press restarts blinking ON. | ? | PENDING | ? | ? | PENDING |
| HW20 | From both Night submodes press BTN1. | Auto restarts RG with active timings; Night timer stopped; no stale BTN1 advance. | ? | PENDING | ? | ? | PENDING |
| HW21 | Connected DHT20/LCD: wait for first acquisition and subsequent samples. | LCD shows plausible temperature/humidity after trigger+fetch, then roughly four-second updates; this is not calibrated sensor accuracy proof. | ? | PENDING | ? | ? | PENDING |
| HW22 | Only if wiring permits: power off, disconnect DHT20, restore power and wait through two failures. | Traffic control continues; environment becomes --.- after two consecutive failures. Record safe method; unsupported isolation -> later BLOCKED, never unsafe hot-plug. | ? | PENDING | ? | ? | PENDING |
| HW23 | Power off, reconnect sensor correctly, power up and wait; optional controlled bus emulator if available. | Valid reading returns; fresh boot recovery does not alone prove same-session bus-fault recovery. Record which variant was actually performed. | ? | PENDING | ? | ? | PENDING |
| HW24 | During Error Wait allow environmental acquisition to continue. | FIX/REV recovery row remains owned by Error Wait; environment does not overwrite it; notice/Saved formatting remains legible. | ? | PENDING | ? | ? | PENDING |
| HW25 | Run repeated mode/valid/invalid cycles for at least 30min; include free-running Auto. | No unexpected reset/lockup or observed logical double-green; record duration, interruptions, power conditions and final state. | ? | PENDING | ? | ? | PENDING |

## Optional instrument records (also unperformed)

| ID | Measurement | Expected/recording requirement | Actual | Status | Evidence | Defect | Retest |
|---|---|---|---|---|---|---|---|
| MEAS01 | Four GPIO traffic signals, steady-state transitions | Capture both AB pairs; distinguish source single-write evidence from measured skew/no-double-green | ? | PENDING | ? | ? | PENDING |
| MEAS02 | Reset/power-up outputs | Record pre-init/reset interval and all-red latch/output-enable behavior; floating pins before initialization remain a physical question | ? | PENDING | ? | ? | PENDING |
| MEAS03 | TIM2 tick / suitable timing trace | Nominal10ms; instrument/debugger trace only if suitable without adding an unreviewed GPIO mapping or runtime work | ? | PENDING | ? | ? | PENDING |
| MEAS04 | Green/Amber both roads | Record ten free-running cycles, min/max/resolution/clock accuracy; explain any discrepancy from nominal3s/2s and jitter policy | ? | PENDING | ? | ? | PENDING |
| MEAS05 | Night half-cycle | Nominal500ms with actual min/max and resolution, no breakpoint pauses | ? | PENDING | ? | ? | PENDING |
| MEAS06 | I2C/service latency | Decode0x38/0x21 transactions, fetch delay, max LCD cursor+character work and observed bus-fault latency; no strict HAL timeout guarantee | ? | PENDING | ? | ? | PENDING |

Store evidence with image label, commit, checksum, test ID and timestamp, for example `<image>-<shortSHA>-HW03-<timestamp>.csv`. Do not generate synthetic photos/waveforms/screenshots as evidence. If a focused source fix is needed, create a new commit/candidate/checksums, rerun affected software checks, and record physical retests against that new identity. Hardware acceptance is a separate gate; this prepared plan does not pass it.
