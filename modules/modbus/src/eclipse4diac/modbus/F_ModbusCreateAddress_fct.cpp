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

#include "forte/eclipse4diac/modbus/F_ModbusCreateAddress_fct.h"

#include "forte/datatypes/forte_uint.h"
#include "forte/datatypes/forte_wstring.h"
#include "forte/eclipse4diac/modbus/F_ModbusCreateAddress_fct.h"
#include "forte/iec61131_functions/func_CONCAT.h"
#include "forte/iec61131_functions/func_GT.h"
#include "forte/iec61131_functions/func_UINT_AS_WSTRING.h"

using namespace std::literals;
using namespace forte::literals;

namespace forte::eclipse4diac::modbus {
  namespace {
    constexpr std::string_view TypeHash =""sv;

    const auto cEventInputNames = std::array{"REQ"_STRID};
    const auto cEventOutputNames = std::array{"CNF"_STRID};
    const auto cDataInputNames = std::array{"registerType"_STRID, "startAddress"_STRID, "endAddress"_STRID};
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

    CIEC_WSTRING func_F_ModbusCreateAddress__impl(const CIEC_WSTRING &st_lv_registerType, const CIEC_UINT &st_lv_startAddress, const CIEC_UINT &st_lv_endAddress);
  }

  DEFINE_FIRMWARE_FB(FORTE_F_ModbusCreateAddress, "eclipse4diac::modbus::F_ModbusCreateAddress"_STRID, TypeHash)

  FORTE_F_ModbusCreateAddress::FORTE_F_ModbusCreateAddress(const StringId paInstanceNameId, CFBContainer &paContainer) :
      CFunctionBlock(paContainer, cFBInterfaceSpec, paInstanceNameId),
      var_registerType(u""_WSTRING),
      var_startAddress(0_UINT),
      var_endAddress(0_UINT),
      var_(u""_WSTRING),
      conn_CNF(*this, 0),
      conn_registerType(nullptr),
      conn_startAddress(nullptr),
      conn_endAddress(nullptr),
      conn_(*this, 0, var_) {
  }

  void FORTE_F_ModbusCreateAddress::setInitialValues() {
    CFunctionBlock::setInitialValues();
    var_registerType = u""_WSTRING;
    var_startAddress = 0_UINT;
    var_endAddress = 0_UINT;
    var_ = u""_WSTRING;
  }

  void FORTE_F_ModbusCreateAddress::readInputData(const TEventID paEIID) {
    switch(paEIID) {
      case scmEventREQID: {
        readData(0, var_registerType, conn_registerType);
        readData(1, var_startAddress, conn_startAddress);
        readData(2, var_endAddress, conn_endAddress);
        break;
      }
      default:
        break;
    }
  }

  void FORTE_F_ModbusCreateAddress::writeOutputData(const TEventID paEIID) {
    switch(paEIID) {
      case scmEventCNFID: {
        writeData(3, var_, conn_);
        break;
      }
      default:
        break;
    }
  }

  CIEC_ANY *FORTE_F_ModbusCreateAddress::getDI(const size_t paIndex) {
    switch(paIndex) {
      case 0: return &var_registerType;
      case 1: return &var_startAddress;
      case 2: return &var_endAddress;
    }
    return nullptr;
  }

  CIEC_ANY *FORTE_F_ModbusCreateAddress::getDO(const size_t paIndex) {
    switch(paIndex) {
      case 0: return &var_;
    }
    return nullptr;
  }

  CEventConnection *FORTE_F_ModbusCreateAddress::getEOConUnchecked(const TPortId paIndex) {
    switch(paIndex) {
      case 0: return &conn_CNF;
    }
    return nullptr;
  }

  CDataConnection **FORTE_F_ModbusCreateAddress::getDIConUnchecked(const TPortId paIndex) {
    switch(paIndex) {
      case 0: return &conn_registerType;
      case 1: return &conn_startAddress;
      case 2: return &conn_endAddress;
    }
    return nullptr;
  }

  CDataConnection *FORTE_F_ModbusCreateAddress::getDOConUnchecked(const TPortId paIndex) {
    switch(paIndex) {
      case 0: return &conn_;
    }
    return nullptr;
  }

  void FORTE_F_ModbusCreateAddress::executeEvent(const TEventID, CEventChainExecutionThread *const paECET) {
    var_ = func_F_ModbusCreateAddress__impl(var_registerType, var_startAddress, var_endAddress);
    sendOutputEvent(scmEventCNFID, paECET);
  }

  CIEC_WSTRING func_F_ModbusCreateAddress(const CIEC_WSTRING &st_lv_registerType, const CIEC_UINT &st_lv_startAddress, const CIEC_UINT &st_lv_endAddress) {
    return func_F_ModbusCreateAddress__impl(st_lv_registerType, st_lv_startAddress, st_lv_endAddress);
  }

  namespace {
    CIEC_WSTRING func_F_ModbusCreateAddress__impl(const CIEC_WSTRING &st_lv_registerType, const CIEC_UINT &st_lv_startAddress, const CIEC_UINT &st_lv_endAddress) {
      CIEC_WSTRING st_ret_val = u""_WSTRING;
      const CIEC_WSTRING st_lv_SEPARATOR_RANGE = u".."_WSTRING;

      #line 13 "F_ModbusCreateAddress.fct"
      if (func_GT(st_lv_endAddress, st_lv_startAddress)) {
        #line 14 "F_ModbusCreateAddress.fct"
        st_ret_val = func_CONCAT(st_lv_registerType, func_UINT_AS_WSTRING(st_lv_startAddress), st_lv_SEPARATOR_RANGE, func_UINT_AS_WSTRING(st_lv_endAddress));
      }
      else {
        #line 17 "F_ModbusCreateAddress.fct"
        st_ret_val = func_CONCAT(st_lv_registerType, func_UINT_AS_WSTRING(st_lv_startAddress));
      }

      return st_ret_val;
    }
  }
}