/*******************************************************************************
 * Copyright (c) 2026 MSR Software GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0 AND CC0-1.0
 *
 * AI Disclosure: This file was largely generated with Anthropic Claude and Cursor.
 * The AI-generated portions are made available under CC0-1.0.
 *
 * Contributors:
 *   Tim Grocki - initial tests
 *******************************************************************************/

#include <boost/test/unit_test.hpp>

#include <limits>

#include "../../core/fbtests/fbtesterglobalfixture.h"
#include "../../../modules/ethercat/handler/bus.h"
#include "../../../modules/ethercat/device/ec_device.h"
#include "../../../modules/ethercat/device/ec_module.h"
// complete types for the destructor of ECBusHandler
#include "../../../modules/ethercat/utils/esi_catalog.h"
#include "../../../modules/ethercat/utils/esi_io_configurator.h"

namespace forte::eclipse4diac::io::ethercat {

  namespace {
    // Bus handler that frees its registered devices when the test ends
    class TestBusHandler : public ECBusHandler {
      public:
        TestBusHandler() : ECBusHandler(test::CFBTestDataGlobalFixture::getDevice().getDeviceExecution()) {
        }

        ~TestBusHandler() override {
          deInit();
        }

        ECDeviceHandler *addCoupler(size_t paIndex) {
          auto *coupler = new ECDeviceHandler(*this, ECBusDeviceHandler::DeviceType::ECCoupler, paIndex);
          addDevice(coupler);
          return coupler;
        }

        ECModuleHandler *addModule(size_t paIndex) {
          auto *module = new ECModuleHandler(*this, paIndex);
          addDevice(module);
          return module;
        }
    };
  } // namespace

  BOOST_AUTO_TEST_SUITE(ECParentDevice_Tests)

  BOOST_AUTO_TEST_CASE(moduleResolvesToItsCoupler) {
    TestBusHandler bus;
    ECDeviceHandler *coupler0 = bus.addCoupler(0);
    ECDeviceHandler *coupler1 = bus.addCoupler(1);

    BOOST_TEST(bus.getParentDevice(bus.addModule(100)) == coupler0);
    BOOST_TEST(bus.getParentDevice(bus.addModule(199)) == coupler0);
    BOOST_TEST(bus.getParentDevice(bus.addModule(200)) == coupler1);
    BOOST_TEST(bus.getParentDevice(bus.addModule(250)) == coupler1);
  }

  BOOST_AUTO_TEST_CASE(couplerIsItsOwnParent) {
    TestBusHandler bus;
    ECDeviceHandler *coupler = bus.addCoupler(0);

    BOOST_TEST(bus.getParentDevice(coupler) == coupler);
  }

  BOOST_AUTO_TEST_CASE(moduleBelowOneHundredHasNoParent) {
    TestBusHandler bus;
    bus.addCoupler(0);
    // index / 100 - 1 wraps to this value for indices below 100
    bus.addCoupler(std::numeric_limits<size_t>::max());

    BOOST_TEST(bus.getParentDevice(bus.addModule(0)) == nullptr);
    BOOST_TEST(bus.getParentDevice(bus.addModule(50)) == nullptr);
    BOOST_TEST(bus.getParentDevice(bus.addModule(99)) == nullptr);
  }

  BOOST_AUTO_TEST_SUITE_END()

} // namespace forte::eclipse4diac::io::ethercat
