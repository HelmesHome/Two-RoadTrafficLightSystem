# M7 software verification and board-test preparation

Baseline M6 **544c573cf3e98ded05ca47bac1aa1475cff3d11d** matched the local and remote open Draft PR #4 and passed all host tests, examples, 6,835 M5/current observations and ARM resource/symbol evaluation before changes. Stable main remained **3d948b23d4ccdc6a4b7c5af7f0f20fc82918609b**. Baseline ELF/BIN/log are retained under ignored build/m7-baseline. M6 size 49616/532/2636, Flash50148, allocated SRAM3160 was reproduced exactly.

Frozen board-test source: **89c911023eb673a402499af9b23c635117a6888f** (89c9110). Focused commits: dc92b8e lifecycle correction/tests; e097327 integrated reuse example; 89c9110 reproducible build/audit tooling. The final delivery also includes a documentation-only commit. That later documentation hash is not substituted for the frozen firmware identity. No architecture expansion, generic-library contract change, main merge, final tag, new PR or runtime logging abstraction was introduced.

## Lifecycle review and confirmed fixes

A new native public test reproduced the M6 defect: after Stop in Night Amber ON, Start left outputs all-red until the next blink expiry. Tuning blink modes had the same policy gap. Stop inside an active Update/entry/dependency callback could also race the remaining synchronous call stack and be overwritten. The solution deliberately restricts administrative lifecycle operations instead of adding general recovery machinery.

- Start/Stop now require a quiescent foreground boundary outside controller operations, mode update/transition and Scheduler dispatch. Stop returns an application result: TC_OK, TC_NOT_INITIALIZED or TC_BUSY. Busy attempts apply no cancellation/output change. TC_BUSY is appended to the application enum; callers that ignored old void Stop can continue ignoring the result, but must check it before assuming Stop completed. This is an application API correction, not a reusable-library API change.
- Native sensor callbacks use the existing lifecycle-busy flag too, including direct host-driven callback invocation. Recursive Update faults/cancels an outstanding conversion rather than orphaning pending state after I/O returns.
- Successful Start reasserts the current mode/phase/blink output without entry, timer restart, draft reset or implicit destination Update. Stop remains scheduling cancellation, not a pause: elapsed wall time is accounted by the next Update. Long gaps retain the existing one-phase-at-most policy. A deliberate administrative Stop interrupts physical phase duration; continuous-operation Amber timing claims do not apply across Stop/restart.
- Repeated Init, unknown descriptor recovery, full/partial registration rollback/retry, fetch cancellation, fault/all-red and lifetime requirements remain covered. Storage/dependencies must not be destroyed until owned tasks are gone and callbacks have returned. General multithreaded lifecycle calls and arbitrary mutation of public context internals remain unsupported.

The targeted suite covers12 mode/phase/blink resumes, Saved/Error Wait/Warning, retained timer/draft/phase state, busy Stop/Start during Update, entry, Stop itself, restart output and sensor I/O, plus recursive sensor-callback fault cancellation. Earlier assertions remain; the synthetic M6 busy-flag injection now explicitly ends its simulated busy period before quiescent Stop. No normal-path differences were accepted in the historical traces.

## Executed software evidence

`python tests/run_tests.py` PASS with host GCC13.2 MinGW: all M1-M6 native/historical regressions and examples; Scheduler20,000-operation model; Button100,000-sample differential; generic FSM lifecycle; M5 protocol/fault tests; M6 public/isolation tests; new M7 lifecycle cases. **6,835 M5/current lines still match**, retaining the original6,259-snapshot SHA256 `1b7cae6b0d856721d2f8cd72a6b8ff59fa84f28822a79be027f452dca283a22d`. No formal equivalence is claimed. ASan/UBSan runtimes are unavailable here, so no sanitizer pass is claimed.

`python examples/environment_monitor/run.py` builds strict C99 -pedantic -Wall -Wextra -Werror with only native library headers/sources. It reuses SoftwareTimer, Scheduler, Button, FSM, DHT20 and LCD1602; all state belongs to its Monitor/fake board. No TrafficController, legacy, HAL/CMSIS, UART or heap is included. Actual output:

```text
MONITORING: 25 C / 50% RH; native periodic trigger + one-shot fetch
PAUSED: button transition; acquisition stopped, no pending fetch
ERROR: CRC rejected, then busy status rejected; previous sample retained, retry active
RECOVERED: valid sample restores Monitoring; LCD service <=2 transfers; SoftwareTimer labels active
environment_monitor PASS: 3 valid samples, 2 rejected frames, all contexts owned by application
```

`tools/audit_production.py` PASS against the frozen target: controller state ownership, explicit board/runtime wiring, six const descriptors/sole mode authority, no hidden current-controller, generic dependency/logging/heap boundaries, exact managed Debug/Release roots/includes,40 unique production units with no legacy/example mains, no obsolete target singleton/bridge symbols, constant-work ISR disassembly without calls/loop branches, one BSRR source-write site. Generic library C/H, generated Drivers/.ioc and main hardware initialization are unchanged from M6. Native TrafficPair exhaustive tests reject conflicting green/invalid codes. This is source/mock/compiler evidence, not GPIO waveforms or real light feedback. Final architecture diagram and ownership map remain in [m6-architecture.md](m6-architecture.md); no duplicate mode variable was added.

```mermaid
flowchart LR
    Board[Explicit STM32 board contexts] --> TC[TrafficController + six const mode descriptors]
    TIM2[TIM2 ISR] --> Runtime[Scheduler + caller-owned slots]
    Runtime -->|native callbacks| TC
    TC --> Libs[M1-M5 native component instances]
    Example[Independent environment monitor] --> Libs
    History[tests/legacy only] --> Tests[Historical regression targets]
```

