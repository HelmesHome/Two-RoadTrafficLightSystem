# Portable devices and STM32 boundary (M5)

The C99 headers in `DeviceIO`, `DHT20`, `LCD1602` and `TrafficPair` have no HAL/CMSIS, Scheduler, logging or traffic-FSM dependencies. No library allocates memory or owns a mutable global instance. Public contexts permit static allocation; their fields are private by convention. Configure before other operations, pass valid non-NULL configured self pointers, serialize foreground calls, and reconfigure only when quiescent. Configure validates arguments before changing the object; repeated successful Configure discards its old state. There is no thread/ISR synchronization or callback reentrancy guarantee.

## Interfaces and lifetimes

See [device_io.h](Inc/device_io.h). Interfaces are copied by value into devices. The original interface variable may leave scope; its borrowed `context` and referenced hardware configuration must outlive every device using it. A NULL context is allowed if its callbacks support it. Callbacks execute synchronously and must return normally. No callback may retain stack buffer pointers. Write buffers are read-only; read buffers are writable for the requested length. Callers serialize a shared bus externally.

| Interface | Contract |
|---|---|
| `I2CBus` | `write/read(context, address, buffer, length, timeout_ms)` return `IO_OK`, `IO_BUSY`, `IO_TIMEOUT`, `IO_ERROR` or `IO_INVALID`. Address is an unshifted seven-bit value. Device configuration rejects addresses above 127. Timeout is forwarded; the transport determines its actual timing behavior. |
| `Clock` | `now_ms(context)` supplies a monotonic wrapping uint32 millisecond clock, in the same time domain for all calls on an LCD instance. |
| `DelayProvider` | `wait_ms(context, ms)` blocks during explicit initialization/clear operations only. Not a runtime software timer. |
| `TrafficPairOutput` | `write(context, road1, road2)` applies one complete pair command. It has no failure/readback channel. Logical commanded state is not verified physical state. |

Current application ownership is documented in [M6 composition](../../docs/m6-architecture.md); M5 compatibility code is now isolated in `tests/legacy`.

The STM32 implementations are in `Core/Inc/device_io_stm32.h` and `Core/Src/device_io_stm32.c`. `STM32_I2CBus` takes the explicit caller-owned handle context constructed by main for I2C1. The former singleton bus binding exists only in historical test support. Both read/write check BUSY then shift the address once, and map HAL OK/BUSY/TIMEOUT/error explicitly. `STM32_Clock` and `STM32_InitDelay` call HAL_GetTick/HAL_Delay. I2C1 remains 100 kHz; DHT20 uses 0x38/3 ms and LCD 0x21/2 ms.

The precheck cannot eliminate the race before HAL starts. This HAL has a separate fixed 25 ms BUSY wait; the ordinary timeout is **not a strict transaction latency bound**. These are serialized synchronous operations, without DMA, an RTOS or interrupt-driven transfers. Existing UART logging also remains synchronous and outside the portable libraries. Logger/ByteSink abstraction is excluded from M5 by the user.

## DHT20

Header: [reusable_dht20.h](../DHT20/Inc/reusable_dht20.h). `DHT20Device` embeds its bus, address, timeout, startup status, pending flag and authoritative `DHT20Measurement` (temperature, humidity, valid, saturated consecutive-error count).

| Operation | Behavior |
|---|---|
| `DHT20_Configure` | Validate read/write/address; clear measurement and pending state, copy configuration; no I/O. |
| `DHT20_Initialize` | Startup-only blocking 20 ms status probe, then calibration reset registers 1B/1C/1E when needed. Nominal reset delays total 95 ms including probe; ready probe takes 20 ms. Reject missing delay or pending conversion. Attempt every reset register; return incomplete on any reset transaction failure. No validity/error-count mutation on startup failure. |
| `DHT20_Trigger` | Send AC 33 00; set pending only on success. Duplicate pending request does no I/O and adds no failure. |
| `DHT20_Fetch` | Require pending; consume pending before receiving seven bytes, validate busy/calibration status and CRC-8 (poly31/initFF), decode 20-bit RH/T. No-pending fetch does no I/O. |
| `DHT20_Cancel` | Clear pending without I/O or measurement failure. |
| `DHT20_RecordFailure` | Saturate count at 255; invalidate after two failures, retain old numeric values. |
| `DHT20_Latest`, `DHT20_IsPending`, `DHT20_CRC8` | Borrowed read-only measurement, lifecycle query and protocol helper. A successful frame restores validity/count=0. |

The **caller must wait more than 80 ms** between a successful Trigger and Fetch. The driver has no clock and cannot detect an early fetch; a mock-ready early frame is explicitly accepted in tests. The application keeps the initial trigger at five 10 ms ticks, period 400 ticks, and one-shot fetch at ten ticks. TrafficController registers the native fetch callback, handles registration failure by Cancel + RecordFailure, and logs application messages. A future request can recover. There is no orphaned pending state when the Scheduler is full.

Production reads `DHT20_Latest(&controller.sensor)` from the sole owned device. The former `DHT20_Data` const projection is retained only in `tests/legacy`, with no production global. A confirmed M5 initializer defect was corrected: failed final calibration writes are reported rather than silently ignored, with fault-injection coverage. Successful initialization still does not perform a new final calibration readback.

Two contexts can be independent on separate buses/mock contexts. Two physical 0x38 sensors need separate buses or multiplexing; instance allocation does not resolve fixed-address collisions.

