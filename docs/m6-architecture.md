# M6 ownership audit and migration plan

M7 lifecycle addendum: [m7-verification.md](m7-verification.md) supersedes the administrative Start/Stop contract below with quiescent-only operations, explicit busy status and immediate output restoration. The M6 design/results remain a historical checkpoint.

Verified M5 baseline: a77f2f5309cf5195d208c9305084c3693c2c8837; clean working tree and remote PR #4 head agree. Main remains 3d948b23d4ccdc6a4b7c5af7f0f20fc82918609b. All M1-M5 tests, standalone examples, 6259 mode snapshots and ARM build pass before composition. Exact baseline ELF/map/log are retained in ignored build/m6-baseline. GNU text/data/bss 48124/588/2668; Flash estimate 48712; allocated SRAM 3248. Compiler remains Arm GCC9.3.1, Cortex-M3 Thumb softfloat GNU11 -O0 -g3, nano/nosys, section GC and float printf, unchanged linker script.

## Audit before application migration

| Existing mutable owner | Classification | Proposed owner |
|---|---|---|
| global red/green/amber | Controller | TrafficTiming in TrafficController |
| static mode_fsm, mode_context reason/previous | Controller | Embedded FSM and ModeContext; six static const descriptors remain shared immutable configuration |
| auto_state, count_TL1/count_TL2, phase_started_ms | Controller | AutomaticContext |
| man_state | Controller | ManualContext |
| tune_substate, draft_red/amber/green, edit_val, led_toggle, err_return_mode, err_can_auto_fix, err_reason_buf, pending_red/amber/green | Controller | TuningContext; preserve enums and separate active/draft/edit/candidate states |
| night_submode, blink_on | Controller | NightContext |
| sw_timers[5] | Controller / obsolete compatibility pool | Embedded timer array via native SoftwareTimer calls |
| app_buttons[4] | Controller / obsolete singleton pool | Embedded native Button array |
| button_inputs STM32 pin contexts | Board | Static board input contexts wired through DigitalInput |
| legacy_scheduler, task storage | Scheduler runtime | Explicit Scheduler and caller-owned task array in main |
| legacy callback bridge | Obsolete compatibility storage | No production use; native void* callbacks |
| application_sensor/display/traffic | Controller | Embedded native device contexts, one measurement authority |
| manual_notice, manual_notice_until | Controller presenter | TrafficPresenter |
| sensor/display/traffic configured flags | Obsolete lazy initialization | Explicit Init contract with one lifecycle |
| application_i2c and traffic_pins | Board | Explicit main-owned borrowed STM32 adapter contexts |
| app task/trigger/fetch registrations | Controller scheduling state | Controller owns task IDs; scheduler remains borrowed |
| hi2c1, htim2, huart2, GPIO registers | Board / generated | Existing hardware objects, unchanged mappings/settings |
| UART formatting buffer and messages | Application diagnostics | Existing uart_log, no Logger/ByteSink abstraction |

Migration order: declare ownership/configuration -> context-bind separate mode modules and shared descriptors -> native timer/button/device/presenter calls -> native context callbacks and transactional registration -> main composition -> isolate historical adapters -> differential/isolation/failure regressions -> ARM memory/symbol evaluation. Each checkpoint is committed independently. No scheduler/FSM/library redesign or timing-policy simplification.

Historical integration/adapter sources will live only in tests/legacy with their assertions retained. They will not be firmware source roots. The composed application remains application-specific; reusable M1-M5 libraries remain independently usable. Logger is excluded. No M7 work begins before M6 verification.

## Final composition

