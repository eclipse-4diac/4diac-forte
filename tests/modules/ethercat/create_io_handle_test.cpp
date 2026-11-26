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

#include <string>

#include "forte/datatypes/forte_any.h"
#include "forte/io/mapper/io_handle.h"
#include "forte/io/mapper/io_mapper.h"

#include "../../../modules/ethercat/device/ec_device.h"
#include "../../../modules/ethercat/handler/bus.h"
#include "../../../modules/ethercat/utils/esi_catalog.h"
#include "../../../modules/ethercat/utils/esi_io_configurator.h"
#include "../../core/fbtests/fbtesterglobalfixture.h"

namespace forte::eclipse4diac::io::ethercat {

  namespace {

    constexpr size_t cMissingDeviceIndex = 0;
    constexpr size_t cConfiguredDeviceIndex = 0;

    class TestBus : public ECBusHandler {
      public:
        using ECBusHandler::addHandle;
        using ECBusHandler::createIOHandle;
        using ECBusHandler::ECBusHandler;
    };

    class TestDeviceHandler final : public ECDeviceHandler {
      public:
        TestDeviceHandler() : ECDeviceHandler(nullptr, ECBusDeviceHandler::ECDevice, cConfiguredDeviceIndex) {
        }
    };

    /** IO handle that only occupies an ID in the IO mapper. */
    class PlaceholderHandle : public forte::io::IOHandle {
      public:
        PlaceholderHandle() : forte::io::IOHandle(nullptr, forte::io::IOMapper::In, CIEC_ANY::e_BYTE) {
        }

        void set(const CIEC_ANY &) override {
        }

        void get(CIEC_ANY &) override {
        }
    };

  } // namespace

  BOOST_AUTO_TEST_SUITE(CreateIOHandle_Tests)

  // A handle request must not remove a handle another controller registered under the same ID.
  BOOST_AUTO_TEST_CASE(createIOHandleKeepsAHandleRegisteredUnderTheSameId) {
    const std::string id("createIOHandleTestId");
    forte::io::IOMapper &mapper = forte::io::IOMapper::getInstance();
    PlaceholderHandle registered;
    BOOST_TEST(mapper.registerHandle(id, registered));

    TestBus bus(forte::test::CFBTestDataGlobalFixture::getDevice().getDeviceExecution());
    ECBusHandler::HandleDescriptor descriptor(id, forte::io::IOMapper::In, cMissingDeviceIndex, 0, 1);
    BOOST_TEST((bus.createIOHandle(descriptor) == nullptr));

    BOOST_TEST((mapper.getHandle(id) == &registered));
    mapper.deregisterHandle(registered);
  }

  // With a configured device, the handle for an occupied ID is rejected: the registered handle stays and the device
  // gets no handle.
  BOOST_AUTO_TEST_CASE(addHandleWithAConfiguredDeviceKeepsAHandleRegisteredUnderTheSameId) {
    const std::string id("createIOHandleTestId");
    forte::io::IOMapper &mapper = forte::io::IOMapper::getInstance();
    PlaceholderHandle registered;
    BOOST_TEST(mapper.registerHandle(id, registered));

    TestDeviceHandler device;
    TestBus bus(forte::test::CFBTestDataGlobalFixture::getDevice().getDeviceExecution());
    bus.addDevice(&device);
    ECBusHandler::HandleDescriptor descriptor(id, forte::io::IOMapper::In, cConfiguredDeviceIndex, 0, 1);
    bus.addHandle(descriptor);

    BOOST_TEST((mapper.getHandle(id) == &registered));
    BOOST_TEST((device.getInputHandle(0) == nullptr));
    mapper.deregisterHandle(registered);
  }

  BOOST_AUTO_TEST_SUITE_END()

} // namespace forte::eclipse4diac::io::ethercat
