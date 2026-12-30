/*************************************************************************
 *** Copyright (c) 2024, 2026 KT Elektronik GmbH
 ***
 *** This program and the accompanying materials are made
 *** available under the terms of the Eclipse Public License 2.0
 *** which is available at https://www.eclipse.org/legal/epl-2.0/
 ***
 *** SPDX-License-Identifier: EPL-2.0
 *************************************************************************/

#pragma once

#include <vector>
#include "forte/ZephyrIOBase.h"
#include "forte/datatypes/forte_bool.h"
#include "forte/datatypes/forte_string.h"
#include "forte/datatypes/forte_time.h"
#include "forte/datatypes/forte_struct.h"
#include "forte/datatypes/forte_udint.h"

namespace forte {
  class FORTE_ZephyrIO final : public FORTE_ZephyrIOBase {
      DECLARE_FIRMWARE_FB(FORTE_ZephyrIO)

    private:
      static const TEventID scmEventINITID = 0;

      static const TEventID scmEventINITOID = 0;
      static const TEventID scmEventINDID = 1;

      std::vector<CIEC_STRING> mPortIds;
      std::vector<CDataConnection *> mPortIdConns;

      CIEC_BOOL var_QI;
      CIEC_TIME var_UpdateInterval;
      CIEC_STRUCT *mSafeCfg{nullptr};
      CIEC_BOOL var_WDT_DEV_MODE;
      CIEC_TIME var_SWAP_TIMEOUT;

      CIEC_BOOL var_QO;
      CIEC_STRING var_STATUS;

      CEventConnection conn_INITO;
      CEventConnection conn_IND;

      CDataConnection *conn_QI;
      CDataConnection *conn_UpdateInterval;
      CDataConnection *conn_SAFE_CFG;
      CDataConnection *conn_WDT_DEV_MODE;
      CDataConnection *conn_SWAP_TIMEOUT;

      COutDataConnection<CIEC_BOOL> conn_QO;
      COutDataConnection<CIEC_STRING> conn_STATUS;

      void readInputData(TEventID paEIID) override;
      void writeOutputData(TEventID paEIID) override;
      void setInitialValues() override;

    protected:
      void setConfig() override;
      void onStartup(CEventChainExecutionThread *paECET) override;

    public:
      FORTE_ZephyrIO(StringId paInstanceNameId, CFBContainer &paContainer);

      CIEC_ANY *getDI(size_t paIndex) override;
      CIEC_ANY *getDO(size_t paIndex) override;
      CEventConnection *getEOConUnchecked(TPortId paIndex) override;
      CDataConnection **getDIConUnchecked(TPortId paIndex) override;
      CDataConnection *getDOConUnchecked(TPortId paIndex) override;
  };
} // namespace forte
