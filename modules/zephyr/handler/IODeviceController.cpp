/************************************************************************************
 Copyright (c) 2024 KT Elektronik GmbH
 This program and the accompanying materials are made available under the
 terms of the Eclipse Public License 2.0 which is available at
 http://www.eclipse.org/legal/epl-2.0.

 SPDX-License-Identifier: EPL-2.0

 Contributors:
  Dirk Kaar - initial API and implementation and/or initial documentation
 ************************************************************************************/

#include "IODeviceController.h"
#include "forte/ZephyrIOBase.h"
#include <IOHandleGPIODescriptor.h>
#include <IOHandleADCDescriptor.h>
#include <IOHandlePWMDescriptor.h>
#include <IOHandleLEDStripDescriptor.h>
#include <IOHandleQDECDescriptor.h>
#include <IOHandleGPIO.h>
#include <IOHandleADC.h>
#include <IOHandlePWM.h>
#include <IOHandleLEDStrip.h>
#include <IOHandleQDEC.h>

using namespace forte;
namespace {
  constexpr uint64_t cgNsPerMs = 1000000ULL;
}

IODeviceController::IODeviceController(CDeviceExecution &paDeviceExecution) :
    forte::io::IODeviceController(paDeviceExecution) {
}

IODeviceController::~IODeviceController() {
  DEVLOG_INFO("IODeviceController dtor\n");
  end();
}

IODeviceController::IOHandle *IODeviceController::createIOHandle(HandleDescriptor &paHandleDescriptor) {
  auto desc = static_cast<IOHandleDescriptor &>(paHandleDescriptor);
  IOHandle *handle;
  switch (desc.mType) {
    case IOHandleDescriptor::Gpio: {
      auto gpioDesc = static_cast<IOHandleGPIODescriptor &>(paHandleDescriptor);
      auto *gpioHandle = new IOHandleGPIO(*this, gpioDesc.mDirection, gpioDesc.getGpioSpec(), gpioDesc.getFlags());
      if (gpioHandle != nullptr && gpioDesc.mDirection == forte::io::IOMapper::Out) {
        gpioHandle->setSafeState(gpioDesc.hasSafeState(), gpioDesc.getSafeValue());
      }
      handle = gpioHandle;
      break;
    }
    case IOHandleDescriptor::Adc: {
      auto adcDesc = static_cast<IOHandleADCDescriptor &>(paHandleDescriptor);
      handle = new IOHandleADC(*this, adcDesc.getAdcSpec());
      if (handle != nullptr) {
        mHasPolledInputs = true;
      }
      break;
    }
    case IOHandleDescriptor::Pwm: {
      auto pwmDesc = static_cast<IOHandlePWMDescriptor &>(paHandleDescriptor);
#ifdef CONFIG_PINCTRL
      if (pwmDesc.getPinctrl() != nullptr) {
        (void) pinctrl_apply_state(pwmDesc.getPinctrl(), PINCTRL_STATE_DEFAULT);
      }
#endif
      auto *pwmHandle = new IOHandlePWM(*this, pwmDesc.mId, pwmDesc.getPwmSpec());
      if (pwmHandle != nullptr) {
        pwmHandle->setSafeState(pwmDesc.hasSafeState(), pwmDesc.getSafePulseNs());
      }
      handle = pwmHandle;
      break;
    }
    case IOHandleDescriptor::Qdec: {
      auto qdecDesc = static_cast<IOHandleQDECDescriptor &>(paHandleDescriptor);
#ifdef CONFIG_PINCTRL
      if (qdecDesc.getPinctrl() != nullptr) {
        (void) pinctrl_apply_state(qdecDesc.getPinctrl(), PINCTRL_STATE_DEFAULT);
      }
#endif
      auto *qdecHandle = new IOHandleQDEC(*this, qdecDesc.getQdecDev());
      if (qdecHandle != nullptr && !qdecHandle->isIrqDriven()) {
        mHasPolledInputs = true;
      }
      handle = qdecHandle;
      break;
    }
    case IOHandleDescriptor::LedStrip: {
      auto stripDesc = static_cast<IOHandleLEDStripDescriptor &>(paHandleDescriptor);
      handle = new IOHandleLEDStrip(*this, stripDesc.getStripDev(), stripDesc.getChainLength());
      break;
    }
    default:
      DEVLOG_ERROR("IODeviceController::createIOHandle: unsupported HandleType.\n");
      handle = nullptr;
      break;
  }
  return handle;
}

