/*******************************************************************************
 * Copyright (c) 2026 Sichuan Qunyuan Technology Co., Ltd., MSR Software GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Zijun Tang - initial API and implementation
 *   Tim Grocki - replace an invalid UpdateInterval, limit it to 1 s
 *******************************************************************************/

// #include <sched.h>
#include <sys/mman.h>
#include "forte/io/mapper/io_mapper.h"
#include "forte/util/criticalregion.h"
#include "bus.h"
#include "../device/ec_device.h"
#include "../utils/esi_catalog.h"
#include "../utils/esi_io_configurator.h"

namespace forte::eclipse4diac::io::ethercat {

  namespace {
    const char *const scmECControllerRequestFailed = "Request controller failed.";
    const char *const scmECCreateDomainFailed = "Controller create domain failed.";

    constexpr std::int64_t cDefaultUpdateIntervalUs = 1000;
    constexpr std::int64_t cMaxUpdateIntervalUs = 1000000;

    /*! Counts the domain PDO entry registrations of the given device handlers.
     *  Skips ECModule handlers.
     *  \param paDevices Device handlers of the controller.
     *  \return Number of PDO entry registrations.
     */
    size_t countDomainPdoEntryRegs(const std::vector<ECBusDeviceHandler *> &paDevices) {
      size_t count = 0;
      for (ECBusDeviceHandler *handler : paDevices) {
        if (handler->mDeviceType == ECBusDeviceHandler::DeviceType::ECModule) {
          continue;
        }
        ECDeviceModel &deviceModel = static_cast<ECDeviceHandler *>(handler)->mECDeviceModel;
        util::CCriticalRegion modelRegion(deviceModel.mMutex);
        count += deviceModel.mEntryRegList.size();
      }
      return count;
    }

  } // namespace

  ECBusHandler::ECBusHandler(CDeviceExecution &paDeviceExecution) :
      IODeviceMultiController(paDeviceExecution),
      mECController(nullptr),
      mECDomain(nullptr),
      mECDomainPd(nullptr),
      mInitializedFlag(false),
      mLoopPreparedFlag(false),
      mEnableFlag(false),
      mLinkUp(true),
      mLinkReadFailed(false),
      mIsShuttingDown(false),
      mEsiCatalog(std::make_unique<EsiCatalog>()),
      mEsiIoConfigurator(std::make_unique<EsiIoConfigurator>(*mEsiCatalog)) {
  }

  void ECBusHandler::setConfig(struct IODeviceController::Config *paConfig) {
    if (isAlive()) {
      DEVLOG_ERROR("ethercat[BusHandler]: Cannot change configuration while running.\n");
      return;
    }

    this->mConfig = *static_cast<Config *>(paConfig);
    if (mConfig.mUpdateInterval <= 0) {
      DEVLOG_WARNING("ethercat[BusHandler]: UpdateInterval %lld us is invalid, using %lld us.\n",
                     static_cast<long long>(mConfig.mUpdateInterval), static_cast<long long>(cDefaultUpdateIntervalUs));
      mConfig.mUpdateInterval = cDefaultUpdateIntervalUs;
    } else if (mConfig.mUpdateInterval > cMaxUpdateIntervalUs) {
      DEVLOG_WARNING("ethercat[BusHandler]: UpdateInterval %lld us is too large, using %lld us.\n",
                     static_cast<long long>(mConfig.mUpdateInterval), static_cast<long long>(cMaxUpdateIntervalUs));
      mConfig.mUpdateInterval = cMaxUpdateIntervalUs;
    }
  }

  void ECBusHandler::addDevice(ECBusDeviceHandler *device) {
    if (device != 0) {
      mDevices.push_back(device);
    }
  }

  ECBusDeviceHandler *ECBusHandler::getDevice(size_t paDeviceIndex) {
    for (ECBusDeviceHandler *handler : mDevices) {
      if (handler == nullptr) {
        continue;
      }
      if (handler->mDeviceIndex == paDeviceIndex) {
        return handler;
      }
    }
    return nullptr;
  }

  void ECBusHandler::addSlaveHandle(size_t paDeviceIndex, std::unique_ptr<forte::io::IOHandle> paHandle) {
    ECBusDeviceHandler *device = getDevice(paDeviceIndex);
    if (device == nullptr) {
      return;
    }

    device->addHandle(std::unique_ptr<ECDeviceHandle>(static_cast<ECDeviceHandle *>(paHandle.release())));
  }

