/*******************************************************************************
 * Copyright (c) 2026 Sichuan Qunyuan Technology Co., Ltd.
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Zijun Tang - initial API and implementation
 *******************************************************************************/

#pragma once

#include "forte/io/configFB/io_adapter_multi.h"
#include "forte/datatypes/forte_uint.h"

namespace forte::eclipse4diac::io::ethercat {

  //! EtherCAT Ethernet port (ESI port type MII, physics Y, 100BASE-TX, RJ45): controller, EtherCAT devices, coupler X1/X2. Adapters of different physics cannot be connected.
  class FORTE_ECEthAdapter : public forte::io::IOConfigFBMultiAdapter {
    DECLARE_ADAPTER_TYPE(FORTE_ECEthAdapter)

    public:
      static const TEventID scmEventINITOID = 0;
      static const TEventID scmEventINITID = 0;

      TEventID evt_INITO() {
        return getParentAdapterListEventID() + scmEventINITOID;
      }

      TEventID evt_INIT() {
        return getParentAdapterListEventID() + scmEventINITID;
      }

      ~FORTE_ECEthAdapter() override = default;

      void setInitialValues() override;

      CIEC_ANY *getDeviceConfigPin(int) override {
        return nullptr;
      }

    protected:
      FORTE_ECEthAdapter(CFBContainer &paContainer,
                         const SFBInterfaceSpec &paInterfaceSpec,
                         const forte::StringId paInstanceNameId,
                         TForteUInt8 paParentAdapterlistID);
  };

  class FORTE_ECEthAdapter_Socket;

  class FORTE_ECEthAdapter_Plug final : public FORTE_ECEthAdapter {
    public:
      FORTE_ECEthAdapter_Plug(forte::StringId paInstanceNameId,
                              CFBContainer &paContainer,
                              TForteUInt8 paParentAdapterlistID);
      ~FORTE_ECEthAdapter_Plug() override = default;

      void readInputData(TEventID paEIID) override;
      void writeOutputData(TEventID paEIID) override;

      CEventConnection conn_INITO;

      CDataConnection *conn_QI;
      CDataConnection *conn_ControllerId;
      CDataConnection *conn_Index;

      COutDataConnection<CIEC_BOOL> conn_QO;

    protected:
      CEventConnection *getEOConUnchecked(TPortId paEONum) override;
      CIEC_ANY *getDI(TPortId paDINum) override;
      CDataConnection **getDIConUnchecked(TPortId paDINum) override;
      CDataConnection *getDOConUnchecked(TPortId paDONum) override;
      CIEC_ANY *getDO(TPortId paDONum) override;

    private:
      FORTE_ECEthAdapter_Socket *getSocket();
  };

  class FORTE_ECEthAdapter_Socket final : public FORTE_ECEthAdapter {
    public:
      FORTE_ECEthAdapter_Socket(forte::StringId paInstanceNameId,
                                CFBContainer &paContainer,
                                TForteUInt8 paParentAdapterlistID);
      ~FORTE_ECEthAdapter_Socket() override = default;

      void readInputData(TEventID paEIID) override;
      void writeOutputData(TEventID paEIID) override;

      CDataConnection *conn_QO;

      CEventConnection conn_INIT;

      COutDataConnection<CIEC_BOOL> conn_QI;
      COutDataConnection<CIEC_UINT> conn_ControllerId;
      COutDataConnection<CIEC_UINT> conn_Index;

    protected:
      CEventConnection *getEOConUnchecked(TPortId paEONum) override;
      CIEC_ANY *getDI(TPortId paDINum) override;
      CDataConnection **getDIConUnchecked(TPortId paDINum) override;
      CDataConnection *getDOConUnchecked(TPortId paDONum) override;
      CIEC_ANY *getDO(TPortId paDONum) override;

    private:
      FORTE_ECEthAdapter_Plug *getPlug() {
        return static_cast<FORTE_ECEthAdapter_Plug *>(getPeer());
      }
  };
}
