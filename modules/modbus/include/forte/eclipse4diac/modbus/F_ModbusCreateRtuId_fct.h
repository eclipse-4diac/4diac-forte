/*************************************************************************
 * Copyright (c) 2026 Meisterschulen am Ostbahnhof
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * AI Disclosure: This file was generated from a function that was largely
 * AI-generated. The AI-generated portions are made available under CC0-1.0
 * and not subject to the project's licence. The human contributor has
 * reviewed and verified that the code is correct.
 *
 * SPDX-License-Identifier: EPL-2.0 and CC0-1.0
 * Assisted-by: Anthropic Claude (claude-opus-5-5)
 *
 * This file was generated using the 4DIAC FORTE Export Filter 3.3.0.202612091402!
 *************************************************************************/

#pragma once

#include "forte/funcbloc.h"
#include "forte/datatypes/forte_udint.h"
#include "forte/datatypes/forte_usint.h"
#include "forte/datatypes/forte_wstring.h"

namespace forte::eclipse4diac::modbus {
  class FORTE_F_ModbusCreateRtuId final : public CFunctionBlock {
      DECLARE_FIRMWARE_FB(FORTE_F_ModbusCreateRtuId)

    private:
      static const TEventID scmEventCNFID = 0;
      static const TEventID scmEventREQID = 0;

      void executeEvent(TEventID paEIID, CEventChainExecutionThread *const paECET) override;

      void readInputData(TEventID paEIID) override;
      void writeOutputData(TEventID paEIID) override;
      void setInitialValues() override;

    public:
      FORTE_F_ModbusCreateRtuId(StringId paInstanceNameId, CFBContainer &paContainer);

      CIEC_WSTRING var_device;
      CIEC_UDINT var_baudrate;
      CIEC_WSTRING var_parity;
      CIEC_USINT var_dataBits;
      CIEC_USINT var_stopBits;
      CIEC_WSTRING var_flowControl;
      CIEC_USINT var_slaveId;
      CIEC_UDINT var_pollFrequency;
      CIEC_WSTRING var_readAddresses;
      CIEC_WSTRING var_sendAddresses;

      CIEC_WSTRING var_;

      CEventConnection conn_CNF;

      CDataConnection *conn_device;
      CDataConnection *conn_baudrate;
      CDataConnection *conn_parity;
      CDataConnection *conn_dataBits;
      CDataConnection *conn_stopBits;
      CDataConnection *conn_flowControl;
      CDataConnection *conn_slaveId;
      CDataConnection *conn_pollFrequency;
      CDataConnection *conn_readAddresses;
      CDataConnection *conn_sendAddresses;

      COutDataConnection<CIEC_WSTRING> conn_;

      CIEC_ANY *getDI(size_t) override;
      CIEC_ANY *getDO(size_t) override;
      CEventConnection *getEOConUnchecked(TPortId) override;
      CDataConnection **getDIConUnchecked(TPortId) override;
      CDataConnection *getDOConUnchecked(TPortId) override;
  };

  CIEC_WSTRING func_F_ModbusCreateRtuId(const CIEC_WSTRING &st_lv_device, const CIEC_UDINT &st_lv_baudrate, const CIEC_WSTRING &st_lv_parity, const CIEC_USINT &st_lv_dataBits, const CIEC_USINT &st_lv_stopBits, const CIEC_WSTRING &st_lv_flowControl, const CIEC_USINT &st_lv_slaveId, const CIEC_UDINT &st_lv_pollFrequency, const CIEC_WSTRING &st_lv_readAddresses, const CIEC_WSTRING &st_lv_sendAddresses);
}