  void ECBusHandler::dropSlaveHandles(size_t paDeviceIndex) {
    ECBusDeviceHandler *device = getDevice(paDeviceIndex);
    if (device == nullptr) {
      return;
    }

    device->dropHandles();
  }

  ECDeviceHandler *ECBusHandler::getParentDevice(ECBusDeviceHandler *paDevice) {
    if (paDevice == nullptr) {
      return nullptr;
    }
    if (paDevice->mDeviceType == ECBusDeviceHandler::DeviceType::ECModule) {
      // Module indices are (coupler index + 1) * 100 + n
      if (paDevice->mDeviceIndex < 100) {
        DEVLOG_ERROR("ethercat[BusHandler]: ECModule index %zu < 100; cannot derive parent.\n", paDevice->mDeviceIndex);
        return nullptr;
      }
      return static_cast<ECDeviceHandler *>(getDevice(paDevice->mDeviceIndex / 100 - 1));
    }
    return static_cast<ECDeviceHandler *>(paDevice);
  }

  bool ECBusHandler::isSlaveAvailable(size_t paDeviceIndex) {
    return getDevice(paDeviceIndex) != nullptr;
  }

  bool ECBusHandler::checkSlaveType(size_t paDeviceIndex, int paDeviceType) {
    ECBusDeviceHandler *device = getDevice(paDeviceIndex);
    if (device == nullptr) {
      return false;
    }

    return device->mDeviceType == paDeviceType;
  }

  const char *ECBusHandler::init() {
    mInitializedFlag = false;

    mECController = ecrt_request_master(mConfig.mECControllerId);
    if (mECController == nullptr) {
      DEVLOG_ERROR("ethercat[BusHandler]: %s(Controller ID: %u).\n", scmECControllerRequestFailed,
                   mConfig.mECControllerId);
      return scmECControllerRequestFailed;
    }

    mECDomain = ecrt_master_create_domain(mECController);
    if (mECDomain == nullptr) {
      DEVLOG_ERROR("ethercat[BusHandler]: %s(Controller ID: %u).\n", scmECCreateDomainFailed, mConfig.mECControllerId);
      return scmECCreateDomainFailed;
    }

    mInitializedFlag = true;

    return 0;
  }

  void ECBusHandler::deInit() {
    if (mIsShuttingDown) {
      return;
    }
    mIsShuttingDown = true;
    DEVLOG_INFO("ECBusHandler deInit!\n");
    if (mDevices.empty() && mECController == nullptr) {
      return;
    }

    if (mECController != nullptr) {
      ecrt_release_master(mECController);
      mECController = nullptr;
    }

    mEsiIoConfigurator.reset();
    mEsiCatalog.reset();

    mECDomain = nullptr;
    mECDomainPd = nullptr;

    for (ECBusDeviceHandler *it : mDevices) {
      delete it;
    }

    mDevices.clear();
  }

