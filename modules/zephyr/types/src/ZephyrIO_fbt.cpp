/*************************************************************************
 *** Copyright (c) 2024, 2026 KT Elektronik GmbH
 ***
 *** This program and the accompanying materials are made
 *** available under the terms of the Eclipse Public License 2.0
 *** which is available at https://www.eclipse.org/legal/epl-2.0/
 ***
 *** SPDX-License-Identifier: EPL-2.0
 *************************************************************************/

#include "forte/ZephyrIO_fbt.h"

#include <IOHandleADCDescriptor.h>
#include <IOHandleGPIODescriptor.h>
#include <IOHandlePWMDescriptor.h>
#include <IOHandleLEDStripDescriptor.h>
#include <IOHandleQDECDescriptor.h>
#include "IODeviceController.h"
#include <vector>
#include "forte/arch/wdt_backend.h"

using namespace std::literals;
using namespace forte::literals;

namespace forte {
  namespace {
    constexpr int64_t cgDefaultUpdateIntervalNs = 40000000LL;
    constexpr int64_t cgDefaultSwapTimeoutNs = 5000000000LL;
    constexpr size_t cgUpdateIntervalOffset = 0;
    constexpr size_t cgSafeCfgOffset = 1;
    constexpr size_t cgWdtDevModeOffset = 2;
    constexpr size_t cgSwapTimeoutOffset = 3;
    constexpr int64_t cgMinSwapTimeoutMs = 50;
    constexpr uint32_t cgDefaultSwapTimeoutMs = 5000U;
    const auto cEventInputNames = std::array{"INIT"_STRID};
    const auto cEventInputTypeIds = std::array{"EInit"_STRID};
    const auto cEventOutputNames = std::array{"INITO"_STRID, "IND"_STRID};
    const auto cEventOutputTypeIds = std::array{"EInit"_STRID, "Event"_STRID};
    const auto cDataOutputNames = std::array{"QO"_STRID, "STATUS"_STRID};

#include "forte_zephyr_io_gen.inc"

    constexpr std::string_view TypeHash = kGeneratedTypeHash;

    const SFBInterfaceSpec cFBInterfaceSpec = {
        .mEINames = cEventInputNames,
        .mEITypeNames = cEventInputTypeIds,
        .mEONames = cEventOutputNames,
        .mEOTypeNames = cEventOutputTypeIds,
        .mDINames = cDataInputNames,
        .mDONames = cDataOutputNames,
        .mDIONames = {},
        .mSocketNames = {},
        .mPlugNames = {},
    };
  } // namespace

  DEFINE_FIRMWARE_FB(FORTE_ZephyrIO, kGeneratedTypeNameId, TypeHash)

  FORTE_ZephyrIO::FORTE_ZephyrIO(const StringId paInstanceNameId, CFBContainer &paContainer) :
      FORTE_ZephyrIOBase(paContainer, cFBInterfaceSpec, paInstanceNameId),
      mPortIds(kNumIOPorts),
      mPortIdConns(kNumIOPorts, nullptr),
      var_QI(0_BOOL),
      var_UpdateInterval(CIEC_TIME(cgDefaultUpdateIntervalNs)),
      var_WDT_DEV_MODE(0_BOOL),
      var_SWAP_TIMEOUT(CIEC_TIME(cgDefaultSwapTimeoutNs)),
      var_QO(0_BOOL),
      var_STATUS(""_STRING),
      conn_INITO(*this, 0),
      conn_IND(*this, 1),
      conn_QI(nullptr),
      conn_UpdateInterval(nullptr),
      conn_SAFE_CFG(nullptr),
      conn_WDT_DEV_MODE(nullptr),
      conn_SWAP_TIMEOUT(nullptr),
      conn_QO(*this, 0, var_QO),
      conn_STATUS(*this, 1, var_STATUS) {
    static CIEC_ZephyrSafeIO sDefaultSafeCfg;
    mSafeCfg = &sDefaultSafeCfg;
  }

  void FORTE_ZephyrIO::setInitialValues() {
    CFunctionBlock::setInitialValues();
    var_QI = 0_BOOL;
    for (auto &id : mPortIds) {
      id = ""_STRING;
    }
    var_UpdateInterval = CIEC_TIME(cgDefaultUpdateIntervalNs);
    if (mSafeCfg != nullptr) {
      mSafeCfg->setValue(CIEC_ZephyrSafeIO());
    }
    var_WDT_DEV_MODE = 0_BOOL;
    var_SWAP_TIMEOUT = CIEC_TIME(cgDefaultSwapTimeoutNs);
    var_QO = 0_BOOL;
    var_STATUS = ""_STRING;
  }