## Build, resources and reproducibility

Compiler: **arm-none-eabi-gcc.exe (GNU Tools for STM32 9-2020-q2-update.20201001-1621) 9.3.1 20200408 (release)**. Both framework and stable sources use the same current recipe, Cortex-M3 Thumb softfloat, GNU11 -O0 -g3, DEBUG/USE_HAL_DRIVER/STM32F103xB, function/data sections, nano/nosys, GC sections, float printf and their identical linker configuration. Exact compiler/linker argument vectors and source lists are captured in each artifact directory's commands.json; build.log records compiler version and warnings. Firmware compilation runs every translation unit, without incremental object reuse. Unique paths/object stems are asserted.

`tools/prepare_board_firmware.py` archives immutable Git snapshots into separate ignored hash-qualified source directories without switching/overwriting the working tree. It rejects unexpected snapshot files, fixes SOURCE_DATE_EPOCH/file mtimes from commit metadata, and uses stable source paths. **Both framework and fallback were built twice with byte-identical ELF and BIN hashes** in this workspace/toolchain. Cross-machine ELF identity is not promised because absolute debug paths differ. The stable recipe compiles only stable Core/Drivers/startup; absent framework library/application roots contribute no source. All four compiler runs succeeded. Framework40 units / fallback34 units; both have only the same21 syscalls.c unused-parameter warnings, zero new application/library warnings. No GUI-launched CubeIDE build or board flash was performed; both managed configurations were inspected through XML.

| Metric, bytes | M6 baseline | M7 candidate | Delta |
|---|---:|---:|---:|
| GNU text | 49616 | 50336 | +720 |
| GNU data | 532 | 532 | 0 |
| GNU bss | 2636 | 2636 | 0 |
| Flash estimate | 50148 | 50868 | +720 |
| GNU data+bss | 3168 | 3168 | 0 |
| Actual .text | 46552 | 47264 | +712 |
| Actual .rodata | 2796 | 2804 | +8 |
| Actual .data | 524 | 524 | 0 |
| Actual .bss | 1096 | 1096 | 0 |
| Actual heap/stack section span | 1540 | 1540 | 0 |
| Allocated SRAM sections | 3160 | 3160 | 0 |

Configured heap512/stack1024 bytes are unchanged; section span includes4 alignment bytes. GNU data contains8 Flash init/fini-array bytes; GNU bss includes heap/stack reservation. Flash estimate sums sections, excluding gaps. Native controller484 B, Scheduler44 B, SchedulerTask28 B, ten task slots280 B; board contexts48 B; six descriptors72 B Flash. No duplicate embedded-component accounting. The120-byte historical callback bridge remains absent. Individual compiler frames remain main184, DefaultConfig144, environment presenter88, Init80 bytes; these are not measured peak runtime stack usage.

| Checkpoint | Flash estimate | Allocated SRAM | Evidence |
|---|---:|---:|---|
| Stable PR#1 fallback | 43996 | 2848 | Rebuilt this milestone |
| M1 | 43884 | 2848 | m1-verification historical target table |
| M2 | 44360 | 3032 | Verified M2 baseline in m3-verification |
| M3 | 44720 | 3152 | m3-verification |
| M4 | 46208 | 3168 | m4-verification |
| M5 | 48712 | 3248 | m5-verification |
| M6 | 50148 | 3160 | Reproduced M6 baseline |
| M7 | 50868 | 3160 | Frozen candidate target |

Earlier checkpoints are historical records, not a claim that every earlier commit was independently rebuilt again here. M6, final M7 and the stable fallback were built in this milestone. Fallback GNU size43412/584/2272; its main commit remains untouched.

Frozen images and exact checksums are in [hardware-test-plan.md](hardware-test-plan.md), with local paths under `build/board-test/artifacts/framework/89c911023eb673a402499af9b23c635117a6888f` and `.../stable/3d948b23d4ccdc6a4b7c5af7f0f20fc82918609b`. `build/board-test/manifest.json` is the machine-readable identity record; ELF/BIN/map/log/commands are ignored artifacts, not committed. Repeat the documented prepare_board_firmware command for exact candidate refs. If source code changes after board testing, make a focused fix, rerun affected verification, generate a new candidate/checksums and retest that identity.

## Hardware gate and readiness

[hardware-test-plan.md](hardware-test-plan.md) contains25 actionable HW records plus optional measurement records, actual/evidence/defect/retest fields, connection/power/flash instructions and frozen image hashes. **Every physical test is PENDING**. [debugger-guide.md](debugger-guide.md) lists actual instance/runtime names, authoritative descriptor interpretation and the limits of paused inspection. UART is not an ordinary acceptance requirement: LCD/LED/debugger and optional instruments are supported alternatives.

No physical screenshots/photos/waveforms, sensor accuracy, electrical atomicity, precise timing, reconnection, bus latency or runtime stack peaks were measured. Power-down/reboot sensor recovery must be distinguished from same-session bus recovery. Existing synchronous I2C BUSY race/UART latency, explicit LCD reinitialization after uncertain panel state, callback lifetime/cadence/wrap assumptions and fixed-address sensor limitations remain. Universal portability and hard real-time guarantees are not claimed.

**Software preparation is ready for the December 2, 2026 board session. Hardware acceptance is still a separate pending gate.** PR#4 stays draft/unmerged, stable main remains fallback, no final submission tag is created and architecture expansion is frozen.
