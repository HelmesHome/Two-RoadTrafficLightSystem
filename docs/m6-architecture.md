# M6 ownership audit and migration plan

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