  forte::io::IOHandle *ECBusHandler::createIOHandle(IODeviceController::HandleDescriptor &paHandleDescriptor) {
    HandleDescriptor &desc = static_cast<HandleDescriptor &>(paHandleDescriptor);
    ECBusDeviceHandler *device = getDevice(desc.mSlaveIndex);

    if (device == nullptr) {
      return nullptr;
    }

    // Once the bus runs, only entries that received a domain offset can be exchanged.
    ECDeviceHandler *parent = getParentDevice(device);
    if (parent == nullptr || !parent->mECDeviceModel.hasEntryReg(desc.mEntryRegIndex, mLoopPreparedFlag)) {
      DEVLOG_ERROR("ethercat[BusHandler]: PDO entry 0x%04X:%02X of handle '%s' is not registered at device %zu.\n",
                   static_cast<unsigned int>(desc.mEntryIndex), static_cast<unsigned int>(desc.mEntrySubIndex),
                   desc.mId.c_str(), desc.mSlaveIndex);
      return nullptr;
    }

    const size_t imageSize = (desc.mDirection == forte::io::IOMapper::In) ? device->mUpdateRecvImage.size()
                                                                          : device->mUpdateSendImage.size();
    // A 1-bit entry takes one whole byte in the process image.
    const unsigned int byteLength = (desc.mBitLength + 7U) / 8U;
    if (static_cast<size_t>(desc.mOffset) + byteLength > imageSize) {
      DEVLOG_ERROR("ethercat[BusHandler]: Handle '%s' (offset %u, %u bytes) exceeds the process image of device %zu "
                   "(%zu bytes).\n",
                   desc.mId.c_str(), static_cast<unsigned int>(desc.mOffset), byteLength, desc.mSlaveIndex, imageSize);
      return nullptr;
    }

    CIEC_ANY::EDataTypeID type;
    switch (desc.mBitLength) {
      case 1: type = CIEC_ANY::EDataTypeID::e_BOOL; break;
      case 8: type = CIEC_ANY::EDataTypeID::e_BYTE; break;
      case 16: type = CIEC_ANY::EDataTypeID::e_WORD; break;
      case 32: type = CIEC_ANY::EDataTypeID::e_DWORD; break;
      case 64: type = CIEC_ANY::EDataTypeID::e_LWORD; break;
      default:
        DEVLOG_ERROR("ethercat[BusHandler]: Unsupported handle bit length %u at device %zu offset %u.\n",
                     static_cast<unsigned int>(desc.mBitLength), desc.mSlaveIndex,
                     static_cast<unsigned int>(desc.mOffset));
        return nullptr;
    }

    return new ECDeviceHandle(*this, desc.mDirection, type, desc.mOffset, desc.mEntryIndex, desc.mEntrySubIndex,
                              desc.mEntryRegIndex, *device);
  }

  void ECBusHandler::prepareLoop() {
    mLoopPreparedFlag = false;

    // Fail before activate when nothing would be registered into the domain.
    if (countDomainPdoEntryRegs(mDevices) == 0) {
      DEVLOG_ERROR("ethercat[BusHandler]: Domain empty: no device has PDO entries to register (Controller ID: %u).\n",
                   mConfig.mECControllerId);
      return;
    }

    for (size_t i = 0; i < mDevices.size(); ++i) {
      ECBusDeviceHandler *handler = mDevices[i];
      if (handler->mDeviceType == ECBusDeviceHandler::DeviceType::ECModule) {
        continue;
      }

      ECDeviceHandler *deviceHandler = static_cast<ECDeviceHandler *>(handler);
      ECDeviceModel &deviceModel = deviceHandler->mECDeviceModel;

      ec_slave_config_t *sc = ecrt_master_slave_config(mECController, deviceModel.mAlias, deviceModel.mPosition,
                                                       deviceModel.mVendorId, deviceModel.mProductCode);

      if (sc == nullptr) {
        DEVLOG_ERROR("ethercat[BusHandler]: Controller config device failed.(Controller ID: %u),Device position:%u.\n",
                     mConfig.mECControllerId, deviceModel.mPosition);
        return;
      }

      {
        util::CCriticalRegion modelRegion(deviceModel.mMutex);
        deviceModel.mFrozen = true;

        if (!deviceModel.mPdoList.empty() || !deviceModel.mSyncList.empty()) {
          ec_sync_info_t *syncInfo = deviceModel.getSyncs();
          if (ecrt_slave_config_pdos(sc, EC_END, syncInfo)) {
            DEVLOG_ERROR(
                "ethercat[BusHandler]: Controller config device PDOs failed.(Controller ID: %u),Device position:%u.\n",
                mConfig.mECControllerId, deviceModel.mPosition);
            return;
          }
        }

        for (size_t j = 0; j < deviceModel.mEntryRegList.size(); j++) {
          EntryReg &entryReg = deviceModel.mEntryRegList[j];
          const int offset = ecrt_slave_config_reg_pdo_entry_pos(sc, entryReg.mSyncIndex, entryReg.mPdoPos,
                                                                 entryReg.mEntryPos, mECDomain, &entryReg.mBitPosition);
          if (offset < 0) {
            DEVLOG_ERROR("ethercat[BusHandler]: Controller register PDO entries failed.(Controller ID: %u),"
                         "Device position:%u, PDO entry 0x%04X:%02X.\n",
                         mConfig.mECControllerId, deviceModel.mPosition, static_cast<unsigned int>(entryReg.mIndex),
                         static_cast<unsigned int>(entryReg.mSubIndex));
            return;
          }
          entryReg.mDomainOffset = static_cast<unsigned int>(offset);
          DEVLOG_INFO("ethercat[BusHandler]: [%zu] 0x%04X:%u → offset=%u.%u\n", j, entryReg.mIndex, entryReg.mSubIndex,
                      entryReg.mDomainOffset, entryReg.mBitPosition);
        }
      }
      deviceModel.commitDomainOffsets();

      DEVLOG_INFO(
          "ethercat[BusHandler]: Configured device - Alias: %u, Position: %u, VendorId: 0x%08X, ProductCode: 0x%08X\n",
          deviceModel.mAlias, deviceModel.mPosition, deviceModel.mVendorId, deviceModel.mProductCode);
    }

    const int activateRet = ecrt_master_activate(mECController);
    if (activateRet) {
      DEVLOG_ERROR("ethercat[BusHandler]: Controller activate failed.(Controller ID: %u).\n", mConfig.mECControllerId);
      return;
    }

    mECDomainPd = ecrt_domain_data(mECDomain);
    if (mECDomainPd == nullptr) {
      DEVLOG_ERROR("ethercat[BusHandler]: Controller get domain process data failed.(Controller ID: %u).\n",
                   mConfig.mECControllerId);
      return;
    }

    ec_master_state_t ms;
    ecrt_master_state(mECController, &ms);
    DEVLOG_INFO("ethercat[BusHandler]: Initial state - Devices responding: %u, AL States: 0x%02x\n",
                ms.slaves_responding, ms.al_states);

    size_t domainSize = ecrt_domain_size(mECDomain);
    DEVLOG_INFO("ethercat[BusHandler]: Domain size: %zu bytes\n", domainSize);

    DEVLOG_INFO("ethercat[BusHandler]: Controller activated successfully.\n");

    mLoopPreparedFlag = true;
  }

