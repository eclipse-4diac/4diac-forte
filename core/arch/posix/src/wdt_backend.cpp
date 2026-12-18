// Copyright (c) 2026 KT Elektronik GmbH
// SPDX-License-Identifier: EPL-2.0
#include "forte/arch/wdt_backend.h"
#include "forte/io/mapper/safe_io_handle.h"
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <fcntl.h>
#include <mutex>
#include <thread>
#include <unistd.h>
namespace forte::wdt {
  namespace {
    constexpr size_t cgMaxChannels = 16;
    constexpr uint32_t cgMinTimeoutMs = 50U;
    constexpr uint32_t cgDefaultSwapTimeoutMs = 5000U;
    constexpr auto cgArbiterPoll = std::chrono::milliseconds(25);
    struct ChannelSlot {
        std::atomic<bool> active{false};
        std::atomic<uint32_t> timeoutMs{0};
        std::atomic<int64_t> deadlineMs{0};
    };
    std::array<ChannelSlot, cgMaxChannels> sSlots{};
    std::atomic<int> sActiveAppChannels{0};
    std::atomic<bool> sArmedOnce{false};
    std::atomic<int> sSupervisorChannel{-1};
    std::atomic<bool> sDevMode{false};
    std::atomic<uint32_t> sSwapTimeoutMs{cgDefaultSwapTimeoutMs};
    std::mutex sArbiterMutex;
    bool sMonitorStarted{false};
    int sHwFd{-1};
    int64_t nowMs() {
      return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
          .count();
    }
    void arbiterLoop() {
      while (true) {
        std::this_thread::sleep_for(cgArbiterPoll);
        const int64_t t = nowMs();
        bool anyActive = false;
        for (auto &slot : sSlots) {
          if (slot.active.load(std::memory_order_acquire)) {
            anyActive = true;
            if (t > slot.deadlineMs.load(std::memory_order_acquire)) {
              forte::io::SafeIOHandle::forceAllSafe();
              std::abort();
            }
          }
        }
        if (anyActive && sHwFd >= 0) {
          const char kick = 1;
          const ssize_t res = write(sHwFd, &kick, 1);
          (void) res;
        }
      }
    }
    void ensureArbiterLocked() {
      if (!sMonitorStarted) {
        sMonitorStarted = true;
        sHwFd = open("/dev/watchdog", O_WRONLY | O_CLOEXEC);
        std::thread(arbiterLoop).detach();
      }
    }
    int allocSlotLocked(const uint32_t paTimeoutMs) {
      for (size_t i = 0; i < cgMaxChannels; ++i) {
        if (!sSlots[i].active.load(std::memory_order_acquire)) {
          sSlots[i].timeoutMs.store(paTimeoutMs, std::memory_order_relaxed);
          sSlots[i].deadlineMs.store(nowMs() + static_cast<int64_t>(paTimeoutMs), std::memory_order_relaxed);
          sSlots[i].active.store(true, std::memory_order_release);
          return static_cast<int>(i);
        }
      }
      return -1;
    }
    void freeSlotLocked(const int paCh) {
      if (paCh >= 0 && static_cast<size_t>(paCh) < cgMaxChannels) {
        sSlots[static_cast<size_t>(paCh)].active.store(false, std::memory_order_release);
      }
    }
    void disarmSupervisorLocked() {
      const int sup = sSupervisorChannel.exchange(-1, std::memory_order_acq_rel);
      if (sup >= 0) {
        freeSlotLocked(sup);
      }
    }
  } // namespace
  int registerChannel(const uint32_t paTimeoutMs) {
    std::lock_guard<std::mutex> lock(sArbiterMutex);
    ensureArbiterLocked();
    disarmSupervisorLocked();
    const int ch = allocSlotLocked(paTimeoutMs);
    if (ch >= 0) {
      sActiveAppChannels.fetch_add(1, std::memory_order_acq_rel);
      sArmedOnce.store(true, std::memory_order_release);
    }
    return ch;
  }
  bool feedChannel(const int paChannelId) {
    if (paChannelId < 0 || static_cast<size_t>(paChannelId) >= cgMaxChannels) {
      return false;
    }
    auto &slot = sSlots[static_cast<size_t>(paChannelId)];
    if (!slot.active.load(std::memory_order_acquire)) {
      return false;
    }
    slot.deadlineMs.store(nowMs() + static_cast<int64_t>(slot.timeoutMs.load(std::memory_order_acquire)),
                          std::memory_order_release);
    return true;
  }
  void unregisterChannel(const int paChannelId) {
    std::lock_guard<std::mutex> lock(sArbiterMutex);
    freeSlotLocked(paChannelId);
    const int prev = sActiveAppChannels.fetch_sub(1, std::memory_order_acq_rel);
    if (prev <= 1) {
      sActiveAppChannels.store(0, std::memory_order_release);
      if (sArmedOnce.load(std::memory_order_acquire) && !sDevMode.load(std::memory_order_acquire) &&
          sSupervisorChannel.load(std::memory_order_acquire) < 0) {
        const uint32_t swapMs = sSwapTimeoutMs.load(std::memory_order_acquire);
        const int sup = allocSlotLocked(swapMs >= cgMinTimeoutMs ? swapMs : cgDefaultSwapTimeoutMs);
        if (sup >= 0) {
          sSupervisorChannel.store(sup, std::memory_order_release);
        }
      }
    }
  }
  void setDevMode(const bool paDevMode) {
    sDevMode.store(paDevMode, std::memory_order_release);
    if (paDevMode) {
      std::lock_guard<std::mutex> lock(sArbiterMutex);
      disarmSupervisorLocked();
    }
  }
  bool isDevMode() {
    return sDevMode.load(std::memory_order_acquire);
  }
  void setSwapTimeout(const uint32_t paTimeoutMs) {
    sSwapTimeoutMs.store(paTimeoutMs >= cgMinTimeoutMs ? paTimeoutMs : cgDefaultSwapTimeoutMs,
                         std::memory_order_release);
  }
  uint32_t getSwapTimeout() {
    return sSwapTimeoutMs.load(std::memory_order_acquire);
  }
} // namespace forte::wdt
