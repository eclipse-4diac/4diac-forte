/*******************************************************************************
 * Copyright (c) 2026 MSR Software GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Tim Grocki - initial API and implementation
 *******************************************************************************/
#include <boost/test/unit_test.hpp>

#include "../../core/fbcontainermock.h"
#include "../../core/fbtests/fbtestfixture.h"
#include "../../../modules/ethercat/types/ECController.h"

using namespace forte::literals;

namespace forte::eclipse4diac::io::ethercat {

  BOOST_AUTO_TEST_SUITE(ECController_Tests)

  BOOST_AUTO_TEST_CASE(updateIntervalDefaultIsPositive) {
    FORTE_ECController fb("ECController"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_TEST(fb.var_UpdateInterval.getInNanoSeconds() > 0);
  }

  BOOST_AUTO_TEST_CASE(updateIntervalResetMatchesConstructorDefault) {
    FORTE_ECController fb("ECController"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    const auto defaultInterval = fb.var_UpdateInterval.getInNanoSeconds();
    fb.var_UpdateInterval = 0_TIME;
    BOOST_TEST((fb.changeExecutionState(EMGMCommandType::Start) == EMGMResponse::Ready));
    BOOST_TEST((fb.changeExecutionState(EMGMCommandType::Stop) == EMGMResponse::Ready));
    BOOST_TEST((fb.changeExecutionState(EMGMCommandType::Reset) == EMGMResponse::Ready));
    BOOST_TEST(fb.var_UpdateInterval.getInNanoSeconds() == defaultInterval);
  }

  BOOST_AUTO_TEST_CASE(busStatusOutputsAreDataOutputs) {
    FORTE_ECController fb("ECController"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_TEST(fb.getDataOutput("BUSSTATE"_STRID) == &fb.var_BUSSTATE);
    BOOST_TEST(fb.getDataOutput("BUSSTATUS"_STRID) == &fb.var_BUSSTATUS);
  }

  BOOST_AUTO_TEST_CASE(busStatusStartsAndResetsToDisabled) {
    FORTE_ECController fb("ECController"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_TEST(static_cast<CIEC_UINT::TValueType>(fb.var_BUSSTATE) == 7U);
    fb.var_BUSSTATE = CIEC_UINT(4);
    fb.var_BUSSTATUS = "Error 4: Working counter incomplete."_STRING;
    BOOST_TEST((fb.changeExecutionState(EMGMCommandType::Start) == EMGMResponse::Ready));
    BOOST_TEST((fb.changeExecutionState(EMGMCommandType::Stop) == EMGMResponse::Ready));
    BOOST_TEST((fb.changeExecutionState(EMGMCommandType::Reset) == EMGMResponse::Ready));
    BOOST_TEST(static_cast<CIEC_UINT::TValueType>(fb.var_BUSSTATE) == 7U);
    BOOST_TEST(fb.var_BUSSTATUS.getStorage() == "Bus cycle disabled.");
  }

  BOOST_AUTO_TEST_CASE(outputEventCarriesTheCurrentBusStatus) {
    FORTE_ECController fb("ECController"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_TEST(fb.initialize());
    BOOST_TEST((fb.changeExecutionState(EMGMCommandType::Start) == EMGMResponse::Ready));
    fb.var_BUSSTATE = CIEC_UINT(4);
    fb.var_BUSSTATUS = "Error 4: Working counter incomplete."_STRING;
    fb.receiveInputEvent(1, nullptr); // REQ without controller
    BOOST_TEST(static_cast<CIEC_UINT::TValueType>(fb.var_BUSSTATE) == 7U);
    BOOST_TEST(fb.var_BUSSTATUS.getStorage() == "Bus cycle disabled.");
  }

  BOOST_AUTO_TEST_SUITE_END()

  struct ECController_TestFixture : public test::CFBTestFixtureBase {
      ECController_TestFixture() : CFBTestFixtureBase("eclipse4diac::io::ethercat::ECController"_STRID) {
        setInputData({&mInQI, &mInEnable, &mInControllerId, &mInUpdateInterval});
        setOutputData({&mOutQO, &mOutSTATUS, &mOutBUSSTATE, &mOutBUSSTATUS});
        setup();
      }

      CIEC_BOOL mInQI;
      CIEC_BOOL mInEnable;
      CIEC_UINT mInControllerId;
      CIEC_TIME mInUpdateInterval;
      CIEC_BOOL mOutQO;
      CIEC_WSTRING mOutSTATUS;
      CIEC_UINT mOutBUSSTATE;
      CIEC_STRING mOutBUSSTATUS;
  };

  BOOST_FIXTURE_TEST_SUITE(ECController_BusStatusTests, ECController_TestFixture)

  BOOST_AUTO_TEST_CASE(reqWithoutInitReportsDisabledBus) {
    mInEnable = true_BOOL;
    triggerEvent(1); // REQ
    BOOST_TEST(checkForSingleOutputEventOccurence(1)); // CNF, no IND
    BOOST_TEST(!mOutQO);
    BOOST_TEST(static_cast<CIEC_UINT::TValueType>(mOutBUSSTATE) == 7U);
    BOOST_TEST(mOutBUSSTATUS.getStorage() == "Bus cycle disabled.");
  }

  BOOST_AUTO_TEST_CASE(initWithQiFalseReportsDisabledBus) {
    mInQI = false_BOOL;
    triggerEvent(0); // INIT
    BOOST_TEST(checkForSingleOutputEventOccurence(0)); // INITO
    BOOST_TEST(!mOutQO);
    BOOST_TEST(static_cast<CIEC_UINT::TValueType>(mOutBUSSTATE) == 7U);
    BOOST_TEST(mOutBUSSTATUS.getStorage() == "Bus cycle disabled.");
  }

  BOOST_AUTO_TEST_SUITE_END()

} // namespace forte::eclipse4diac::io::ethercat
