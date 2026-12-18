// Copyright (c) 2026 KT Elektronik GmbH
// SPDX-License-Identifier: EPL-2.0
#include "forte/arch/wdt_backend.h"
#include "forte/io/mapper/safe_io_handle.h"
#include "forte/util/devlog.h"
#include <zephyr/sys/atomic.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/reboot.h>
#include <zephyr/task_wdt/task_wdt.h>
namespace forte::wdt {
  namespace {
#if DT_HAS_ALIAS(watchdog0)
#define FORTE_WDT_NODE DT_ALIAS(watchdog0)
#elif DT_HAS_CHOSEN(zephyr_watchdog)
#define FORTE_WDT_NODE DT_CHOSEN(zephyr_watchdog)
#elif DT_NODE_EXISTS(DT_NODELABEL(wdt0))
#define FORTE_WDT_NODE DT_NODELABEL(wdt0)
#elif DT_NODE_EXISTS(DT_NODELABEL(wdog1))
#define FORTE_WDT_NODE DT_NODELABEL(wdog1)
#endif
    constexpr uint32_t cgMinTimeoutMs = 50U;
    constexpr uint32_t cgDefaultSwapTimeoutMs = 5000U;
    atomic_t sTaskWdtReady = ATOMIC_INIT(0);
    atomic_t sActiveAppChannels = ATOMIC_INIT(0);
    atomic_t sArmedOnce = ATOMIC_INIT(0);
    atomic_t sSupervisorChannel = ATOMIC_INIT(-1);
    atomic_t sDevMode = ATOMIC_INIT(0);
    atomic_t sSwapTimeoutMs = ATOMIC_INIT(cgDefaultSwapTimeoutMs);
    k_spinlock sWdtLock{};
    void wdtExpiryCallback(int paChannelId, void *paUserData) {
      ARG_UNUSED(paChannelId);
      ARG_UNUSED(paUserData);
      forte::io::SafeIOHandle::forceAllSafe();
      sys_reboot(SYS_REBOOT_COLD);
    }
    bool ensureTaskWdtInitialized() {
      if (atomic_get(&sTaskWdtReady)) {
        return true;
      }
      k_spinlock_key_t key = k_spin_lock(&sWdtLock);
      if (!atomic_get(&sTaskWdtReady)) {
        const struct device *hwWdt = nullptr;
#ifdef FORTE_WDT_NODE
        const struct device *const dev = DEVICE_DT_GET(FORTE_WDT_NODE);
        if (dev != nullptr && device_is_ready(dev)) {
          hwWdt = dev;
        }
#endif
        const int ret = task_wdt_init(hwWdt);
        if (ret < 0 && ret != -EALREADY) {
          k_spin_unlock(&sWdtLock, key);
          DEVLOG_ERROR("forte::wdt: task_wdt_init failed (%d)\n", ret);
          return false;
        }
        atomic_set(&sTaskWdtReady, static_cast<atomic_val_t>(true));
      }
      k_spin_unlock(&sWdtLock, key);
      return true;
    }
    void disarmSupervisorLocked() {
      const int sup = static_cast<int>(atomic_set(&sSupervisorChannel, static_cast<atomic_val_t>(-1)));
      if (sup >= 0) {
        task_wdt_delete(sup);
      }
    }
  } // namespace
  int registerChannel(const uint32_t paTimeoutMs) {
    if (!ensureTaskWdtInitialized()) {
      return -1;
    }
    k_spinlock_key_t key = k_spin_lock(&sWdtLock);
    disarmSupervisorLocked();
    const int ch = task_wdt_add(paTimeoutMs, wdtExpiryCallback, nullptr);
    if (ch >= 0) {
      static_cast<int>(atomic_inc(&sActiveAppChannels));
      atomic_set(&sArmedOnce, static_cast<atomic_val_t>(true));
    }
    k_spin_unlock(&sWdtLock, key);
    return ch;
  }
  bool feedChannel(const int paChannelId) {
    return paChannelId >= 0 && task_wdt_feed(paChannelId) == 0;
  }
  void unregisterChannel(const int paChannelId) {
    if (paChannelId < 0) {
      return;
    }
    k_spinlock_key_t key = k_spin_lock(&sWdtLock);
    task_wdt_delete(paChannelId);
    const int prev = static_cast<int>(atomic_dec(&sActiveAppChannels));
    if (prev <= 1) {
      atomic_set(&sActiveAppChannels, static_cast<atomic_val_t>(0));
      if (atomic_get(&sArmedOnce) && !atomic_get(&sDevMode) && atomic_get(&sSupervisorChannel) < 0) {
        const uint32_t swapMs = atomic_get(&sSwapTimeoutMs);
        const int sup =
            task_wdt_add(swapMs >= cgMinTimeoutMs ? swapMs : cgDefaultSwapTimeoutMs, wdtExpiryCallback, nullptr);
        if (sup >= 0) {
          atomic_set(&sSupervisorChannel, static_cast<atomic_val_t>(sup));
        }
      }
    }
    k_spin_unlock(&sWdtLock, key);
  }
  void setDevMode(const bool paDevMode) {
    atomic_set(&sDevMode, static_cast<atomic_val_t>(paDevMode));
    if (paDevMode) {
      k_spinlock_key_t key = k_spin_lock(&sWdtLock);
      disarmSupervisorLocked();
      k_spin_unlock(&sWdtLock, key);
    }
  }
  bool isDevMode() {
    return atomic_get(&sDevMode);
  }
  void setSwapTimeout(const uint32_t paTimeoutMs) {
    atomic_set(&sSwapTimeoutMs,
               static_cast<atomic_val_t>(paTimeoutMs >= cgMinTimeoutMs ? paTimeoutMs : cgDefaultSwapTimeoutMs));
  }
  uint32_t getSwapTimeout() {
    return atomic_get(&sSwapTimeoutMs);
  }
} // namespace forte::wdt