  void ECBusHandler::runLoop() {
    if (!mInitializedFlag) {
      return;
    }

    while (isAlive()) {
      // Wait until Controller FB enabled.
      while (!mEnableFlag && isAlive()) {
        mBusState.setState(ECBusState::EState::Disabled);
        tryNotifyBusStateChange();
        sleepThread(10);
      }

      if (!mLoopPreparedFlag) {
        DEVLOG_INFO("ethercat[BusHandler]: All devices initialized. prepareLoop...\n");
        mBusState.setState(ECBusState::EState::Starting);
        tryNotifyBusStateChange();
        prepareLoop();
        // Check if prepareLoop executed successfully.
        if (!mLoopPreparedFlag) {
          DEVLOG_INFO("ethercat[BusHandler]: PrepareLoop failed.\n");
          mBusState.setState(ECBusState::EState::SetupFailed);
          while (isAlive() && !tryNotifyBusStateChange()) {
            sleepThread(10);
          }
          return;
        }

        // If executed here, then prepareLoop executed successfully.
        clock_gettime(CLOCK_MONOTONIC, &mWakeupTime);
        mWakeupTime.tv_nsec += static_cast<long>(mConfig.mUpdateInterval) * PERIOD_NS; // µs → ns (PERIOD_NS = 1000)
        while (mWakeupTime.tv_nsec >= NSEC_PER_SEC) {
          mWakeupTime.tv_nsec -= NSEC_PER_SEC;
          mWakeupTime.tv_sec++;
        }
        DEVLOG_INFO("ethercat[BusHandler]: PrepareLoop completed, starting cyclic communication...\n");
      }

      int ret = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &mWakeupTime, NULL);
      if (ret) {
        mError = "ethercat[BusHandler]: clock_nanosleep() failed";
        DEVLOG_ERROR("%s: %s.\n", mError, strerror(ret));
        mBusState.setState(ECBusState::EState::Stopped);
        while (isAlive() && !tryNotifyBusStateChange()) {
          sleepThread(10);
        }
        // The error is reported after runLoop() returns and would be dropped while a bus state notification is pending.
        while (isAlive() && !mNotificationHandled) {
          sleepThread(10);
        }
        break;
      }

      // Check if cycle is still enabled before executing
      if (!mEnableFlag) {
        // Update wakeup time even when paused to avoid time drif
        mWakeupTime.tv_nsec += static_cast<long>(mConfig.mUpdateInterval) * PERIOD_NS;
        while (mWakeupTime.tv_nsec >= NSEC_PER_SEC) {
          mWakeupTime.tv_nsec -= NSEC_PER_SEC;
          mWakeupTime.tv_sec++;
        }
        mBusState.setState(ECBusState::EState::Disabled);
        tryNotifyBusStateChange();
        continue;
      }

      ecrt_master_receive(mECController);
      ecrt_domain_process(mECDomain);

      ec_domain_state_t domainState;
      ecrt_domain_state(mECDomain, &domainState);
      const bool workingCounterComplete = (domainState.wc_state == EC_WC_COMPLETE);
      // A complete working counter needs a link, so the link is read only when something is wrong.
      if (!workingCounterComplete || !mLinkUp) {
        checkLink();
      }
      mBusState.setState(ECBusState::getCycleState(mLinkUp, workingCounterComplete));
      tryNotifyBusStateChange();

      for (ECBusDeviceHandler *handler : mDevices) {
        // Update the device with domain data.
        handler->update(mECDomainPd);
      }

      // Queue domain data for sending.
      ecrt_domain_queue(mECDomain);
      // Send process data to devices.
      ecrt_master_send(mECController);

      // Calculate next wakeup time (same cycle as mUpdateInterval µs).
      mWakeupTime.tv_nsec += static_cast<long>(mConfig.mUpdateInterval) * PERIOD_NS;
      while (mWakeupTime.tv_nsec >= NSEC_PER_SEC) {
        mWakeupTime.tv_nsec -= NSEC_PER_SEC;
        mWakeupTime.tv_sec++;
      }
    }
  }

  bool ECBusHandler::tryNotifyBusStateChange() {
    if (!mNotificationHandled) {
      return false;
    }
    // While the cycle is disabled the ECController reports it as disabled without a notification. A change stays
    // pending until the cycle is enabled again. A setup failure or a stop is reported anyway: it ends the bus thread.
    const ECBusState::EState state = mBusState.getState();
    if ((mEnableFlag || state == ECBusState::EState::SetupFailed || state == ECBusState::EState::Stopped) &&
        mBusState.takeChange()) {
      notifyConfigFB(NotificationType::Custom);
    }
    return true;
  }

  void ECBusHandler::checkLink() {
    ec_master_state_t masterState;
    if (ecrt_master_state(mECController, &masterState) != 0) {
      // Keep the last link state; log the failure once until a read works again.
      if (!mLinkReadFailed) {
        mLinkReadFailed = true;
        DEVLOG_ERROR("ethercat[BusHandler]: Reading the master state failed (Controller ID: %u).\n",
                     mConfig.mECControllerId);
      }
      return;
    }
    mLinkReadFailed = false;
    const bool linkUp = (masterState.link_up != 0);
    if (linkUp != mLinkUp) {
      mLinkUp = linkUp;
      if (linkUp) {
        DEVLOG_INFO("ethercat[BusHandler]: Link up (Controller ID: %u).\n", mConfig.mECControllerId);
      } else {
        DEVLOG_ERROR("ethercat[BusHandler]: Link lost (Controller ID: %u).\n", mConfig.mECControllerId);
      }
    }
  }

  void ECBusHandler::enableECCycle(bool paEnableFlag) {
    mEnableFlag = paEnableFlag;

    if (paEnableFlag && mLoopPreparedFlag) {
      clock_gettime(CLOCK_MONOTONIC, &mWakeupTime);
      mWakeupTime.tv_nsec += static_cast<long>(mConfig.mUpdateInterval) * PERIOD_NS;
      while (mWakeupTime.tv_nsec >= NSEC_PER_SEC) {
        mWakeupTime.tv_nsec -= NSEC_PER_SEC;
        mWakeupTime.tv_sec++;
      }
      DEVLOG_INFO("[ECBusHandler]: EtherCAT cycle resumed.\n");
    }
  }

  EsiCatalog &ECBusHandler::esiCatalog() {
    return *mEsiCatalog;
  }

  const EsiCatalog &ECBusHandler::esiCatalog() const {
    return *mEsiCatalog;
  }

  EsiIoConfigurator &ECBusHandler::esiConfigurator() {
    return *mEsiIoConfigurator;
  }

  const EsiIoConfigurator &ECBusHandler::esiConfigurator() const {
    return *mEsiIoConfigurator;
  }

} // namespace forte::eclipse4diac::io::ethercat
