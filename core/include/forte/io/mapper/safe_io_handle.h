// Copyright (c) 2026 KT Elektronik GmbH
// SPDX-License-Identifier: EPL-2.0
#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include "forte/io/mapper/io_handle.h"
namespace forte::io {
  class SafeIOHandle : public IOHandle {
    public:
      static constexpr size_t MAX_HANDLES = 64;
      SafeIOHandle(IODeviceController &paController, IOMapper::Direction paDirection, CIEC_ANY::EDataTypeID paType);
      ~SafeIOHandle() override;
      void setHasSafeState(bool paHasSafeState) {
        mHasSafeState = paHasSafeState;
      }
      bool hasSafeState() const {
        return mHasSafeState;
      }
      virtual void forceSafe() = 0;
      static void forceAllSafe() noexcept;

    protected:
      void registerHandle() noexcept;
      void unregisterHandle() noexcept;
      void onObserverDetach(IOObserver &paObserver) override;

    private:
      static std::array<std::atomic<SafeIOHandle *>, MAX_HANDLES> sHandles;
      bool mHasSafeState{false};
  };
} // namespace forte::io
