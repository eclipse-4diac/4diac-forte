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

#pragma once

#include <atomic>
#include <cstdint>
#include <string>

namespace forte::eclipse4diac::io::ethercat {

  /*! @brief State of the EtherCAT bus cycle.
   *
   * Only the bus thread sets the state and uses the change flag, so only the state is atomic. The ECController only
   * reads the state.
   */
  class ECBusState {
    public:
      enum class EState {
        //! The bus cycle is not enabled (Enable = FALSE or no REQ yet).
        Disabled,
        //! The bus cycle is enabled, the master is not configured and activated yet.
        Starting,
        //! Configuring or activating the master failed. The bus does not run until the controller is
        //! initialised again.
        SetupFailed,
        //! The bus cycle runs but the working counter of the process data is not complete.
        NotOperational,
        //! The bus cycle runs and all devices exchange process data.
        Operational,
        //! The bus cycle runs but the master has no link on its network interface (e.g. cable pulled).
        LinkLost,
        //! The bus thread ended after a runtime error, which the ECController reports on QO and STATUS. The bus does
        //! not run until the controller is initialised again.
        Stopped
      };

      /*! @brief Values of the BUSSTATE output of the ECController.
       *
       * The values are part of the FB interface: a code keeps its meaning, new codes are added. Codes 2, 3 and 5
       * are reserved for faults that are not detected yet (no device responds, device not in OP, not all configured
       * devices respond).
       */
      enum class ECode : std::uint16_t {
        Ok = 0,
        LinkLost = 1,
        WorkingCounterIncomplete = 4,
        SetupFailed = 6,
        Disabled = 7,
        Starting = 8
      };

      //! Values of the BUSSTATE and BUSSTATUS outputs of the ECController.
      struct SBusStatus {
          ECode mCode;
          std::string mText;
      };

      /*! @brief Bus status as the ECController reports it.
       *
       * @param paEnabled true if the ECController has enabled the bus cycle
       * @param paState state set by the bus thread, which may not have seen the last enable yet
       * @return code and text for BUSSTATE and BUSSTATUS: "OK" for code 0, the text alone for codes 7 and 8,
       *         otherwise "Error <code>: <text>"
       */
      static SBusStatus getBusStatus(bool paEnabled, EState paState);

      /*! @brief State of a running bus cycle.
       *
       * A lost link wins over the working counter, which is incomplete as well then.
       *
       * @param paLinkUp true if the master has a link on its network interface
       * @param paWorkingCounterComplete true if all devices exchanged the process data in this cycle
       */
      static EState getCycleState(bool paLinkUp, bool paWorkingCounterComplete);

      EState getState() const {
        return mState.load();
      }

      //! Sets the state; a different state is a change.
      void setState(EState paState);

      /*! @brief Takes a state change that has not been reported yet.
       *
       * @return true if the state changed since the last call that returned true
       */
      bool takeChange();

    private:
      std::atomic<EState> mState{EState::Disabled};
      bool mChanged{false};
  };

} // namespace forte::eclipse4diac::io::ethercat
