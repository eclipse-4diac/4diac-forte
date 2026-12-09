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
 *   Tim Grocki - signed UpdateInterval
 *******************************************************************************/

#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <ecrt.h>
#include "../device/bus_device_handler.h"
#include "bus_state.h"
#include <forte/io/device/io_controller_multi.h>

namespace forte::eclipse4diac::io::ethercat {

  class ECBusDeviceHandler;
  class ECDeviceHandler;
  class EsiCatalog;
  class EsiIoConfigurator;

  class ECBusHandler : public forte::io::IODeviceMultiController {

    public:
      explicit ECBusHandler(CDeviceExecution &paDeviceExecution);

      struct Config : IODeviceController::Config {
        unsigned int mECControllerId;
        std::int64_t mUpdateInterval; //!< in microseconds
      };

      class HandleDescriptor : public IODeviceMultiController::HandleDescriptor {
        public:
          uint16_t mOffset;
          uint8_t mByteLength;
          uint16_t mEntryIndex;
          uint8_t mEntrySubIndex;
          size_t mEntryRegIndex;

          HandleDescriptor(std::string const &paId,
                           forte::io::IOMapper::Direction paDirection,
                           size_t paDeviceIndex,
                           uint16_t paOffset,
                           uint8_t paByteLength,
                           uint16_t paEntryIndex,
                           uint8_t paEntrySubIndex,
                           size_t paEntryRegIndex) :
              IODeviceMultiController::HandleDescriptor(paId, paDirection, paDeviceIndex),
              mOffset(paOffset),
              mByteLength(paByteLength),
              mEntryIndex(paEntryIndex),
              mEntrySubIndex(paEntrySubIndex),
              mEntryRegIndex(paEntryRegIndex) {
          }
      };

      void setConfig(struct IODeviceController::Config *paConfig) override;

      void addDevice(ECBusDeviceHandler *device);
      ECBusDeviceHandler *getDevice(size_t paDeviceIndex);

      void addSlaveHandle(size_t paDeviceIndex, std::unique_ptr<forte::io::IOHandle> paHandle) override;
      void dropSlaveHandles(size_t paDeviceIndex) override;

      void enableECCycle(bool paEnableFlag);
      bool isShuttingDown() const {
        return mIsShuttingDown;
      }

      //! True if the ECController has enabled the bus cycle.
      bool isCycleEnabled() const {
        return mEnableFlag;
      }

      const ECBusState &getBusState() const {
        return mBusState;
      }

      ECDeviceHandler *getParentDevice(ECBusDeviceHandler *paDevice);

      EsiCatalog &esiCatalog();
      const EsiCatalog &esiCatalog() const;
      EsiIoConfigurator &esiConfigurator();
      const EsiIoConfigurator &esiConfigurator() const;

    protected:
      const char* init() override;
      void deInit() override;

      forte::io::IOHandle *createIOHandle(IODeviceController::HandleDescriptor &paHandleDescriptor) override;

      void prepareLoop();
      void runLoop() override;

      /*! @brief Notifies the ECController of a pending bus state change if the notification slot is free.
       *
       * Changes are notified while the bus cycle is enabled, and when the bus thread ends (setup failure or stop).
       *
       * @return false if the slot is still taken by an earlier notification, so the caller can try again
       */
      bool tryNotifyBusStateChange();

      /*! @brief Reads the link state of the master into mLinkUp.
       *
       * Called only in a running bus cycle: once the master is activated, its link state is updated only while
       * frames are sent and received.
       */
      void checkLink();

      // Config
      struct  Config mConfig;
      
      // Devices
      std::vector<ECBusDeviceHandler *> mDevices;
      
    private:
      bool isSlaveAvailable(size_t paDeviceIndex) override;
      bool checkSlaveType(size_t paDeviceIndex, int paDeviceType) override;
      
      ec_master_t *mECController;
      ec_domain_t *mECDomain;
      uint8_t *mECDomainPd;

      struct timespec mWakeupTime;
      static const long PERIOD_NS = 1000L;      // 1us in nanoseconds
      static const long NSEC_PER_SEC = 1000000000L;

      bool mInitializedFlag;
      bool mLoopPreparedFlag;
      std::atomic<bool> mEnableFlag;
      //! Link state of the master from the last successful read.
      bool mLinkUp;
      //! True after a failed read of the link state, so the failure is logged only once.
      bool mLinkReadFailed;
      bool mIsShuttingDown;

      ECBusState mBusState;

      std::unique_ptr<EsiCatalog> mEsiCatalog;
      std::unique_ptr<EsiIoConfigurator> mEsiIoConfigurator;
  };

} // namespace forte::eclipse4diac::io::ethercat