  void FORTE_ZephyrIO::readInputData(const TEventID paEIID) {
    if (paEIID == scmEventINITID) {
      readData(0, var_QI, conn_QI);
      for (size_t i = 0; i < kNumIOPorts; ++i) {
        readData(FORTE_ZephyrIOBase::initialDIOffset + i, mPortIds[i], mPortIdConns[i]);
      }
      readData(FORTE_ZephyrIOBase::initialDIOffset + kNumIOPorts, var_UpdateInterval, conn_UpdateInterval);
      if (mSafeCfg != nullptr) {
        readData(FORTE_ZephyrIOBase::initialDIOffset + kNumIOPorts + cgSafeCfgOffset, *mSafeCfg, conn_SAFE_CFG);
      }
      readData(FORTE_ZephyrIOBase::initialDIOffset + kNumIOPorts + cgWdtDevModeOffset, var_WDT_DEV_MODE,
               conn_WDT_DEV_MODE);
      readData(FORTE_ZephyrIOBase::initialDIOffset + kNumIOPorts + cgSwapTimeoutOffset, var_SWAP_TIMEOUT,
               conn_SWAP_TIMEOUT);
    }
  }

  void FORTE_ZephyrIO::writeOutputData(const TEventID paEIID) {
    if (paEIID == scmEventINITOID || paEIID == scmEventINDID) {
      writeData(kTotalDataInputs, var_QO, conn_QO);
      writeData(kTotalDataInputs + 1, var_STATUS, conn_STATUS);
    }
  }

  CIEC_ANY *FORTE_ZephyrIO::getDI(const size_t paIndex) {
    if (paIndex == 0) {
      return &var_QI;
    }
    if (paIndex >= FORTE_ZephyrIOBase::initialDIOffset && paIndex < FORTE_ZephyrIOBase::initialDIOffset + kNumIOPorts) {
      return &mPortIds[paIndex - FORTE_ZephyrIOBase::initialDIOffset];
    }
    if (paIndex == FORTE_ZephyrIOBase::initialDIOffset + kNumIOPorts) {
      return &var_UpdateInterval;
    }
    if (paIndex == FORTE_ZephyrIOBase::initialDIOffset + kNumIOPorts + cgSafeCfgOffset) {
      return mSafeCfg;
    }
    if (paIndex == FORTE_ZephyrIOBase::initialDIOffset + kNumIOPorts + cgWdtDevModeOffset) {
      return &var_WDT_DEV_MODE;
    }
    if (paIndex == FORTE_ZephyrIOBase::initialDIOffset + kNumIOPorts + cgSwapTimeoutOffset) {
      return &var_SWAP_TIMEOUT;
    }
    return nullptr;
  }

  CIEC_ANY *FORTE_ZephyrIO::getDO(const size_t paIndex) {
    switch (paIndex) {
      case 0: return &var_QO;
      case 1: return &var_STATUS;
      default: return nullptr;
    }
  }

  CEventConnection *FORTE_ZephyrIO::getEOConUnchecked(const TPortId paIndex) {
    switch (paIndex) {
      case 0: return &conn_INITO;
      case 1: return &conn_IND;
      default: return nullptr;
    }
  }

  CDataConnection **FORTE_ZephyrIO::getDIConUnchecked(const TPortId paIndex) {
    if (paIndex == 0) {
      return &conn_QI;
    }
    if (paIndex >= FORTE_ZephyrIOBase::initialDIOffset && paIndex < FORTE_ZephyrIOBase::initialDIOffset + kNumIOPorts) {
      return &mPortIdConns[paIndex - FORTE_ZephyrIOBase::initialDIOffset];
    }
    if (paIndex == FORTE_ZephyrIOBase::initialDIOffset + kNumIOPorts) {
      return &conn_UpdateInterval;
    }
    if (paIndex == FORTE_ZephyrIOBase::initialDIOffset + kNumIOPorts + cgSafeCfgOffset) {
      return &conn_SAFE_CFG;
    }
    if (paIndex == FORTE_ZephyrIOBase::initialDIOffset + kNumIOPorts + cgWdtDevModeOffset) {
      return &conn_WDT_DEV_MODE;
    }
    if (paIndex == FORTE_ZephyrIOBase::initialDIOffset + kNumIOPorts + cgSwapTimeoutOffset) {
      return &conn_SWAP_TIMEOUT;
    }
    return nullptr;
  }

  CDataConnection *FORTE_ZephyrIO::getDOConUnchecked(const TPortId paIndex) {
    switch (paIndex) {
      case 0: return &conn_QO;
      case 1: return &conn_STATUS;
      default: return nullptr;
    }
  }

  void FORTE_ZephyrIO::setConfig() {
    ::IODeviceController::Config config;
    config.updateInterval = var_UpdateInterval.getInMilliSeconds();
    getDeviceController()->setConfig(&config);
  }

