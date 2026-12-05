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
 *   Tim Grocki - initial API and implementation and/or initial documentation
 *******************************************************************************/

#include "bus_state.h"

#include <utility>

namespace forte::eclipse4diac::io::ethercat {

  namespace {
    std::string formatError(const ECBusState::ECode paCode, const char *const paText) {
      return "Error " + std::to_string(static_cast<unsigned int>(paCode)) + ": " + paText;
    }
  } // namespace

  ECBusState::SBusStatus ECBusState::getBusStatus(const bool paEnabled, const EState paState) {
    if (paState == EState::SetupFailed) {
      return {ECode::SetupFailed, formatError(ECode::SetupFailed, "Bus setup failed.")};
    }
    if (!paEnabled || paState == EState::Stopped) {
      return {ECode::Disabled, "Bus cycle disabled."};
    }
    switch (paState) {
      case EState::Operational: return {ECode::Ok, "OK"};
      case EState::LinkLost: return {ECode::LinkLost, formatError(ECode::LinkLost, "Bus link lost.")};
      case EState::NotOperational:
        return {ECode::WorkingCounterIncomplete,
                formatError(ECode::WorkingCounterIncomplete, "Working counter incomplete.")};
      default:
        // Starting, or Disabled while the bus thread has not seen the enable yet.
        return {ECode::Starting, "Bus starting."};
    }
  }

  ECBusState::EState ECBusState::getCycleState(const bool paLinkUp, const bool paWorkingCounterComplete) {
    if (!paLinkUp) {
      return EState::LinkLost;
    }
    return paWorkingCounterComplete ? EState::Operational : EState::NotOperational;
  }

  void ECBusState::setState(const EState paState) {
    if (mState.exchange(paState) != paState) {
      mChanged = true;
    }
  }

  bool ECBusState::takeChange() {
    return std::exchange(mChanged, false);
  }

} // namespace forte::eclipse4diac::io::ethercat