```mermaid
flowchart TD
    Main[STM32 main: composition root] --> Board[Borrowed board contexts: I2C1 / GPIOB / four input pins]
    Main --> Runtime[Scheduler + ten caller-owned task slots]
    Main --> Controller[TrafficController: one instance]
    TIM2[TIM2 ISR: 10 ms] -->|UpdateISR only| Runtime
    Runtime -->|native void* callbacks| Controller
    Runtime --> Heartbeat[Board heartbeat: 50 ticks]
    Controller --> Mode[Authoritative FSM + six shared immutable descriptors]
    Mode --> States[Automatic / Manual / Tuning / Night contexts]
    Controller --> Timers[Five SoftwareTimer instances]
    Controller --> Buttons[Four Button instances]
    Controller --> Sensor[DHT20Device]
    Controller --> Presenter[Instance presenter + LCD1602Device]
    Controller --> Output[TrafficPair]
    Board --> Sensor
    Board --> Presenter
    Board --> Output
```

The seven source modules in `Application/Src` are application-specific composition, not a generic device library: controller lifecycle/runtime callbacks, mode coordination, Automatic, Manual, Tuning, Night and presenter. Context-bound handlers preserve the prior algorithms, branches and formatting. The M1-M5 libraries are unchanged and independently reusable. Historical mode implementations/adapters are isolated in `tests/legacy` as an oracle, with their original assertions retained; they are not firmware source roots.

`TrafficController` owns active TrafficTiming, the generic mode FSM/reason context, AutomaticContext, ManualContext, TuningContext, NightContext, TrafficPresenter, five SoftwareTimers, four Buttons, sensor, display, pair output, copied Clock, borrowed Scheduler pointer, task IDs, init results and lifecycle flags. Current mode is derived solely from the shared descriptor pointer. There is no production system_mode projection or independently writable numeric mode variable. Native device APIs provide access to their owned contexts; there is no global measurement projection.

## Public API and contract

Header: `Application/Inc/traffic_controller.h`. Start with `TrafficController instance = TRAFFIC_CONTROLLER_INITIALIZER`. The exposed fields support allocation and read-only diagnostics; they are private by convention. Do not move/copy a configured controller: its FSM context and registered callbacks retain its address. Borrowed interface contexts and Scheduler/storage must outlive it. One serialized foreground owner per controller, with the Scheduler's one tick ISR, is the supported model. Separate controllers may use separate runtimes and mock dependencies; sharing mutable physical pins or fixed-address sensors is not an isolation mechanism.

| API | Contract |
|---|---|
| `TrafficController_DefaultConfig()` | Return existing 5/3/2 timing, 0x38/0x21 addresses, 3/2 ms timeouts, 500 ms retry, active-low three-sample/101-hold/51-repeat buttons and 10 ms poll contract; dependencies must be supplied. |
| `TrafficController_Init(self, config)` | Validate before I/O/state mutation; copy interfaces, initialize every owned context, perform startup I/O, enter Auto once and queue environment text. Requires zeroed quiescent storage and disabled scheduling/tick ISR. Recursive/repeated Init returns TC_ALREADY_INITIALIZED without resetting a live instance. Invalid config returns TC_INVALID. Recoverable sensor/display communication failures are recorded separately and do not stop valid traffic control. |
| `TrafficController_Start(self)` | Register app 0/1 and sensor trigger 5/400 native callbacks on borrowed runtime. Both registrations succeed before started=true. Failure deletes any partial registration, commands all-red and returns TC_TASK_FAILURE, preserving unrelated tasks and permitting retry. Repeated Start returns TC_ALREADY_STARTED. |
| `TrafficController_Update(self)` | Sample all timers once, sample each button once, dispatch mode policy, refresh environmental presentation unless Error Wait owns it, then perform at most one LCD cursor+character service. May be called directly without Start for manual driving at the required cadence. Recursive Update latches TC_FAULT/all-red. |
| `TrafficController_Stop(self)` | Delete only owned app/trigger/fetch IDs, cancel pending measurement, clear IDs/started, command all-red. Safe to repeat and after a latched fault. Does not reset phases/configuration/timers; a later successful Start resumes sampling with existing delayed-update policy. Direct Update is still an explicit driving operation. |
| `TrafficController_GetMode/GetTiming` | Read-only mode number and borrowed const active timing view. NULL mode query returns 0; timing query returns NULL when not initialized. |
| `TrafficController_Transition(self, destination, reason)` | Existing adjacency/retry/rollback/correction/reentry validation; only tuning supports explicit same-mode reentry. Nested entry/exit transitions are rejected. Invalid requests or lifecycle failure latch all-red/fault. A transition never implicitly executes destination Update; application global/tuning dispatch preserves the former same-invocation distinction. |
| `TrafficController_Task/SensorTrigger/SensorFetch(void*)` | Type-correct native Scheduler callbacks borrowing the actual controller. Sensor callbacks require started/nonfaulted state; Fetch clears its one-shot ID, delegates protocol and logs existing diagnostics. Trigger registration failure cancels pending and records one error. |