  void FORTE_ZephyrIO::onStartup(CEventChainExecutionThread *const paECET) {
    forte::wdt::setDevMode(static_cast<bool>(var_WDT_DEV_MODE));
    const auto swapMs = var_SWAP_TIMEOUT.getInMilliSeconds();
    forte::wdt::setSwapTimeout(swapMs >= cgMinSwapTimeoutMs ? static_cast<uint32_t>(swapMs) : cgDefaultSwapTimeoutMs);
    std::vector<IODeviceController::PinRequest> pinReqs;
    pinReqs.reserve(kNumPortPins);
    for (size_t a = 0; a < kNumPortPins; ++a) {
      const size_t pIdx = kPortPins[a].portIdx;
      if (!mPortIds[pIdx].getStorage().empty()) {
        pinReqs.push_back({kPortPins[a].ctrlId, kPortPins[a].pin, cDataInputNames[pIdx + 1]});
      }
    }
    const std::string conflicts = static_cast<IODeviceController *>(getDeviceController())->claimPins(*this, pinReqs);
    if (!conflicts.empty()) {
      const std::string msg = "Pin conflict: " + conflicts;
      DEVLOG_ERROR("FORTE_ZephyrIO::onStartup: %s\n", msg.c_str());
      var_QO = false_BOOL;
      var_STATUS = CIEC_STRING(msg.data(), msg.size());
      sendOutputEvent(scmEventINITOID, paECET);
      return;
    }
    const auto &safeCfg = *static_cast<const CIEC_ZephyrSafeIO *>(mSafeCfg);
    for (size_t i = 0; i < kNumGPIOs; ++i) {
      const auto &id = mPortIds[i].getStorage();
      if (id.empty()) {
        continue;
      }
      if (!kGpioSpecMods[i].spec) {
        DEVLOG_ERROR("FORTE_ZephyrIO::onStartup: id %s, GPIO spec is null\n", id.c_str());
        continue;
      }
      bool safeEn = true;
      bool safeVal = false;
      applySafeGpioConfig(safeCfg, i, safeEn, safeVal);
      IOHandleGPIODescriptor descr(id, (kGpioSpecMods[i].flags & GPIO_OUTPUT) ? IOMapper::Out : IOMapper::In,
                                   kGpioSpecMods[i].spec, kGpioSpecMods[i].flags, safeEn, safeVal);
      initHandle(descr);
    }

    for (size_t i = 0; i < kNumADCChannels; ++i) {
      const auto &id = mPortIds[kNumGPIOs + i].getStorage();
      if (id.empty()) {
        continue;
      }
      if (!adc_is_ready_dt(&kAdcChannels[i])) {
        DEVLOG_ERROR("FORTE_ZephyrIO::onStartup: id %s, ADC device %s not ready\n", id.c_str(),
                     kAdcChannels[i].dev->name);
        continue;
      }
      IOHandleADCDescriptor descr(id, &kAdcChannels[i]);
      initHandle(descr);
    }

    for (size_t i = 0; i < kNumPWMs; ++i) {
      const auto &id = mPortIds[kNumGPIOs + kNumADCChannels + i].getStorage();
      if (id.empty()) {
        continue;
      }
      if (!pwm_is_ready_dt(kPwmSpecs[i])) {
        DEVLOG_ERROR("FORTE_ZephyrIO::onStartup: id %s, PWM device %s not ready\n", id.c_str(),
                     kPwmSpecs[i]->dev->name);
        continue;
      }
      bool pwmSafeEn = true;
      uint32_t pwmSafePulse = 0;
      applySafePwmConfig(safeCfg, i, pwmSafeEn, pwmSafePulse);
      IOHandlePWMDescriptor descr(id, kPwmSpecs[i], pwmSafeEn, pwmSafePulse, kPwmPinctrl[i]);
      initHandle(descr);
    }

    for (size_t i = 0; i < kNumLEDStrips; ++i) {
      const auto &id = mPortIds[kNumGPIOs + kNumADCChannels + kNumPWMs + i].getStorage();
      if (id.empty()) {
        continue;
      }
      if (!kLedStripSpecs[i].dev || !device_is_ready(kLedStripSpecs[i].dev)) {
        DEVLOG_ERROR("FORTE_ZephyrIO::onStartup: id %s, LED strip device not ready\n", id.c_str());
        continue;
      }
      IOHandleLEDStripDescriptor descr(id, kLedStripSpecs[i].dev, kLedStripSpecs[i].chainLength, kLedStripPinctrl[i]);
      initHandle(descr);
    }

    for (size_t i = 0; i < kNumQDECs; ++i) {
      const auto &id = mPortIds[kNumGPIOs + kNumADCChannels + kNumPWMs + kNumLEDStrips + i].getStorage();
      if (id.empty()) {
        continue;
      }
      if (!kQdecDevs[i] || !device_is_ready(kQdecDevs[i])) {
        DEVLOG_ERROR("FORTE_ZephyrIO::onStartup: id %s, QDEC device not ready\n", id.c_str());
        continue;
      }
      IOHandleQDECDescriptor descr(id, kQdecDevs[i], kQdecPinctrl[i]);
      initHandle(descr);
    }
    FORTE_ZephyrIOBase::onStartup(paECET);
  }
} // namespace forte
