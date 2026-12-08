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
 *   Moritz Pflaum - initial API and implementation
 *******************************************************************************/

#pragma once

#include "ECDevice.h"
#include "ECEbusAdapter.h"

namespace forte::eclipse4diac::io::ethercat {

  /*! @brief Terminal-bus coupler (e.g. EK1100): ECEthIn (X1 IN), ECEbusOut to its terminals, ECEthOut (X2 OUT).
   *
   * INIT runs the E-Bus branch first and then the Ethernet branch, the order of the EtherCAT positions. The Ethernet branch
   * starts at the next free device index of the bus. INITO goes upstream when both branches confirmed; QO is
   * the AND of this device and both branches. Deinitialization runs in reverse order.
   */
  class FORTE_ECEbusCoupler : public FORTE_ECDeviceBase {
      DECLARE_GENERIC_FIRMWARE_FB(FORTE_ECEbusCoupler)

    public:
      FORTE_ECEbusCoupler(forte::StringId paInstanceNameId, CFBContainer &paContainer);

    protected:
      bool createInterfaceSpec(const char *paConfigString, SFBInterfaceSpec &paInterfaceSpec) override;
      void executeEvent(TEventID paEIID, CEventChainExecutionThread *const paECET) override;

      forte::IPlugPin *getPlugPinUnchecked(size_t paIndex) override;
      forte::ISocketPin *getSocketPinUnchecked(size_t paIndex) override;

      forte::CSocketPin<FORTE_ECEthAdapter_Socket> var_ECEthIn;
      forte::CPlugPin<FORTE_ECEbusAdapter_Plug> var_ECEbusOut;
      forte::CPlugPin<FORTE_ECEthAdapter_Plug> var_ECEthOut;

    private:
      bool hasEbusBranch();
      bool hasEthBranch();

      //! Sends INIT with QI of ECEthIn to one branch.
      void initBranch(forte::io::IOConfigFBMultiAdapter &paBranch,
                      const CIEC_UINT &paIndex,
                      CEventChainExecutionThread *const paECET);
      void initEthBranch(CEventChainExecutionThread *const paECET);
      void deInitBranch(forte::io::IOConfigFBMultiAdapter &paBranch, CEventChainExecutionThread *const paECET);

      //! Sends INITO upstream with QO of this device AND the QO of the connected branches.
      void confirmInit(CEventChainExecutionThread *const paECET);

      bool mEbusQO{true};
      bool mEthQO{true};
      bool mEthStarted{false};
  };

} // namespace forte::eclipse4diac::io::ethercat
