// Copyright (c) 2024, 2026 KT Elektronik GmbH
// SPDX-License-Identifier: EPL-2.0
#pragma once
#include "forte/io/device/io_controller.h"
#include "forte/io/mapper/io_handle.h"
#include "forte/extevhan.h"
#include "forte/arch/forte_sync.h"
#include "forte/util/criticalregion.h"
#include <IOHandleDescriptor.h>
#include <array>
#include <cstdint>
#include <span>
#include <string>
namespace forte {
  class FORTE_ZephyrIOBase;
}
class IODeviceController final : public forte::io::IODeviceController,
                                 public forte::RegisterExternalEventHandler<IODeviceController> {
  public:
    using HandleDescriptor = forte::io::IODeviceController::HandleDescriptor;
    using IOMapper = forte::io::IOMapper;
    using IOHandle = forte::io::IOHandle;
    struct PinRequest {
        int32_t ctrlId{0};
        int32_t pin{0};
        forte::StringId portName{};
    };
    explicit IODeviceController(forte::CDeviceExecution &paDeviceExecution);
    ~IODeviceController() override;
    struct Config : forte::io::IODeviceController::Config {
        unsigned int updateInterval = 0;
    };
    IOHandle *createIOHandle(HandleDescriptor &paHandleDescriptor) override;
    void setConfig(struct forte::io::IODeviceController::Config *paConfig) override;
    void handleChangeEvent(IOHandle *paHandle) override;
    std::string claimPins(const forte::FORTE_ZephyrIOBase &paOwner, std::span<const PinRequest> paRequests);
    void releaseMyPins();

  protected:
    void onAliveChanged(bool paNewValue) override {
      (void) paNewValue;
      mUpdateSema.inc();
    }
    const char *init() override {
      return nullptr;
    }
    void runLoop() override;
    void deInit() override {
      releaseMyPins();
      mHasPolledInputs = false;
      mUpdateSema.inc();
    }
    bool isHandleValueEqual(IOHandle &paHandle) override;
    static constexpr size_t cgMaxPinClaims = 64;
    struct PinClaim {
        const IODeviceController *ctrl{nullptr};
        const forte::FORTE_ZephyrIOBase *owner{nullptr};
        int32_t ctrlId{0};
        int32_t pin{0};
        forte::StringId portName{};
    };
    static std::array<PinClaim, cgMaxPinClaims> smPinClaims;
    static forte::arch::CSyncObject smPinClaimMutex;
    struct Config mConfig;
    forte::arch::CSemaphore mUpdateSema;
    bool mHasPolledInputs{false};
};
