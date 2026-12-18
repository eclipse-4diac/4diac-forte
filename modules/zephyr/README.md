# Zephyr RTOS Hardware I/O Module (`modules/zephyr`)

## Supported Peripherals
- **GPIO (`IX`/`QX`):** `led*`, `sw*`, and `digital-gpios` with ISR-safe `SafeIOHandle` fail-safe outputs.
- **ADC (`IW`), PWM (`QW`), WS2812 LED Strip (`QD`), QDEC (`ID`):** Oversampled ADC, safe-pulse PWM, RGB LED strips, and `DINT` quadrature encoders (`SENSOR_TRIG_DELTA` IRQ + polling fallback).

## Fail-Safe & Multi-App Pin Sharing
- **`ZephyrSafeIO_<BOARD>`:** Per-output `<PORT>_SAFE` and `<PORT>_SAFE_EN` packed into `SAFE_CFG`.
- **Modular IO & Pin-Conflict Guard:** Supports single IO resource + many app resources as well as disjoint multi-`ZephyrIO` pin claims with runtime `pinctrl_apply_state()` switching (`STATUS = "Pin conflict: <PortA> vs <OwnerFB>.<PortB>, ..."`).

