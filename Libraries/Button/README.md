# Button and Digital Input (C99)

Current production ownership: [M6 TrafficController composition](../../docs/m6-architecture.md) uses this library's native instance API. Compatibility-wrapper sections below describe historical milestones; those adapters now live only in `tests/legacy`, outside firmware source roots. The portable library API/examples remain unchanged.

A reusable instance-based button processor. `DigitalInput` is a tiny header-only interface in `Libraries/DigitalInput/Inc/digital_input.h`; Button lives in `Inc/reusable_button.h` and `Src/reusable_button.c`. Both are independent of HAL/CMSIS, Scheduler, clocks, LCD and traffic modes. They allocate no memory and contain no mutable file-scope state. The application owns any number of contexts in static/local storage within available memory.

## Input and ownership

```c
typedef struct {
    void *context;
    bool (*read)(void *context);
} DigitalInput;
```

`read` returns the raw electrical level: true=HIGH, false=LOW. Button performs active-low/high interpretation. NULL `read` is rejected by initialization. A NULL context is allowed if that callback handles it. This interface has **no read-failure channel** and cannot diagnose disconnected inputs or distinguish failure from a legitimate level. Callbacks should be bounded, synchronous reads; their latency contributes to Update time.

`ButtonConfig` copies an input interface, `uint32_t hold_samples, repeat_samples`, `uint16_t debounce_samples`, `bool active_low, repeat_enabled`. `Button` embeds that config plus an eligible-held-poll counter, stable-sample counter, raw level, candidate/debounced pressed state, hold-generated and block flags, and an event mask. Fields are public for static allocation/diagnostics but private by convention. Callers supply valid storage and serialize access. Init can be repeated to cancel state; invalid Init leaves the object unchanged. Other calls require a valid initialized object. The input context must outlive all Updates using it; the original config object can go out of scope because it is copied.

No internal locks, ISR sampling, general thread safety or RTOS guarantees are provided. Update, state queries and event consumption belong to one serialized foreground owner. Different Button objects have independent processing state, though a deliberately shared input context has its own caller-managed concurrency/lifetime requirements.

## API

| API | Behavior |
|---|---|
| `bool Button_Init(self, config)` | Validate and copy config; initialize logically released, no events/hold/block. Does not read input. |
| `void Button_Update(self)` | Read exactly one raw sample, debounce, generate events and update hold/repeat state. O(1), no catch-up loop. |
| `bool Button_IsPressed(const self)` | Non-destructive debounced state query; not an instantaneous electrical read. |
| `uint8_t Button_ConsumeEvent(self, mask)` | Return pending bits selected by mask and clear only those bits. Unknown bits/no pending event yield zero. |
| `void Button_ClearEvents(self)` | Clear pending events only; preserve state, debounce progression and hold progression. |
| `void Button_BlockUntilRelease(self)` | Clear events/hold progression; suppress all events until a stable released input is observed. Preserve debounce history and continue sampling. |

Configuration validation and limits:

- `debounce_samples`: 1..UINT16_MAX; zero is rejected.
- `hold_samples`: 0..UINT32_MAX eligible polls. Zero disables HOLD and requires repeat disabled.
- `repeat_samples`: 1..UINT32_MAX when repeat enabled; zero is rejected in that case.
- When repeat is disabled, `repeat_samples` is ignored and may be zero; HOLD still fires once if its threshold is positive.
- NULL self/config/input callback is rejected. Invalid pointer lifetimes or mutating configuration/context while updating are caller errors, not detectable input failures.

## Debounce and sample timing

The processor starts released, with candidate/history seeded released. An initially held input produces PRESS only after the configured stable pressed samples. A new raw polarity starts a candidate run at one; repeated identical samples saturate at the configured debounce count. A stable candidate changes the debounced state exactly once. Transient bounce cannot create a press until a complete stable run occurs; release is also debounced.

There is deliberately **no timestamp argument or HAL_GetTick call**: M3 retains sample-count semantics for debounce AND hold/repeat. One delayed invocation represents one sample, regardless of wall-clock delay. Held counters advance only on stable, unchanged pressed samples after the press transition; bounce pauses them. The first HOLD occurs after exactly `hold_samples` eligible calls, then REPEAT every `repeat_samples` eligible calls. Counters saturate before threshold evaluation and reset at emission; they do not wrap. No elapsed-time backlog is replayed. Timestamp wraparound is not applicable to this policy.

Nominal timing depends on the polling cadence; a fixed sample count cannot guarantee an exact physical debounce/hold duration. Use your application scheduler/loop to call Update. The library does not depend on M1 SoftwareTimer or M2 Scheduler. Changing to an elapsed-millisecond policy would be a separate behavior decision.

## Events and blocking

Events are independent bits: PRESS=1, RELEASE=2, HOLD=4, REPEAT=8. Pending events **coalesce**, not queue/count. Repeated occurrences of one type before consumption produce one bit. HOLD and REPEAT can both be pending, representing one initial hold and at least one repeat. Debounced release cancels pending HOLD/REPEAT and resets their progression; it preserves a pending PRESS. Unconsumed PRESS and RELEASE may coexist. This preserves legacy action semantics while offering optional release events to new consumers.