void IODeviceController::setConfig(struct forte::io::IODeviceController::Config *paConfig) {
  DEVLOG_INFO("IODeviceController::setConfig\n");
  if (isAlive()) {
    DEVLOG_ERROR("IODeviceController::setConfig: Cannot change configuration while running.\n");
    return;
  }
  mConfig = *static_cast<Config *>(paConfig);
}

std::array<IODeviceController::PinClaim, IODeviceController::cgMaxPinClaims> IODeviceController::smPinClaims{};
forte::arch::CSyncObject IODeviceController::smPinClaimMutex;
std::string IODeviceController::claimPins(const forte::FORTE_ZephyrIOBase &paOwner,
                                          const std::span<const PinRequest> paRequests) {
  forte::util::CCriticalRegion lock(smPinClaimMutex);
  for (auto &c : smPinClaims) {
    if (c.ctrl == this) {
      c = PinClaim{};
    }
  }
  std::string conflicts;
  size_t freeSlots = 0;
  for (const auto &c : smPinClaims) {
    if (c.ctrl == nullptr) {
      ++freeSlots;
    }
  }
  for (size_t i = 0; i < paRequests.size(); ++i) {
    const auto &req = paRequests[i];
    for (const auto &c : smPinClaims) {
      if (c.ctrl != nullptr && c.ctrlId == req.ctrlId && c.pin == req.pin) {
        if (!conflicts.empty()) {
          conflicts += ", ";
        }
        conflicts += req.portName.data();
        conflicts += " vs ";
        conflicts += c.owner->getInstanceName();
        conflicts += ".";
        conflicts += c.portName.data();
      }
    }
    for (size_t j = 0; j < i; ++j) {
      if (paRequests[j].ctrlId == req.ctrlId && paRequests[j].pin == req.pin) {
        if (!conflicts.empty()) {
          conflicts += ", ";
        }
        conflicts += req.portName.data();
        conflicts += " vs ";
        conflicts += paRequests[j].portName.data();
      }
    }
  }
  if (!conflicts.empty()) {
    return conflicts;
  }
  if (paRequests.size() > freeSlots) {
    return "Pin claim table full";
  }
  size_t reqIdx = 0;
  for (auto &c : smPinClaims) {
    if (c.ctrl == nullptr && reqIdx < paRequests.size()) {
      c = PinClaim{this, &paOwner, paRequests[reqIdx].ctrlId, paRequests[reqIdx].pin, paRequests[reqIdx].portName};
      ++reqIdx;
    }
  }
  return {};
}
void IODeviceController::releaseMyPins() {
  forte::util::CCriticalRegion lock(smPinClaimMutex);
  for (auto &c : smPinClaims) {
    if (c.ctrl == this) {
      c = PinClaim{};
    }
  }
}

void IODeviceController::handleChangeEvent(IOHandle *paHandle) {
  (void) paHandle;
  mUpdateSema.inc();
}

void IODeviceController::runLoop() {
  DEVLOG_INFO("IODeviceController::runLoop\n");
  while (isAlive()) {
    if (mHasPolledInputs && mConfig.updateInterval > 0) {
      const auto updateIntvl_ns = mConfig.updateInterval * 1000000ULL; // update interval ms to ns
      mUpdateSema.timedWait(updateIntvl_ns);
    } else {
      mUpdateSema.waitIndefinitely();
    }
    if (!isAlive()) {
      break;
    }

    checkForInputChanges();

    if (hasError()) {
      break;
    }
  }
  DEVLOG_INFO("IODeviceController::runLoop done\n");
}

bool IODeviceController::isHandleValueEqual(IOHandle &paHandle) {
  switch (paHandle.getIOHandleDataType()) {
    case CIEC_ANY::e_BOOL: return static_cast<IOHandleGPIO &>(paHandle).equal(); break;
    case CIEC_ANY::e_DINT: return paHandle.isInput() && static_cast<IOHandleQDEC &>(paHandle).equal();
    case CIEC_ANY::e_DWORD: return paHandle.isInput() && static_cast<IOHandleADC &>(paHandle).equal(); break;
    default: return false; break;
  }
}
