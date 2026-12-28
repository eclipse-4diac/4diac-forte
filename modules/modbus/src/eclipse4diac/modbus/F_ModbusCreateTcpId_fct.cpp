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

#include "forte/eclipse4diac/modbus/F_ModbusCreateTcpId_fct.h"

#include "forte/datatypes/forte_udint.h"
#include "forte/datatypes/forte_uint.h"
#include "forte/datatypes/forte_usint.h"
#include "forte/datatypes/forte_wstring.h"
#include "forte/eclipse4diac/modbus/F_ModbusCreateTcpId_fct.h"
#include "forte/iec61131_functions/func_CONCAT.h"
#include "forte/iec61131_functions/func_UDINT_AS_WSTRING.h"
#include "forte/iec61131_functions/func_UINT_AS_WSTRING.h"
#include "forte/iec61131_functions/func_USINT_AS_WSTRING.h"

using namespace std::literals;
using namespace forte::literals;

namespace forte::eclipse4diac::modbus {
  namespace {
    constexpr std::string_view TypeHash =""sv;

    const auto cEventInputNames = std::array{"REQ"_STRID};
    const auto cEventOutputNames = std::array{"CNF"_STRID};
    const auto cDataInputNames = std::array{"host"_STRID, "port"_STRID, "slaveId"_STRID, "pollFrequency"_STRID, "readAddresses"_STRID, "sendAddresses"_STRID};
    const auto cDataOutputNames = std::array{""_STRID};
    const SFBInterfaceSpec cFBInterfaceSpec = {
        .mEINames = cEventInputNames,
        .mEITypeNames = {},
        .mEONames = cEventOutputNames,
        .mEOTypeNames = {},
        .mDINames = cDataInputNames,
        .mDONames = cDataOutputNames,
        .mDIONames = {},
        .mSocketNames = {},
        .mPlugNames = {},
    };

    CIEC_WSTRING func_F_ModbusCreateTcpId__impl(const CIEC_WSTRING &st_lv_host, const CIEC_UINT &st_lv_port, const CIEC_USINT &st_lv_slaveId, const CIEC_UDINT &st_lv_pollFrequency, const CIEC_WSTRING &st_lv_readAddresses, const CIEC_WSTRING &st_lv_sendAddresses);
  }

  DEFINE_FIRMWARE_FB(FORTE_F_ModbusCreateTcpId, "eclipse4diac::modbus::F_ModbusCreateTcpId"_STRID, TypeHash)

  FORTE_F_ModbusCreateTcpId::FORTE_F_ModbusCreateTcpId(const StringId paInstanceNameId, CFBContainer &paContainer) :
      CFunctionBlock(paContainer, cFBInterfaceSpec, paInstanceNameId),
      var_host(u""_WSTRING),
      var_port(0_UINT),
      var_slaveId(0_USINT),
      var_pollFrequency(0_UDINT),
      var_readAddresses(u""_WSTRING),
      var_sendAddresses(u""_WSTRING),
      var_(u""_WSTRING),
      conn_CNF(*this, 0),
      conn_host(nullptr),
      conn_port(nullptr),
      conn_slaveId(nullptr),
      conn_pollFrequency(nullptr),
      conn_readAddresses(nullptr),
      conn_sendAddresses(nullptr),
      conn_(*this, 0, var_) {
  }

  void FORTE_F_ModbusCreateTcpId::setInitialValues() {
    CFunctionBlock::setInitialValues();
    var_host = u""_WSTRING;
    var_port = 0_UINT;
    var_slaveId = 0_USINT;
    var_pollFrequency = 0_UDINT;
    var_readAddresses = u""_WSTRING;
    var_sendAddresses = u""_WSTRING;
    var_ = u""_WSTRING;
  }

  void FORTE_F_ModbusCreateTcpId::readInputData(const TEventID paEIID) {
    switch(paEIID) {
      case scmEventREQID: {
        readData(0, var_host, conn_host);
        readData(1, var_port, conn_port);
        readData(2, var_slaveId, conn_slaveId);
        readData(3, var_pollFrequency, conn_pollFrequency);
        readData(4, var_readAddresses, conn_readAddresses);
        readData(5, var_sendAddresses, conn_sendAddresses);
        break;
      }
      default:
        break;
    }
  }

