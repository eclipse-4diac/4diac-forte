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

#include <cstdint>
#include <memory>
#include <string>
#include <ecrt.h>
#include "../device/bus_device_handler.h"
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
      /** Returns true if the cycle started too late to keep the phase. */
      bool scheduleNextCycle();
      void checkCycleRate(bool paLate);
      void checkDomainState();
      void pauseDomainLossTiming();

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
      bool mDomainExchangeStarted;
      bool mDomainLossReported;
      unsigned int mDomainLostCycles;
      // Measures the loss in time, cycles are stretched after overruns. Not running while the cycle is paused.
      bool mDomainLossTiming;
      struct timespec mDomainLossStart;
      long long mDomainLossAccumulatedNs;
      // Late cycles restart the period, so the bus runs slower than configured. Counted per window, not while the
      // cycle is paused, and reported once per start.
      bool mCycleWindowTiming;
      struct timespec mCycleWindowStart;
      unsigned int mCycleWindowCycles;
      unsigned int mCycleWindowLateCycles;
      bool mLateCyclesReported;
      static const long PERIOD_NS = 1000L;      // 1us in nanoseconds
      // A cycle shorter than the frame round trip makes IgH skip the domain datagram (working counter stays 0),
      // so output changes no longer reach the slaves. Below this interval that is likely on common setups.
      static constexpr std::int64_t SHORT_UPDATE_INTERVAL_US = 250;
      // Single lost cycles are normal jitter on a non-RT kernel, only a longer loss is reported.
      static const unsigned int DOMAIN_LOSS_REPORT_US = 100000U;
      // Slaves usually reach OP within a few seconds after the master is activated.
      static const unsigned int DOMAIN_START_REPORT_US = 10000000U;
      // Some late cycles are normal jitter on a non-RT kernel, only a noticeably lower rate is reported.
      static const unsigned int LATE_CYCLE_WINDOW_US = 1000000U;
      static const unsigned int LATE_CYCLE_REPORT_PERCENT = 10U;

      bool mInitializedFlag;
      bool mLoopPreparedFlag;
      bool mEnableFlag;
      bool mIsShuttingDown;

      std::unique_ptr<EsiCatalog> mEsiCatalog;
      std::unique_ptr<EsiIoConfigurator> mEsiIoConfigurator;
  };

}