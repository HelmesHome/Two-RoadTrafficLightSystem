# M1 verification and delivery — 2026-12-01

## Baseline provenance

- Stable baseline: merge commit **`3b399b50b12c94b30385a0a893f5ee0b2b0a9ef6`**, [PR #1](https://github.com/HelmesHome/Two-RoadTrafficLightSystem/pull/1), merged 2026-12-01. Final PR head: `d5856ccf0ad65b2aa4fd61d0bf8983e5192a2d26`.
- Both commits have source tree `2b687561e5c246bda15f094b8da0b31da27b3d05`. Baseline host tests and ARM build ran before any M1 source edits, initially at the final head, then host tests were rerun after creating the refactoring branch from the merge commit. Identical trees establish that the recorded firmware baseline is the merged stable implementation, not old local main `938ed82`.
- Work branch: `refactor/reusable-embedded-framework`. No source edits on main, no merge, commit, push, or final submission tag. Remote main was only fetched to verify ancestry.
- Physical status: host tests and ARM compilation only. No board flashing, scope measurements, six-mode hardware demo or physical DHT20/LCD reconnection was performed. Existing hardware verification remains pending.

## Reproduction and compiler settings

Host compiler: **GCC 13.2.0**, MinGW-W64 x86_64-ucrt-posix-seh (Brecht Sanders r8), `C:/Strawberry/c/bin/gcc.exe`. Baseline application tests: C11, `-Wall -Wextra -Werror -Wno-misleading-indentation -g`, no `-O` option (default O0). M1 retains those regression flags and all assertions in `tests/test_system.c` unchanged. New independent library tests and standalone example: C99, `-pedantic -Wall -Wextra -Werror`, default O0. The adapter test uses C11 with warnings as errors.

```sh
python tests/run_tests.py
```

ARM compiler for both builds: **GNU Tools for STM32 9-2020-q2-update.20201001-1621, GCC 9.3.1 20200408**, supplied with STM32CubeIDE 1.7.0. Executable used:

`C:/ST/STM32CubeIDE_1.7.0/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.9-2020-q2-update.win32_2.0.0.202105311346/tools/bin/arm-none-eabi-gcc.exe`

Compilation settings unchanged: `-mcpu=cortex-m3 -mthumb -mfloat-abi=soft -std=gnu11 -g3 -O0 -DDEBUG -DUSE_HAL_DRIVER -DSTM32F103xB -ffunction-sections -fdata-sections -Wall -Wextra --specs=nano.specs`. Same startup, linker script, newlib/nosys, static linking, section GC and existing `_printf_float` option. Only the library include directory and source are added. No comparison between different optimization levels is used.

```sh
python tools/build_firmware.py --cc "C:/path/to/bin/arm-none-eabi-gcc.exe"
```

Baseline: **34 translation units**, full compile/link/BIN PASS. M1: **35 translation units**, full compile/link/BIN PASS. Each has the same **21 existing unused-parameter warnings in generated `Core/Src/syscalls.c`** with `-Wextra`; no warning from changed or new timer code. CubeIDE Debug and Release include/source entries were XML-validated. A CubeIDE GUI build itself was not executed.

Local ignored evidence: `build/m1-baseline-console.txt`, `build/m1-baseline/build.log`, baseline ELF/MAP, `build/m1-refactor-console.txt`, `build/firmware/build.log` and final ELF/BIN/MAP. These generated artifacts are not part of the source change.

## Test results

Baseline existing regression: **PASS** (SCH-01..12, TL-01..05, FSM-01..17, PER-01..07, with TL-06 and the environment guard covered by source assertions). Includes the finalized two-road Amber jitter/wrap regression. M1 rerun: **the same suite PASS**, without editing the system test source or production Scheduler/FSM/Button/DHT20/LCD code.

New tests execute actual production library/adapter code in separately linked executables:

| Requirement | Test / expected result | Actual |
|---|---|---|
| 1. Initialization | TMR-01: stopped, zero remaining, no expiry, inactive update harmless | PASS |
| 2. Expiration | TMR-02: active through duration−1, expiry at duration | PASS |
| 3. Consume once | TMR-03: expiry survives extra updates; first consume true, subsequent false | PASS |
| 4. Restart | TMR-04: restart while running replaces deadline; restart after expiry discards pending event | PASS |
| 5. Stop | TMR-05: cancel active/pending event; repeated stop and 1000 start/stop pairs; reinit cancels | PASS |
| 6. Remaining | TMR-06: 1000→700→123; query is a read-only snapshot | PASS |
| 7. Zero | TMR-07: immediate one-shot expiry without update; stop cancels | PASS |
| 8. Wrap | TMR-08: cross UINT32_MAX→0, duration 1, duration UINT32_MAX | PASS |
| 9. Multiple instances | TMR-09: independent origins/durations; consuming/stopping one does not alter others | PASS |
| 10. Delayed update | TMR-10: a very late update latches one expiry, no replay | PASS |
| 11. Compatibility | TMR-11: all five legacy IDs, invalid IDs 5..255, start between polls, query semantics, zero, stop, restart, reinit, delayed update and wrap | PASS |
| Standalone portability | Example builds/runs with only library include/source; no Core/HAL/mock/CMSIS paths | PASS |
| Integration/static | Existing startup/single BSRR/FSM driver-boundary/environment assertions; Debug+Release timer include/source entries | PASS |

The standalone library and example use strict C99 and link without any platform function. `gcc -std=c99 -ILibraries/SoftwareTimer/Inc -MM Libraries/SoftwareTimer/Src/sw_timer.c` reports only the library `.c`/`.h` as non-system dependencies. Portability is demonstrated for this compiler environment, not every C implementation. Runtime hardware timing is not tested by a HAL mock.

## Identical-settings memory comparison (bytes)

The first five rows are the usual GNU `arm-none-eabi-size` aggregate values; explicit section rows avoid confusing aggregate labels with physical SRAM placement.

| Metric | Stable baseline | M1 | Delta |
|---|---:|---:|---:|
| GNU text | 43412 | 43300 | −112 |
| GNU data | 584 | 584 | 0 |
| GNU bss | 2272 | 2272 | 0 |
| FLASH section estimate, text+data | 43996 | 43884 | −112 |
| GNU data+bss aggregate | 2856 | 2856 | 0 |
| Actual `.data` in SRAM | 576 | 576 | 0 |
| Actual `.bss` in SRAM | 732 | 732 | 0 |
| `._user_heap_stack` SRAM reservation (including alignment) | 1540 | 1540 | 0 |
| Sum of allocated SRAM sections above | 2848 | 2848 | 0 |
| Five timer contexts (`sw_timers`) | 60 | 60 | 0 |

`size -A` shows eight bytes of `.init_array`/`.fini_array` counted in aggregate data but placed in FLASH. GNU bss includes the heap/stack reservation, not just `.bss`. FLASH estimates sum section sizes and exclude inter-section alignment gaps. Debug information/file size is not FLASH consumption. These are linked section sizes, not measured peak stack/heap usage. M1 adds no allocation and no new static library pool; context size is 12 bytes on the tested ABIs. Memory savings here are specific to this build configuration, not a general optimization claim.

## Delivery and remaining risk

Changed production files are limited to `Core/Src/software_timer.c` (delegating adapter), `Core/Inc/software_timer.h` (legacy API documentation and standard integer include), plus the new `Libraries/SoftwareTimer` component. Build configuration: `.cproject`, `tools/build_firmware.py`. Test integration: `tests/run_tests.py`, new `tests/test_sw_timer.c` and `tests/test_timer_adapter.c`. Documentation: library README/example, root README, [architecture audit](m1-architecture-audit.md) and this record.

The Scheduler algorithm, all FSM implementations including Amber protection, Button, DHT20, LCD, UART, hardware mapping, clock, TIM2 period, user-facing timing intervals and button assignments remain unchanged. `tests/test_system.c` is also unchanged. The compatibility adapter retains the app singleton intentionally; new applications may bypass it and own arbitrary independent instances.

Remaining limits: callers must initialize valid self pointers, serialize access to a shared instance, supply chronological timestamps from one clock, and update active instances within less than one complete 32-bit revolution. Queries are snapshots. Adapter still relies on HAL time; existing cooperative blocking operations and hardware-only checks remain. CubeIDE refresh/clean-build and physical target verification are still recommended before deployment; XML configuration plus independent ARM linking is the evidence produced here.

**Ready for M2 architecture work and implementation on this refactoring branch:** the portable timer boundary, unchanged scheduler behavioral baseline, adapter pattern, independent tests and full build are established. M2 must retain O(1) ISR update, fixed storage, PRIMASK restoration and current scheduler release semantics; add instance/callback-context/locking contracts rather than silently changing scheduling behavior. No Scheduler refactor is included in M1.
