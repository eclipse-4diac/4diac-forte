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

#include <cstdint>
#include <limits>

#include "../../core/fbtests/fbtesterglobalfixture.h"
#include "../../../modules/ethercat/handler/bus.h"
#include "../../../modules/ethercat/utils/esi_catalog.h"
#include "../../../modules/ethercat/utils/esi_io_configurator.h"

namespace forte::eclipse4diac::io::ethercat::test {
  namespace {
    class ECBusHandlerTester : public ECBusHandler {
      public:
        ECBusHandlerTester() : ECBusHandler(forte::test::CFBTestDataGlobalFixture::getDevice().getDeviceExecution()) {
        }

        std::int64_t applyUpdateInterval(std::int64_t paUpdateInterval) {
          Config config;
          config.mECControllerId = 0;
          config.mUpdateInterval = paUpdateInterval;
          setConfig(&config);
          return mConfig.mUpdateInterval;
        }
    };

    constexpr std::int64_t cMaxUpdateIntervalUs = 1000000;
  } // namespace

  BOOST_AUTO_TEST_SUITE(EtherCATBusHandler)

  BOOST_AUTO_TEST_CASE(UpdateIntervalZeroIsReplacedByDefault) {
    ECBusHandlerTester handler;
    BOOST_TEST(handler.applyUpdateInterval(0) == 1000);
  }

  BOOST_AUTO_TEST_CASE(UpdateIntervalNegativeIsReplacedByDefault) {
    ECBusHandlerTester handler;
    BOOST_TEST(handler.applyUpdateInterval(-1) == 1000);
    BOOST_TEST(handler.applyUpdateInterval(-1000) == 1000);
    BOOST_TEST(handler.applyUpdateInterval(std::numeric_limits<std::int64_t>::min()) == 1000);
  }

  BOOST_AUTO_TEST_CASE(UpdateIntervalAboveRangeIsLimitedToMaximum) {
    ECBusHandlerTester handler;
    BOOST_TEST(handler.applyUpdateInterval(cMaxUpdateIntervalUs + 1) == cMaxUpdateIntervalUs);
    BOOST_TEST(handler.applyUpdateInterval(std::numeric_limits<std::int64_t>::max()) == cMaxUpdateIntervalUs);
  }

  BOOST_AUTO_TEST_CASE(UpdateIntervalInRangeIsKept) {
    ECBusHandlerTester handler;
    BOOST_TEST(handler.applyUpdateInterval(1) == 1);
    BOOST_TEST(handler.applyUpdateInterval(250) == 250);
    BOOST_TEST(handler.applyUpdateInterval(4000) == 4000);
    BOOST_TEST(handler.applyUpdateInterval(cMaxUpdateIntervalUs) == cMaxUpdateIntervalUs);
  }

  BOOST_AUTO_TEST_CASE(EnableIsRefusedBeforeStartupComplete) {
    ECBusHandlerTester handler;
    BOOST_TEST(!handler.enableECCycle(true));
  }

  BOOST_AUTO_TEST_CASE(EnableIsAcceptedAfterStartupComplete) {
    ECBusHandlerTester handler;
    handler.setStartupComplete(true);
    BOOST_TEST(handler.enableECCycle(true));
  }

  BOOST_AUTO_TEST_CASE(DisableIsAcceptedBeforeAndAfterStartupComplete) {
    ECBusHandlerTester handler;
    BOOST_TEST(handler.enableECCycle(false));
    handler.setStartupComplete(true);
    BOOST_TEST(handler.enableECCycle(false));
  }

  BOOST_AUTO_TEST_CASE(EnableIsRefusedAgainWhenStartupIsNoLongerComplete) {
    ECBusHandlerTester handler;
    handler.setStartupComplete(true);
    BOOST_TEST(handler.enableECCycle(true));

    handler.setStartupComplete(false);
    BOOST_TEST(!handler.enableECCycle(true));
    BOOST_TEST(handler.enableECCycle(false));
  }

  BOOST_AUTO_TEST_SUITE_END()
} // namespace forte::eclipse4diac::io::ethercat::test
