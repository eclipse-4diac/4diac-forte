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
#include "forte/datatypes/forte_uint.h"
#include "forte/datatypes/forte_wstring.h"

namespace forte::eclipse4diac::modbus {
  class FORTE_F_ModbusCreateAddress final : public CFunctionBlock {
      DECLARE_FIRMWARE_FB(FORTE_F_ModbusCreateAddress)

    private:
      static const TEventID scmEventCNFID = 0;
      static const TEventID scmEventREQID = 0;

      void executeEvent(TEventID paEIID, CEventChainExecutionThread *const paECET) override;

      void readInputData(TEventID paEIID) override;
      void writeOutputData(TEventID paEIID) override;
      void setInitialValues() override;

    public:
      FORTE_F_ModbusCreateAddress(StringId paInstanceNameId, CFBContainer &paContainer);

      CIEC_WSTRING var_registerType;
      CIEC_UINT var_startAddress;
      CIEC_UINT var_endAddress;

      CIEC_WSTRING var_;

      CEventConnection conn_CNF;

      CDataConnection *conn_registerType;
      CDataConnection *conn_startAddress;
      CDataConnection *conn_endAddress;

      COutDataConnection<CIEC_WSTRING> conn_;

      CIEC_ANY *getDI(size_t) override;
      CIEC_ANY *getDO(size_t) override;
      CEventConnection *getEOConUnchecked(TPortId) override;
      CDataConnection **getDIConUnchecked(TPortId) override;
      CDataConnection *getDOConUnchecked(TPortId) override;
  };

  CIEC_WSTRING func_F_ModbusCreateAddress(const CIEC_WSTRING &st_lv_registerType, const CIEC_UINT &st_lv_startAddress, const CIEC_UINT &st_lv_endAddress);
}

