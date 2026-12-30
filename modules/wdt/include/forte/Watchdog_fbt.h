// Copyright (c) 2024, 2026 KT Elektronik GmbH
// SPDX-License-Identifier: EPL-2.0
#pragma once
#include "forte/funcbloc.h"
#include "forte/datatypes/forte_bool.h"
#include "forte/datatypes/forte_string.h"
#include "forte/datatypes/forte_time.h"
namespace forte {
  class FORTE_Watchdog final : public CFunctionBlock {
      DECLARE_FIRMWARE_FB(FORTE_Watchdog)
    private:
      static const TEventID scmEventINITID = 0;
      static const TEventID scmEventREQID = 1;
      static const TEventID scmEventINITOID = 0;
      static const TEventID scmEventCNFID = 1;
      void executeEvent(TEventID paEIID, CEventChainExecutionThread *const paECET) override;
      EMGMResponse changeExecutionState(EMGMCommandType paCommand) override;
      void readInputData(TEventID paEIID) override;
      void writeOutputData(TEventID paEIID) override;
      void setInitialValues() override;
      int mChannelId{-1};
      void disableWatchdog();

    public:
      FORTE_Watchdog(StringId paInstanceNameId, CFBContainer &paContainer);
      ~FORTE_Watchdog() override;
      CIEC_BOOL var_QI;
      CIEC_TIME var_DT;
      CIEC_BOOL var_PAUSE_IN_DEBUG;
      CIEC_BOOL var_QO;
      CIEC_TIME var_DT_O;
      CIEC_STRING var_STATUS;
      CEventConnection conn_INITO;
      CEventConnection conn_CNF;
      CDataConnection *conn_QI;
      CDataConnection *conn_DT;
      CDataConnection *conn_PAUSE_IN_DEBUG;
      COutDataConnection<CIEC_BOOL> conn_QO;
      COutDataConnection<CIEC_TIME> conn_DT_O;
      COutDataConnection<CIEC_STRING> conn_STATUS;
      CIEC_ANY *getDI(size_t) override;
      CIEC_ANY *getDO(size_t) override;
      CEventConnection *getEOConUnchecked(TPortId) override;
      CDataConnection **getDIConUnchecked(TPortId) override;
      CDataConnection *getDOConUnchecked(TPortId) override;
  };
} // namespace forte
