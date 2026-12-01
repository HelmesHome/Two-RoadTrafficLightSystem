# M5 — agreed scope

User clarification: Logger abstraction and ByteSink are excluded from M5. The existing uart_log implementation and application messages remain unchanged; this milestone does not remove logging from the controller.

Required work, on refactor/framework-development and Draft PR #4:

1. Verify the integrated M4 baseline, existing tests and ARM section sizes.
2. Add small portable I2CBus, Clock, initialization-only DelayProvider and paired-output interfaces, with dedicated STM32 adapters.
3. Extract an instance-owned DHT20 protocol driver; keep measurement scheduling and logs in the application adapter, with one authoritative measurement.
4. Extract LCD1602 encoding/init/cache/incremental refresh/backoff; keep traffic/environment formatting and message priority in the presenter.
5. Extract logical TrafficPair safety and preserve one GPIOB BSRR write through its atomic adapter.
6. Retain all earlier regression assertions, add independent device/adapter tests and a portable environmental-display example, build full firmware, and measure ARM resources.
7. Document synchronous HAL limits and hardware-pending status. Do not begin M6, redesign M1–M4, create a new branch/PR or merge main.

The uploaded M5 requirements otherwise remain applicable. Device callbacks contain no application scheduling, traffic display labels or logger dependencies. No Logger library, ByteSink or asynchronous log work will be added.
