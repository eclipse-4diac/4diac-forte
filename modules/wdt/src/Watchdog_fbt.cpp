// Copyright (c) 2024, 2026 KT Elektronik GmbH
// SPDX-License-Identifier: EPL-2.0
#include "forte/Watchdog_fbt.h"
#include "forte/arch/wdt_backend.h"
#include <cstdio>
using namespace std::literals;
using namespace forte::literals;
namespace forte {
  namespace {
    constexpr int64_t cgMinTimeoutMs = 50;
    constexpr int64_t cgDefaultTimeoutNs = 2000000000LL;
    constexpr size_t cgStatusBufSize = 40;
    constexpr std::string_view TypeHash =
        "v2:SHA3-512:1zNzNKuvGm2LO3H5FHjknIqbNE7oLNL7c5UC4qusqfDtTNTjTXoMTBE1kLVnzGCSqtFZcPGhz8NnZrY6VId8rQ=="sv;
    const auto cEventInputNames = std::array{"INIT"_STRID, "REQ"_STRID};
    const auto cEventInputTypeIds = std::array{"EInit"_STRID, "Event"_STRID};
    const auto cEventOutputNames = std::array{"INITO"_STRID, "CNF"_STRID};
    const auto cEventOutputTypeIds = std::array{"EInit"_STRID, "Event"_STRID};
    const auto cDataInputNames = std::array{"QI"_STRID, "DT"_STRID, "PAUSE_IN_DEBUG"_STRID};
    const auto cDataOutputNames = std::array{"QO"_STRID, "DT_O"_STRID, "STATUS"_STRID};
    const SFBInterfaceSpec cFBInterfaceSpec = {.mEINames = cEventInputNames,
                                               .mEITypeNames = cEventInputTypeIds,
                                               .mEONames = cEventOutputNames,
                                               .mEOTypeNames = cEventOutputTypeIds,
                                               .mDINames = cDataInputNames,
                                               .mDONames = cDataOutputNames,
                                               .mDIONames = {},
                                               .mSocketNames = {},
                                               .mPlugNames = {}};
    CIEC_STRING formatWdtStatus(const int64_t paTimeoutMs) {
      char sbuf[cgStatusBufSize];
      const int slen = std::snprintf(sbuf, sizeof(sbuf), "OK (%lldms)", static_cast<long long>(paTimeoutMs));
      return (slen > 0 && static_cast<size_t>(slen) < sizeof(sbuf)) ? CIEC_STRING(sbuf, static_cast<size_t>(slen))
                                                                    : "OK"_STRING;
    }
  } // namespace
  DEFINE_FIRMWARE_FB(FORTE_Watchdog, "eclipse4diac::io::Watchdog"_STRID, TypeHash)
  FORTE_Watchdog::FORTE_Watchdog(const StringId paInstanceNameId, CFBContainer &paContainer) :
      CFunctionBlock(paContainer, cFBInterfaceSpec, paInstanceNameId),
      var_QI(0_BOOL),
      var_DT(CIEC_TIME(cgDefaultTimeoutNs)),
      var_PAUSE_IN_DEBUG(1_BOOL),
      var_QO(0_BOOL),
      var_DT_O(0_TIME),
      var_STATUS(""_STRING),
      conn_INITO(*this, 0),
      conn_CNF(*this, 1),
      conn_QI(nullptr),
      conn_DT(nullptr),
      conn_PAUSE_IN_DEBUG(nullptr),
      conn_QO(*this, 0, var_QO),
      conn_DT_O(*this, 1, var_DT_O),
      conn_STATUS(*this, 2, var_STATUS) {
  }
  FORTE_Watchdog::~FORTE_Watchdog() {
    disableWatchdog();
  }
  void FORTE_Watchdog::setInitialValues() {
    CFunctionBlock::setInitialValues();
    var_QI = 0_BOOL;
    var_DT = CIEC_TIME(cgDefaultTimeoutNs);
    var_PAUSE_IN_DEBUG = 1_BOOL;
    var_QO = 0_BOOL;
    var_DT_O = 0_TIME;
    var_STATUS = ""_STRING;
  }
  void FORTE_Watchdog::readInputData(const TEventID paEIID) {
    if (paEIID == scmEventINITID) {
      readData(0, var_QI, conn_QI);
      readData(1, var_DT, conn_DT);
      readData(2, var_PAUSE_IN_DEBUG, conn_PAUSE_IN_DEBUG);
    }
  }
  void FORTE_Watchdog::writeOutputData(const TEventID paEIID) {
    if (paEIID == scmEventINITOID || paEIID == scmEventCNFID) {
      writeData(3, var_QO, conn_QO);
      writeData(4, var_DT_O, conn_DT_O);
      writeData(5, var_STATUS, conn_STATUS);
    }
  }
  CIEC_ANY *FORTE_Watchdog::getDI(const size_t paIndex) {
    switch (paIndex) {
      case 0: return &var_QI;
      case 1: return &var_DT;
      case 2: return &var_PAUSE_IN_DEBUG;
      default: return nullptr;
    }
  }
  CIEC_ANY *FORTE_Watchdog::getDO(const size_t paIndex) {
    switch (paIndex) {
      case 0: return &var_QO;
      case 1: return &var_DT_O;
      case 2: return &var_STATUS;
      default: return nullptr;
    }
  }
  CEventConnection *FORTE_Watchdog::getEOConUnchecked(const TPortId paIndex) {
    switch (paIndex) {
      case 0: return &conn_INITO;
      case 1: return &conn_CNF;
      default: return nullptr;
    }
  }
  CDataConnection **FORTE_Watchdog::getDIConUnchecked(const TPortId paIndex) {
    switch (paIndex) {
      case 0: return &conn_QI;
      case 1: return &conn_DT;
      case 2: return &conn_PAUSE_IN_DEBUG;
      default: return nullptr;
    }
  }
  CDataConnection *FORTE_Watchdog::getDOConUnchecked(const TPortId paIndex) {
    switch (paIndex) {
      case 0: return &conn_QO;
      case 1: return &conn_DT_O;
      case 2: return &conn_STATUS;
      default: return nullptr;
    }
  }
  void FORTE_Watchdog::disableWatchdog() {
    if (mChannelId >= 0) {
      forte::wdt::unregisterChannel(mChannelId);
      mChannelId = -1;
    }
  }
  EMGMResponse FORTE_Watchdog::changeExecutionState(const EMGMCommandType paCommand) {
    const EMGMResponse retVal = CFunctionBlock::changeExecutionState(paCommand);
    if (paCommand == EMGMCommandType::Stop || paCommand == EMGMCommandType::Kill) {
      disableWatchdog();
    }
    return retVal;
  }
  void FORTE_Watchdog::executeEvent(const TEventID paEIID, CEventChainExecutionThread *const paECET) {
    switch (paEIID) {
      case scmEventINITID: {
        disableWatchdog();
        if (!var_QI) {
          var_QO = false_BOOL;
          var_DT_O = 0_TIME;
          var_STATUS = "Disabled"_STRING;
          sendOutputEvent(scmEventINITOID, paECET);
          break;
        }
        const auto timeoutMs = var_DT.getInMilliSeconds();
        if (timeoutMs < cgMinTimeoutMs || timeoutMs > 0xFFFFFFFFLL) {
          var_QO = false_BOOL;
          var_DT_O = 0_TIME;
          var_STATUS = "Invalid timeout (<50ms)"_STRING;
          sendOutputEvent(scmEventINITOID, paECET);
          break;
        }
        mChannelId = forte::wdt::registerChannel(static_cast<uint32_t>(timeoutMs));
        if (mChannelId < 0) {
          var_QO = false_BOOL;
          var_DT_O = 0_TIME;
          var_STATUS = "Channel registration failed"_STRING;
          sendOutputEvent(scmEventINITOID, paECET);
          break;
        }
        var_QO = true_BOOL;
        var_DT_O.setFromMilliSeconds(timeoutMs);
        var_STATUS = formatWdtStatus(timeoutMs);
        sendOutputEvent(scmEventINITOID, paECET);
        break;
      }
      case scmEventREQID: {
        if (mChannelId < 0) {
          var_QO = false_BOOL;
          var_STATUS = "Not initialized"_STRING;
          sendOutputEvent(scmEventCNFID, paECET);
          break;
        }
        if (!forte::wdt::feedChannel(mChannelId)) {
          var_QO = false_BOOL;
          var_STATUS = "Feed failed"_STRING;
        } else {
          var_QO = true_BOOL;
        }
        sendOutputEvent(scmEventCNFID, paECET);
        break;
      }
      default: break;
    }
  }
} // namespace forte
