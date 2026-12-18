// Copyright (c) 2026 KT Elektronik GmbH
// SPDX-License-Identifier: EPL-2.0
#include "forte/io/mapper/safe_io_handle.h"
#include "forte/util/devlog.h"
namespace forte::io {
  std::array<std::atomic<SafeIOHandle *>, SafeIOHandle::MAX_HANDLES> SafeIOHandle::sHandles{};
  SafeIOHandle::SafeIOHandle(IODeviceController &paController,
                             IOMapper::Direction paDirection,
                             CIEC_ANY::EDataTypeID paType) :
      IOHandle(paController, paDirection, paType) {
    registerHandle();
  }
  SafeIOHandle::~SafeIOHandle() {
    unregisterHandle();
  }
  void SafeIOHandle::registerHandle() noexcept {
    for (auto &slot : sHandles) {
      SafeIOHandle *expected = nullptr;
      if (slot.compare_exchange_strong(expected, this, std::memory_order_acq_rel, std::memory_order_relaxed)) {
        return;
      }
    }
    DEVLOG_ERROR("[SafeIOHandle] Registry full (MAX_HANDLES=%zu)\n", MAX_HANDLES);
  }
  void SafeIOHandle::unregisterHandle() noexcept {
    for (auto &slot : sHandles) {
      SafeIOHandle *expected = this;
      if (slot.compare_exchange_strong(expected, nullptr, std::memory_order_acq_rel, std::memory_order_relaxed)) {
        return;
      }
    }
  }
  void SafeIOHandle::forceAllSafe() noexcept {
    for (auto &slot : sHandles) {
      SafeIOHandle *const handle = slot.load(std::memory_order_acquire);
      if (handle != nullptr && handle->hasSafeState()) {
        handle->forceSafe();
      }
    }
  }
  void SafeIOHandle::onObserverDetach(IOObserver &paObserver) {
    (void) paObserver;
    if (isOutput() && mHasSafeState) {
      forceSafe();
    }
  }
} // namespace forte::io