ClearEvents does not release a physically held button or restart its hold threshold. BlockUntilRelease is stronger: it also resets hold progression and suppresses PRESS/HOLD/REPEAT/RELEASE until release qualifies under ongoing debounce. Once unblocked, a fresh debounced press is accepted. Blocking one instance does not alter another. Because history is retained, an already-stable released input can unblock on the very next matching sample; it does not always require three *new* samples after the block call.

```mermaid
stateDiagram-v2
    [*] --> Released: Init / released history
    Released --> Pressed: stable press / latch PRESS
    Pressed --> Held: eligible hold_samples / latch HOLD
    Held --> Held: repeat enabled, repeat_samples / latch REPEAT
    Pressed --> Released: stable release / cancel hold-repeat, latch RELEASE
    Held --> Released: stable release / cancel hold-repeat, latch RELEASE
    Released --> Blocked: BlockUntilRelease / clear events
    Pressed --> Blocked: BlockUntilRelease / clear events
    Held --> Blocked: BlockUntilRelease / clear events
    Blocked --> Blocked: sample/debounce, no events
    Blocked --> Released: stable release / no event
```

Candidate debounce progresses alongside these conceptual states. ClearEvents is an event-only operation in any state, not a state transition. Hold disabled keeps the instance in Pressed until release.

## STM32 and legacy compatibility

`Core/Inc/digital_input_stm32.h` defines caller-owned `STM32DigitalInput { GPIO_TypeDef *port; uint16_t pin; }`. `DigitalInput_STM32(self)` returns an interface calling `HAL_GPIO_ReadPin`; NULL self/port or zero mask returns a NULL read callback for Init to reject. Keep port/mask stable throughout its consumers' lifetimes. No GPIO configuration or output abstraction is added.

`Core/Src/button.c` is now only an application-owned adapter with four Button contexts, four GPIO contexts and the original functions (`button_init`, `button_reading`, `is_button_pressed`, `is_button_pressed_hold`, `button_clear_all`). Pin mapping remains PA8, PA9, PC7, PB6, active-low with existing pull-ups. No `.ioc`/generated initialization or application task cadence changes were made. A single existing 10 ms app task still polls all four; no per-button tasks were added.

The old code compares counter `<100` then emits on the following eligible stable poll; after emission it assigns 50 and compares up to 100 again. Therefore exact legacy configuration is **debounce=3, initial HOLD=101 eligible polls, repeat=51 eligible polls**. On an uninterrupted 10 ms cadence, this is about 1010 ms after debounced press and 510 ms between repeats, not exactly 1000/500 ms. With an immediate continuously held startup press, PRESS is on poll 3 and HOLD on poll 104. Delayed polling or bounce stretches these times. M3 preserves this precise behavior rather than correcting an off-by-one as an architectural side effect.

Legacy pressed consumes PRESS only; legacy hold consumes both HOLD and REPEAT together and returns 0/1, matching the former shared latch. Legacy clear-all calls BlockUntilRelease on every instance, preserving PR #1 mode-transition suppression. Index >=4 returns zero. Priorities (BTN1 before confirm, simultaneous increment/decrement cancellation, Manual/Night single-press actions) remain exclusively in unchanged FSMs. No second production debounce algorithm is retained.

```mermaid
flowchart LR
    App[Unchanged app task + FSMs] --> Legacy[Core/button.c: four instances + legacy API]
    Legacy --> Button[Libraries/Button: debounce/events/hold/block]
    Button --> Input[Libraries/DigitalInput: raw read interface]
    Input -. injected callback .-> Port[Core/digital_input_stm32.c]
    Port --> HAL[HAL_GPIO_ReadPin / original board pins]
    Loop[Host loop or optional M2 Scheduler] --> Button
```

On ARM, Button=32 B (including copied config), ButtonConfig=20 B, DigitalInput=8 B and GPIO context=8 B. The four-button adapter owns 128 B of Button objects and 32 B of GPIO contexts. Full firmware/alignment/compatibility costs and test evidence are in [M3 verification](../../docs/m3-verification.md).

## Standalone use and examples

```c
bool simulated_level = true;
/* Callback implementation returns the bool from its context. */
Button button;
ButtonConfig config = {
    { &simulated_level, read_level }, 101, 51, 3, true, true
};
if (!Button_Init(&button, &config)) { /* Reject bad configuration. */ }
/* On each foreground poll: */
Button_Update(&button);
if (Button_ConsumeEvent(&button, BUTTON_EVENT_PRESS)) { /* One action. */ }
```

Complete executable example defines `read_level` and simulates two contexts with active-low/high polarity, different debounce/hold/repeat counts, press/release and blocking:

```sh
gcc -std=c99 -pedantic -Wall -Wextra -Werror -ILibraries/Button/Inc -ILibraries/DigitalInput/Inc Libraries/Button/examples/standalone.c Libraries/Button/Src/reusable_button.c -o button_example
./button_example
python tests/run_tests.py
```

On Windows run `button_example.exe`. `examples/scheduler_poll.c` additionally demonstrates one M2 Scheduler task polling two objects; add `-ILibraries/Scheduler/Inc` and compile `Libraries/Scheduler/Src/reusable_scheduler.c` to run it. Its no-op critical hooks are for single-threaded hosts only. The direct Button tests/example require no Scheduler, Timer, Core, HAL or CMSIS include path. CubeIDE source roots exclude example mains.
