# Zephyr RTOS Hardware I/O Module (`modules/zephyr`)

## Supported Peripherals
- **GPIO (`IX`/`QX`):** `led*`, `sw*`, and `digital-gpios` with ISR-safe `SafeIOHandle` fail-safe outputs.
- **ADC (`IW`), PWM (`QW`), WS2812 LED Strip (`QD`), QDEC (`ID`):** Oversampled ADC, safe-pulse PWM, RGB LED strips, and `DINT` quadrature encoders (`SENSOR_TRIG_DELTA` IRQ + polling fallback).

## Fail-Safe & Multi-App Pin Sharing
- **`ZephyrSafeIO_<BOARD>`:** Per-output `<PORT>_SAFE` and `<PORT>_SAFE_EN` packed into `SAFE_CFG`.
- **Modular IO & Pin-Conflict Guard:** Supports single IO resource + many app resources as well as disjoint multi-`ZephyrIO` pin claims with runtime `pinctrl_apply_state()` switching (`STATUS = "Pin conflict: <PortA> vs <OwnerFB>.<PortB>, ..."`).

## Watchdog Swap Supervisor (`Watchdog` / `ZephyrWDT`)
- **Armed-Once Swap Dead-Man Switch:** Once at least one `Watchdog` channel has been registered (`QI = TRUE`), stopping or deleting the last active `Watchdog` instance (e.g., when stopping or replacing a resource from 4diac IDE) automatically arms an internal supervisor channel for `SWAP_TIMEOUT` (default **5000 ms**). If no new `Watchdog` channel is registered before `SWAP_TIMEOUT` expires, the backend forces all `SafeIOHandle` outputs to their safe state and reboots the board. Set `WDT_DEV_MODE := TRUE` on `ZephyrIO_<BOARD>` to disarm the supervisor during interactive development.