TC_NOT_INITIALIZED covers driving/starting unavailable storage; TC_FAULT is latched until quiescent reconstruction. There is no implicit reset or fault rollback. Stop removes outstanding registrations before storage can be reconstructed. The portable application never calls or assumes non-returning Error_Handler. Firmware main handles failed Init/Start/Dispatch or a latched controller fault using its existing all-red fatal loop. A callback attempting prohibited reentry cannot leave a stale green command cache: pair safety is reasserted after it returns. Init uses the lifecycle-busy flag to reject recursive construction through dependency callbacks.

The config is copied into the relevant owners, not stored as a redundant full object. Input, bus, output and clock contexts are borrowed; initialization DelayProvider is used immediately, not retained. Scheduler must already be initialized, with matching ten ms ticks. Hold/repeat are sample counts, so physical durations still depend on actual poll cadence. Callback latency contributes to foreground timing. No global current-controller pointer or service locator exists.

## Initialization and execution sequence

1. Main preserves Cube hardware initialization and pin mappings. GPIOB is latched all-red before HAL_GPIO_Init enables its outputs, using the single-write board adapter without creating a second logical TrafficPair instance.
2. Main initializes a static Scheduler/ten slots with existing PRIMASK hooks, then constructs board I2C/output/input contexts and configures the static controller.
3. Controller Init configures native components, commands all-red, initializes/clears LCD with existing delays, probes/calibrates DHT20 and logs its result, enters Auto Red/Green once and queues environmental text. No scheduled execution occurs during this sequence.
4. Start registers native app and trigger callbacks transactionally. Main separately registers native heartbeat at 0/50, emits the existing Ready message, then starts TIM2 interrupts. Device communication failures are recoverable; essential composition/registration failures use all-red.
5. TIM2 calls only Scheduler_UpdateISR on the explicitly owned runtime; delta-list dispatch remains foreground. App callback uses the controller pointer; trigger runs at five ticks then every 400; fetch is a ten-tick one-shot (>80 ms conversion contract).
6. Each app invocation samples timers before buttons, then mode work, presentation guard and bounded LCD service. Internal Auto/Manual phases and tuning/Night substates remain enum state machines. Only the six top-level descriptors use the generic engine.

Heartbeat registration now follows the app/trigger transaction. Numeric allocation order of opaque Scheduler IDs can therefore differ; IDs remain stable within each registration/instance and are not application mode authority. The trigger is part of successful Start rather than silently proceeding without it on a partial registration failure. This explicit startup-failure policy is tested for full and partial capacity and retry. Normal delay/period/release policies and all user-facing controls remain unchanged.

Remaining mutable production owners are explicit: main's controller, runtime Scheduler/task array, board_i2c/board_outputs/board_inputs, generated hi2c1/htim2/huart2 and HAL runtime state. The application source modules have no mutable file-scope object. Six mode descriptors are shared immutable Flash configuration. The existing uart_log function remains application diagnostics; only its unnecessary main.h dependency moved from header to source so portable application tests can supply the existing function stub. UART formatting/transmission behavior is unchanged; there is no Logger/ByteSink/UART abstraction.

See [M6 verification and resources](m6-verification.md) for tests, file migration, exact target costs and remaining limits. Hardware verification remains pending. M7 has not started.
