/*******************************************************************************
 * Copyright (c) 2026 MSR Software GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0 AND CC0-1.0
 *
 * AI Disclosure: This file was largely generated with SpaceXSI Grok (grok-4.7).
 * The AI-generated portions are made available under CC0-1.0.
 *
 * Contributors:
 *   Tim Grocki - added tests for dropHandles
 *******************************************************************************/

#include <boost/test/unit_test.hpp>

#include <cstdint>
#include <memory>

#include "forte/datatypes/forte_any.h"
#include "forte/util/criticalregion.h"

#include "../../../modules/ethercat/device/ec_device.h"
#include "../../../modules/ethercat/device/handle.h"
#include "../../../modules/ethercat/device/model/ec_model.h"
#include "../../../modules/ethercat/handler/bus.h"
#include "../../../modules/ethercat/utils/esi_catalog.h"
#include "../../../modules/ethercat/utils/esi_io_configurator.h"
#include "../../core/fbtests/fbtesterglobalfixture.h"

namespace forte::eclipse4diac::io::ethercat {

  namespace {

    constexpr size_t cDeviceIndex = 0;
    constexpr uint16_t cRxPdoIndex = 0x1600;
    constexpr uint8_t cRxSyncIndex = 2;
    constexpr uint16_t cOutputEntryIndex = 0x7000;
    constexpr uint8_t cOutputEntrySubIndex = 0x01;
    constexpr uint8_t cOutputEntryBits = 8;
    constexpr uint16_t cProcessImageBytes = 1;
    constexpr uint16_t cHandleImageOffset = 0;

    class ShutdownBus : public ECBusHandler {
      public:
        using ECBusHandler::ECBusHandler;

        /** Sets the shutdown flag and deletes every handler the bus owns. */
        void shutDown() {
          deInit();
        }
    };

    /**
     * Locks paModel, registers one output PDO entry and returns its registration index.
     */
    size_t addOutputEntry(ECDeviceModel &paModel) {
      util::CCriticalRegion region(paModel.mMutex);
      paModel.addPdo(cRxPdoIndex, SyncDir::Out, cRxSyncIndex);
      paModel.addPdoEntry(cRxPdoIndex, cOutputEntryIndex, cOutputEntrySubIndex, cOutputEntryBits);
      return paModel.addEntryReg();
    }

    /**
     * Returns the handle pointer bound to the first entry.
     * Returns nullptr when the model has no entry.
     */
    unsigned int *boundOffset(ECDeviceModel &paModel) {
      util::CCriticalRegion region(paModel.mMutex);
      if (paModel.mEntryRegList.empty()) {
        return nullptr;
      }
      return paModel.mEntryRegList.front().mHandleOffset;
    }

    /**
     * Creates an output handle for paReg.
     * The caller owns the handle until addHandle takes it.
     */
    std::unique_ptr<ECDeviceHandle> makeOutput(ECBusHandler &paBus, ECBusDeviceHandler &paHandler, size_t paReg) {
      return std::make_unique<ECDeviceHandle>(paBus, forte::io::IOMapper::Out, CIEC_ANY::e_BYTE, cHandleImageOffset,
                                              cOutputEntryIndex, cOutputEntrySubIndex, paReg, paHandler);
    }

  } // namespace

  BOOST_AUTO_TEST_SUITE(DropHandles_Tests)

  // dropHandles has to release the PDO entry so a later handle can bind it.
  BOOST_AUTO_TEST_CASE(dropHandlesReleasesTheEntryForAnotherHandle) {
    ShutdownBus bus(forte::test::CFBTestDataGlobalFixture::getDevice().getDeviceExecution());
    // shutDown deletes the handler.
    auto *device = new ECDeviceHandler(bus, ECBusDeviceHandler::ECDevice, cDeviceIndex);
    bus.addDevice(device);
    device->initBuffer(cProcessImageBytes, cProcessImageBytes);
    const size_t reg = addOutputEntry(device->mECDeviceModel);

    auto first = makeOutput(bus, *device, reg);
    unsigned int *const firstOffset = first->ecDomainOffsetPtr();
    device->addHandle(std::move(first));
    BOOST_TEST((boundOffset(device->mECDeviceModel) == firstOffset));

    bus.dropSlaveHandles(cDeviceIndex);

    auto second = makeOutput(bus, *device, reg);
    unsigned int *const secondOffset = second->ecDomainOffsetPtr();
    device->addHandle(std::move(second));
    BOOST_TEST((boundOffset(device->mECDeviceModel) == secondOffset));

    bus.shutDown();
  }

  BOOST_AUTO_TEST_SUITE_END()

} // namespace forte::eclipse4diac::io::ethercat
