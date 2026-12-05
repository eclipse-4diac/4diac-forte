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

#include "../../../modules/ethercat/handler/bus_state.h"

namespace forte::eclipse4diac::io::ethercat {

  namespace {
    using EState = ECBusState::EState;
    using ECode = ECBusState::ECode;

    void checkBusStatus(const bool paEnabled, const EState paState, const ECode paCode, const std::string &paText) {
      const ECBusState::SBusStatus busStatus = ECBusState::getBusStatus(paEnabled, paState);
      BOOST_TEST((busStatus.mCode == paCode));
      BOOST_TEST(busStatus.mText == paText);
    }
  } // namespace

  BOOST_AUTO_TEST_SUITE(ECBusState_Tests)

  BOOST_AUTO_TEST_CASE(initiallyDisabledWithoutChange) {
    ECBusState busState;
    BOOST_TEST((busState.getState() == EState::Disabled));
    BOOST_TEST(!busState.takeChange());
  }

  BOOST_AUTO_TEST_CASE(newStateIsAChange) {
    ECBusState busState;
    busState.setState(EState::Operational);
    BOOST_TEST((busState.getState() == EState::Operational));
    BOOST_TEST(busState.takeChange());
  }

  BOOST_AUTO_TEST_CASE(sameStateIsNoChange) {
    ECBusState busState;
    busState.setState(EState::Operational);
    BOOST_TEST(busState.takeChange());
    busState.setState(EState::Operational);
    BOOST_TEST(!busState.takeChange());
  }

  BOOST_AUTO_TEST_CASE(takeChangeOnlyOnce) {
    ECBusState busState;
    busState.setState(EState::NotOperational);
    BOOST_TEST(busState.takeChange());
    BOOST_TEST(!busState.takeChange());
  }

  BOOST_AUTO_TEST_CASE(changesBetweenTakesAreOneChange) {
    ECBusState busState;
    busState.setState(EState::Operational);
    busState.setState(EState::NotOperational);
    BOOST_TEST(busState.takeChange());
    BOOST_TEST(!busState.takeChange());
    BOOST_TEST((busState.getState() == EState::NotOperational));
  }

  BOOST_AUTO_TEST_CASE(operationalIsOk) {
    checkBusStatus(true, EState::Operational, ECode::Ok, "OK");
  }

  BOOST_AUTO_TEST_CASE(notOperationalIsWorkingCounterError) {
    checkBusStatus(true, EState::NotOperational, ECode::WorkingCounterIncomplete,
                   "Error 4: Working counter incomplete.");
  }

  BOOST_AUTO_TEST_CASE(linkLostIsLinkError) {
    checkBusStatus(true, EState::LinkLost, ECode::LinkLost, "Error 1: Bus link lost.");
  }

  BOOST_AUTO_TEST_CASE(disabledWinsOverLinkLost) {
    // While the cycle is off the link state of the master is not updated.
    checkBusStatus(false, EState::LinkLost, ECode::Disabled, "Bus cycle disabled.");
  }

  BOOST_AUTO_TEST_CASE(cycleStateFollowsTheWorkingCounterWithLink) {
    BOOST_TEST((ECBusState::getCycleState(true, true) == EState::Operational));
    BOOST_TEST((ECBusState::getCycleState(true, false) == EState::NotOperational));
  }

  BOOST_AUTO_TEST_CASE(cycleStateIsLinkLostWithoutLink) {
    // A lost link wins over the working counter.
    BOOST_TEST((ECBusState::getCycleState(false, false) == EState::LinkLost));
    BOOST_TEST((ECBusState::getCycleState(false, true) == EState::LinkLost));
  }

  BOOST_AUTO_TEST_CASE(linkBackIsAChange) {
    ECBusState busState;
    busState.setState(ECBusState::getCycleState(true, true));
    BOOST_TEST(busState.takeChange());
    busState.setState(ECBusState::getCycleState(false, false));
    BOOST_TEST(busState.takeChange());
    busState.setState(ECBusState::getCycleState(true, true));
    BOOST_TEST(busState.takeChange());
    BOOST_TEST((busState.getState() == EState::Operational));
  }

  BOOST_AUTO_TEST_CASE(startingIsStarting) {
    checkBusStatus(true, EState::Starting, ECode::Starting, "Bus starting.");
  }

  BOOST_AUTO_TEST_CASE(enabledButNotSeenByBusThreadIsStarting) {
    checkBusStatus(true, EState::Disabled, ECode::Starting, "Bus starting.");
  }

  BOOST_AUTO_TEST_CASE(disabledWinsOverRunningBus) {
    // The bus thread has not seen the disable yet.
    checkBusStatus(false, EState::Operational, ECode::Disabled, "Bus cycle disabled.");
    checkBusStatus(false, EState::NotOperational, ECode::Disabled, "Bus cycle disabled.");
    checkBusStatus(false, EState::Starting, ECode::Disabled, "Bus cycle disabled.");
    checkBusStatus(false, EState::Disabled, ECode::Disabled, "Bus cycle disabled.");
  }

  BOOST_AUTO_TEST_CASE(setupFailedWinsOverDisabled) {
    checkBusStatus(true, EState::SetupFailed, ECode::SetupFailed, "Error 6: Bus setup failed.");
    checkBusStatus(false, EState::SetupFailed, ECode::SetupFailed, "Error 6: Bus setup failed.");
  }

  BOOST_AUTO_TEST_CASE(stoppedIsDisabled) {
    // The runtime error itself is reported on QO and STATUS.
    checkBusStatus(true, EState::Stopped, ECode::Disabled, "Bus cycle disabled.");
    checkBusStatus(false, EState::Stopped, ECode::Disabled, "Bus cycle disabled.");
  }

  BOOST_AUTO_TEST_CASE(codesMatchTheInterface) {
    // BUSSTATE values documented in the ECController type.
    BOOST_TEST(static_cast<unsigned int>(ECode::Ok) == 0U);
    BOOST_TEST(static_cast<unsigned int>(ECode::LinkLost) == 1U);
    BOOST_TEST(static_cast<unsigned int>(ECode::WorkingCounterIncomplete) == 4U);
    BOOST_TEST(static_cast<unsigned int>(ECode::SetupFailed) == 6U);
    BOOST_TEST(static_cast<unsigned int>(ECode::Disabled) == 7U);
    BOOST_TEST(static_cast<unsigned int>(ECode::Starting) == 8U);
  }

  BOOST_AUTO_TEST_SUITE_END()

} // namespace forte::eclipse4diac::io::ethercat
