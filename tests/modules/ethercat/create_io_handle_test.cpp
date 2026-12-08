/*******************************************************************************
 * Copyright (c) 2026 MSR Software GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0 AND CC0-1.0
 *
 * AI Disclosure: This file was largely generated with Anthropic Claude.
 * The AI-generated portions are made available under CC0-1.0.
 *
 * Contributors:
 *   Tim Grocki - added tests for createIOHandle
 *******************************************************************************/

#include <boost/test/unit_test.hpp>

#include <memory>
#include <string>

#include "forte/datatypes/forte_any.h"
#include "forte/io/mapper/io_handle.h"
#include "forte/io/mapper/io_mapper.h"
#include "forte/util/criticalregion.h"

#include "../../../modules/ethercat/device/ec_device.h"
#include "../../../modules/ethercat/device/model/ec_model.h"
#include "../../../modules/ethercat/handler/bus.h"
#include "../../../modules/ethercat/utils/esi_catalog.h"
#include "../../../modules/ethercat/utils/esi_io_configurator.h"
#include "../../core/fbtests/fbtesterglobalfixture.h"

namespace forte::eclipse4diac::io::ethercat {

  namespace {

    constexpr size_t cMissingDeviceIndex = 0;
    constexpr size_t cConfiguredDeviceIndex = 0;
    constexpr uint16_t cTxPdoIndex = 0x1A00;
    constexpr uint8_t cTxSyncIndex = 3;
    constexpr uint16_t cInputEntryIndex = 0x6000;
    constexpr uint8_t cInputEntrySubIndex = 0x01;
    constexpr uint8_t cInputEntryBits = 8;
    constexpr uint16_t cProcessImageBytes = 1;
    constexpr uint16_t cHandleImageOffset = 0;
    constexpr uint8_t cHandleByteLength = 1;

    class TestBus : public ECBusHandler {
      public:
        using ECBusHandler::addHandle;
        using ECBusHandler::createIOHandle;
        using ECBusHandler::ECBusHandler;

        /** Sets the shutdown flag and deletes every handler the bus owns. */
        ~TestBus() override {
          deInit();
        }
    };

    /** IO handle that only occupies an ID in the IO mapper. */
    class PlaceholderHandle : public forte::io::IOHandle {
      public:
        explicit PlaceholderHandle(forte::io::IODeviceController &paController) :
            forte::io::IOHandle(paController, forte::io::IOMapper::In, CIEC_ANY::e_BYTE) {
        }

        void set(const CIEC_ANY &) override {
        }

        void get(CIEC_ANY &) override {
        }
    };

    /**
     * Locks paModel, registers one input PDO entry and returns its registration index.
     */
    size_t addInputEntry(ECDeviceModel &paModel) {
      util::CCriticalRegion region(paModel.mMutex);
      paModel.addPdo(cTxPdoIndex, SyncDir::In, cTxSyncIndex);
      paModel.addPdoEntry(cTxPdoIndex, cInputEntryIndex, cInputEntrySubIndex, cInputEntryBits);
      return paModel.addEntryReg();
    }

    /**
     * Returns the handle offset pointer bound to the entry at paReg.
     * Returns nullptr when no handle is bound to it.
     */
    unsigned int *boundOffset(ECDeviceModel &paModel, size_t paReg) {
      util::CCriticalRegion region(paModel.mMutex);
      return paModel.mEntryRegList.at(paReg).mHandleOffset;
    }

    /** Returns a descriptor for a one-byte input handle on the entry at paReg of the device at paDeviceIndex. */
    ECBusHandler::HandleDescriptor makeDescriptor(const std::string &paId, size_t paDeviceIndex, size_t paReg) {
      return ECBusHandler::HandleDescriptor(paId, forte::io::IOMapper::In, paDeviceIndex, cHandleImageOffset,
                                            cHandleByteLength, cInputEntryIndex, cInputEntrySubIndex, paReg);
    }

  } // namespace

  BOOST_AUTO_TEST_SUITE(CreateIOHandle_Tests)

  // A handle request must not remove a handle another controller registered under the same ID.
  BOOST_AUTO_TEST_CASE(createIOHandleKeepsAHandleRegisteredUnderTheSameId) {
    const std::string id("createIOHandleTestId");
    forte::io::IOMapper &mapper = forte::io::IOMapper::getInstance();
    TestBus bus(forte::test::CFBTestDataGlobalFixture::getDevice().getDeviceExecution());
    PlaceholderHandle registered(bus);
    BOOST_TEST(mapper.registerHandle(id, registered));

    ECBusHandler::HandleDescriptor descriptor = makeDescriptor(id, cMissingDeviceIndex, 0);
    BOOST_TEST((bus.createIOHandle(descriptor) == nullptr));

    BOOST_TEST(registered.isBound());
    BOOST_TEST(registered.getId() == id);
    mapper.deregisterHandle(registered);
  }

  // With a configured device, the handle for an occupied ID is rejected: the registered handle stays and the device
  // gets no handle.
  BOOST_AUTO_TEST_CASE(addHandleWithAConfiguredDeviceKeepsAHandleRegisteredUnderTheSameId) {
    const std::string id("createIOHandleTestId");
    forte::io::IOMapper &mapper = forte::io::IOMapper::getInstance();
    TestBus bus(forte::test::CFBTestDataGlobalFixture::getDevice().getDeviceExecution());
    PlaceholderHandle registered(bus);
    BOOST_TEST(mapper.registerHandle(id, registered));

    // The bus deletes the handler.
    auto *device = new ECDeviceHandler(bus, ECBusDeviceHandler::ECDevice, cConfiguredDeviceIndex);
    bus.addDevice(device);
    device->initBuffer(cProcessImageBytes, cProcessImageBytes);
    const size_t reg = addInputEntry(device->mECDeviceModel);
    ECBusHandler::HandleDescriptor descriptor = makeDescriptor(id, cConfiguredDeviceIndex, reg);
    // createIOHandle can build a handle for this entry, so a rejection by addHandle below comes from the occupied ID.
    BOOST_TEST_REQUIRE((std::unique_ptr<forte::io::IOHandle>(bus.createIOHandle(descriptor)) != nullptr));
    bus.addHandle(descriptor);

    BOOST_TEST(registered.isBound());
    BOOST_TEST(registered.getId() == id);
    BOOST_TEST((boundOffset(device->mECDeviceModel, reg) == nullptr));
    mapper.deregisterHandle(registered);
  }

  BOOST_AUTO_TEST_SUITE_END()

} // namespace forte::eclipse4diac::io::ethercat
