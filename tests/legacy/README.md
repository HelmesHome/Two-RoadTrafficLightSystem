# Historical adapter/integration targets

These are the M5 singleton application modules and thin compatibility adapters, moved out of production roots by M6. They are compiled only by historical adapter/system/differential tests. No tests/assertions have been removed. The test transport binding in device_io_compat provides the former default I2C bus; production composes its own explicit handle context. DHT20/LCD include this test-only declaration after relocation.

The original algorithms remain in the M1-M5 reusable libraries. Historical mode handlers are retained as a finite regression oracle, not a second production implementation to evolve. The composed application lives in Application and is checked directly against the committed M5 Git source by run_controller_differential.py, including the original 6259 observations and new device/scheduling faults. Keep future product changes in Application; update expected historical differences explicitly rather than silently changing this oracle.

Neither STM32CubeIDE configurations nor the firmware script include this directory. Firmware symbol checks reject the old callback bridge, timer/button pools, mode globals and singleton device objects. Independent library tests continue using their native APIs.
