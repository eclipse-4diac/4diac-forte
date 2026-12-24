# Cross-Platform Watchdog (`modules/wdt`)

- **`eclipse4diac::io::Watchdog`:** Multi-channel watchdog (`QI`, `DT`, `PAUSE_IN_DEBUG` -> `QO`, `DT_O`, `STATUS`) backed by platform implementations (`core/arch/*/wdt_backend.cpp` for Zephyr `task_wdt`, Linux/POSIX, and Win32) with `SafeIOHandle::forceAllSafe()` fail-safe output assertion on expiry.

## Deployment Swap Supervisor & Development Mode

- **Armed-Once Swap Dead-Man Switch:** Once at least one `Watchdog` channel has been registered (`QI = TRUE`), stopping or deleting the last active `Watchdog` instance (for example when stopping or replacing a resource from 4diac IDE) automatically arms an internal supervisor channel for `SWAP_TIMEOUT` (default **5000 ms**). If no new `Watchdog` channel is registered before `SWAP_TIMEOUT` expires, the backend forces all `SafeIOHandle` outputs to their safe state and reboots the target so an interrupted deployment cannot leave an unattended PLC unprotected.
- **Disabling During Interactive Development (`WDT_DEV_MODE`):** Set `WDT_DEV_MODE := TRUE` on your board's `ZephyrIO_<BOARD>` FB (or call `forte::wdt::setDevMode(true)`) to disarm the swap supervisor so resources can be stopped or deleted interactively without triggering a reboot.
