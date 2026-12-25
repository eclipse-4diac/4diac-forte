/*******************************************************************************
 * Copyright (c) 2026 Thomas Oellinger
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Thomas Oellinger - initial implementation
 *******************************************************************************/

#pragma once

#include "forte/io/configFB/io_slave_multi.h"
#include "forte/datatypes/forte_string.h"
#include "MCCBusAdapter.h"
#include "../MCCDaqHatController.h"
#include "../mccdaqhat_api.h"

#include <cstddef>
#include <string>

namespace forte::eclipse4diac::io::mccdaqhat {

  /*! @brief Common part of the MCC device FBs.
   *
   * DI 0 is QI and DI 1 is Address in every MCC device. The device registers its jumper address with the controller
   * before the framework runs isSlaveAvailable()/checkSlaveType(), so both checks look at the configured address
   * instead of the position in the adapter chain.
   */
  class MCCIODevice : public forte::io::IOConfigFBMultiSlave {
    public:
      MCCIODevice(HatType paType,
               CFBContainer &paContainer,
               const SFBInterfaceSpec &paInterfaceSpec,
               const forte::StringId paInstanceNameId);

      forte::CSocketPin<FORTE_MCCBusAdapter_Socket> var_BusAdapterIn;
      forte::CPlugPin<FORTE_MCCBusAdapter_Plug> var_BusAdapterOut;

      forte::IPlugPin *getPlugPinUnchecked(size_t) override;
      forte::ISocketPin *getSocketPinUnchecked(size_t) override;

    protected:
      void executeEvent(TEventID paEIID, CEventChainExecutionThread *const paECET) override;

      virtual unsigned int getConfiguredAddress() = 0;

      //! Checks the mapping of a MAP against the last INIT; returns the STATUS text, or an empty string if it fits
      virtual std::string checkRemap() = 0;

      MCCDaqHatController &getMCCController() {
        return static_cast<MCCDaqHatController &>(getController());
      }

      //! Registers one channel as IO handle if its id is not empty
      void addChannel(CIEC_STRING &paId,
                      forte::io::IOMapper::Direction paDirection,
                      MCCDaqHatController::HandleKind paKind,
                      uint8_t paChannel);

      //! Storage for the text returned by init(); the framework copies it into STATUS
      std::string mInitError;

      //! True once init() configured the board; checkRemap() compares against that configuration
      bool mConfigured = false;

    private:
      //! The last MAP was refused, so STATUS still shows why
      bool mMapRefused = false;

      bool createSlaveHandler() override;
  };

} // namespace forte::eclipse4diac::io::mccdaqhat