  void FORTE_F_ModbusCreateTcpId::writeOutputData(const TEventID paEIID) {
    switch(paEIID) {
      case scmEventCNFID: {
        writeData(6, var_, conn_);
        break;
      }
      default:
        break;
    }
  }

  CIEC_ANY *FORTE_F_ModbusCreateTcpId::getDI(const size_t paIndex) {
    switch(paIndex) {
      case 0: return &var_host;
      case 1: return &var_port;
      case 2: return &var_slaveId;
      case 3: return &var_pollFrequency;
      case 4: return &var_readAddresses;
      case 5: return &var_sendAddresses;
    }
    return nullptr;
  }

  CIEC_ANY *FORTE_F_ModbusCreateTcpId::getDO(const size_t paIndex) {
    switch(paIndex) {
      case 0: return &var_;
    }
    return nullptr;
  }

  CEventConnection *FORTE_F_ModbusCreateTcpId::getEOConUnchecked(const TPortId paIndex) {
    switch(paIndex) {
      case 0: return &conn_CNF;
    }
    return nullptr;
  }

  CDataConnection **FORTE_F_ModbusCreateTcpId::getDIConUnchecked(const TPortId paIndex) {
    switch(paIndex) {
      case 0: return &conn_host;
      case 1: return &conn_port;
      case 2: return &conn_slaveId;
      case 3: return &conn_pollFrequency;
      case 4: return &conn_readAddresses;
      case 5: return &conn_sendAddresses;
    }
    return nullptr;
  }

  CDataConnection *FORTE_F_ModbusCreateTcpId::getDOConUnchecked(const TPortId paIndex) {
    switch(paIndex) {
      case 0: return &conn_;
    }
    return nullptr;
  }

  void FORTE_F_ModbusCreateTcpId::executeEvent(const TEventID, CEventChainExecutionThread *const paECET) {
    var_ = func_F_ModbusCreateTcpId__impl(var_host, var_port, var_slaveId, var_pollFrequency, var_readAddresses, var_sendAddresses);
    sendOutputEvent(scmEventCNFID, paECET);
  }

  CIEC_WSTRING func_F_ModbusCreateTcpId(const CIEC_WSTRING &st_lv_host, const CIEC_UINT &st_lv_port, const CIEC_USINT &st_lv_slaveId, const CIEC_UDINT &st_lv_pollFrequency, const CIEC_WSTRING &st_lv_readAddresses, const CIEC_WSTRING &st_lv_sendAddresses) {
    return func_F_ModbusCreateTcpId__impl(st_lv_host, st_lv_port, st_lv_slaveId, st_lv_pollFrequency, st_lv_readAddresses, st_lv_sendAddresses);
  }

  namespace {
    CIEC_WSTRING func_F_ModbusCreateTcpId__impl(const CIEC_WSTRING &st_lv_host, const CIEC_UINT &st_lv_port, const CIEC_USINT &st_lv_slaveId, const CIEC_UDINT &st_lv_pollFrequency, const CIEC_WSTRING &st_lv_readAddresses, const CIEC_WSTRING &st_lv_sendAddresses) {
      CIEC_WSTRING st_ret_val = u""_WSTRING;
      const CIEC_WSTRING st_lv_PREFIX = u"modbus[tcp:"_WSTRING;
      const CIEC_WSTRING st_lv_SEPARATOR = u":"_WSTRING;
      const CIEC_WSTRING st_lv_SUFFIX = u"]"_WSTRING;

      #line 18 "F_ModbusCreateTcpId.fct"
      st_ret_val = func_CONCAT(st_lv_PREFIX, st_lv_host, st_lv_SEPARATOR, func_UINT_AS_WSTRING(st_lv_port), st_lv_SEPARATOR, func_USINT_AS_WSTRING(st_lv_slaveId), st_lv_SEPARATOR, func_UDINT_AS_WSTRING(st_lv_pollFrequency), st_lv_SEPARATOR, st_lv_readAddresses, st_lv_SEPARATOR, st_lv_sendAddresses, st_lv_SUFFIX);

      return st_ret_val;
    }
  }
}