## LCD1602

Header: [reusable_lcd1602.h](../LCD1602/Inc/reusable_lcd1602.h). `LCD1602Device` owns a copied bus/clock, configuration, two desired rows, two confirmed rows, a 32-bit per-character confirmation mask, next-row selector and retry deadline. Geometry is fixed at 2x16 with the existing expander nibble/EN/RS/backlight mapping.

| Operation | Behavior |
|---|---|
| `LCD1602_Configure` | Validate write, clock, address and retry<=INT32_MAX; clear state, desired spaces, all characters unconfirmed. No I/O. |
| `LCD1602_Initialize` | Startup sequence 30/30/30/20/28/08/01/06/0C, existing 82 ms nominal delays. Attempt all commands, return first error; invalidate cache, retain queued text. |
| `LCD1602_SetRow` | Validate row/text, pad short strings and truncate at 16; no I/O. |
| `LCD1602_SetCharacter` | Validate row/column; allow character byte zero without confusing it with an unknown cache entry. |
| `LCD1602_Service` | Scan from alternating rows. At most one cursor and one character transaction, zero transfers if unchanged. Commit confirmation only after both succeed. Return transport failure, or IO_BUSY while in retry backoff. IO_OK can also mean no work. |
| `LCD1602_InvalidateCache` | Mark every character unknown without changing desired content or issuing I/O. |
| `LCD1602_Clear/Cursor/WriteString` | Explicit immediate compatibility calls invalidate the entire cache; queued text remains and Service will restore it. Cursor validates bounds; WriteString writes at most 16 bytes and aborts at first error. Clear requires the initialization-delay provider and retains the old 2 ms wait. These immediate operations do not have the two-transaction Service limit. |

The normal application uses a 500 ms retry deadline sampled **after** the failed transaction. Time comparison permits wraparound provided service gaps and deadlines stay within the half-range (less than 2^31 ms). Retry may be zero. Reinitialization is explicit and quiescent: initialization does not cancel an existing backoff or reset queued content. Configuration resets the complete context. Failed/partial transfers, disconnection and panel power loss may leave physical nibble/cursor state uncertain; cache invalidation is not automatic electrical/protocol recovery. TrafficController records the generic startup result without unnecessarily stopping traffic; full panel reinitialization is still explicit.

`Application/Src/traffic_presenter.c` is the application presenter: Automatic/Manual/tuning/Saved/FIX/REV/Night/Warning text, environmental formatting and the one-second Manual correction notice. Error Wait ownership is enforced inside TrafficController_Update. Direct legacy cursor/string calls now invalidate cache, correcting stale confirmed-content assumptions; buffered refresh reasserts desired text afterward. Immediate Clear remains startup-only in normal application usage; no new blocking runtime delays are introduced.

## TrafficPair

Header: [traffic_pair.h](../TrafficPair/Inc/traffic_pair.h). `TrafficPair` stores a copied output interface and its two commanded road codes: Off=0, Amber=1, Green=2, Red=3. Configure seeds all-red **without writing hardware**; callers explicitly command startup output. SetPair emits exactly one callback. Invalid uint8 codes and Green/Green emit all-red and return false; all other combinations, including Off/Off, Amber/Amber and Off/Red, remain valid. SetRoad1/SetRoad2 delegate using the other commanded state. There is no duplicate state in the application adapter.

`STM32_TrafficOutput` validates a caller-owned configuration: GPIOB only, four nonzero single-bit uint16 masks, no overlap. Keep the validated configuration immutable while borrowed. The callback computes disjoint set/reset masks and performs one volatile BSRR write, touching no unrelated pins. It transports valid logical codes supplied by TrafficPair; it does not duplicate its safety policy or provide electrical feedback. Atomicity is only within this one GPIO port.

`Application/Src/traffic_controller.c` preserves the nine application paired-mode mappings using its owned TrafficPair. The old TL1/TL2 compatibility functions exist only in historical test targets. Startup still calls all-red before HAL_GPIO_Init enables the output pins. Logical safety is tested separately from register-mask construction.

## Standalone reuse

[`examples/environment_display.c`](examples/environment_display.c) is a self-contained mock lab monitor using a shared injected bus, clock and startup delay. It decodes a fixed 25 C/50% RH frame and incrementally displays non-traffic text. All contexts are owned by main; there is no Scheduler, HAL, global sensor, or traffic module dependency.

```sh
gcc -std=c99 -pedantic -Wall -Wextra -Werror \
  -ILibraries/DeviceIO/Inc -ILibraries/DHT20/Inc -ILibraries/LCD1602/Inc \
  Libraries/DeviceIO/examples/environment_display.c \
  Libraries/DHT20/Src/reusable_dht20.c Libraries/LCD1602/Src/reusable_lcd1602.c \
  -o environment_display
```

For the minimal sensor lifecycle: Configure -> Initialize(startup delay) -> Trigger -> application wait >80 ms -> Fetch -> Latest. For LCD: Configure -> Initialize -> SetRow -> repeatedly Service. For paired output: Configure -> SetPair. Run `python tests/run_tests.py` for all standalone driver, two-instance, STM32-mock, compatibility and prior-milestone tests. See [M5 device verification](../../docs/m5-verification.md) and [current M6 composition/resources](../../docs/m6-verification.md) for target costs and pending hardware work.
