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

#include "forte/eclipse4diac/modbus/F_ModbusCreateRtuId_fct.h"

#include "forte/datatypes/forte_udint.h"
#include "forte/datatypes/forte_usint.h"
#include "forte/datatypes/forte_wstring.h"
#include "forte/eclipse4diac/modbus/F_ModbusCreateRtuId_fct.h"
#include "forte/iec61131_functions/func_CONCAT.h"
#include "forte/iec61131_functions/func_UDINT_AS_WSTRING.h"
#include "forte/iec61131_functions/func_USINT_AS_WSTRING.h"

using namespace std::literals;
using namespace forte::literals;

namespace forte::eclipse4diac::modbus {
  namespace {
    constexpr std::string_view TypeHash =""sv;

    const auto cEventInputNames = std::array{"REQ"_STRID};
    const auto cEventOutputNames = std::array{"CNF"_STRID};
    const auto cDataInputNames = std::array{"device"_STRID, "baudrate"_STRID, "parity"_STRID, "dataBits"_STRID, "stopBits"_STRID, "flowControl"_STRID, "slaveId"_STRID, "pollFrequency"_STRID, "readAddresses"_STRID, "sendAddresses"_STRID};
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

    CIEC_WSTRING func_F_ModbusCreateRtuId__impl(const CIEC_WSTRING &st_lv_device, const CIEC_UDINT &st_lv_baudrate, const CIEC_WSTRING &st_lv_parity, const CIEC_USINT &st_lv_dataBits, const CIEC_USINT &st_lv_stopBits, const CIEC_WSTRING &st_lv_flowControl, const CIEC_USINT &st_lv_slaveId, const CIEC_UDINT &st_lv_pollFrequency, const CIEC_WSTRING &st_lv_readAddresses, const CIEC_WSTRING &st_lv_sendAddresses);
  }

  DEFINE_FIRMWARE_FB(FORTE_F_ModbusCreateRtuId, "eclipse4diac::modbus::F_ModbusCreateRtuId"_STRID, TypeHash)

  FORTE_F_ModbusCreateRtuId::FORTE_F_ModbusCreateRtuId(const StringId paInstanceNameId, CFBContainer &paContainer) :
      CFunctionBlock(paContainer, cFBInterfaceSpec, paInstanceNameId),
      var_device(u""_WSTRING),
      var_baudrate(0_UDINT),
      var_parity(u""_WSTRING),
      var_dataBits(0_USINT),
      var_stopBits(0_USINT),
      var_flowControl(u""_WSTRING),
      var_slaveId(0_USINT),
      var_pollFrequency(0_UDINT),
      var_readAddresses(u""_WSTRING),
      var_sendAddresses(u""_WSTRING),
      var_(u""_WSTRING),
      conn_CNF(*this, 0),
      conn_device(nullptr),
      conn_baudrate(nullptr),
      conn_parity(nullptr),
      conn_dataBits(nullptr),
      conn_stopBits(nullptr),
      conn_flowControl(nullptr),
      conn_slaveId(nullptr),
      conn_pollFrequency(nullptr),
      conn_readAddresses(nullptr),
      conn_sendAddresses(nullptr),
      conn_(*this, 0, var_) {
  }

  void FORTE_F_ModbusCreateRtuId::setInitialValues() {
    CFunctionBlock::setInitialValues();
    var_device = u""_WSTRING;
    var_baudrate = 0_UDINT;
    var_parity = u""_WSTRING;
    var_dataBits = 0_USINT;
    var_stopBits = 0_USINT;
    var_flowControl = u""_WSTRING;
    var_slaveId = 0_USINT;
    var_pollFrequency = 0_UDINT;
    var_readAddresses = u""_WSTRING;
    var_sendAddresses = u""_WSTRING;
    var_ = u""_WSTRING;
  }

  void FORTE_F_ModbusCreateRtuId::readInputData(const TEventID paEIID) {
    switch(paEIID) {
      case scmEventREQID: {
        readData(0, var_device, conn_device);
        readData(1, var_baudrate, conn_baudrate);
        readData(2, var_parity, conn_parity);
        readData(3, var_dataBits, conn_dataBits);
        readData(4, var_stopBits, conn_stopBits);
        readData(5, var_flowControl, conn_flowControl);
        readData(6, var_slaveId, conn_slaveId);
        readData(7, var_pollFrequency, conn_pollFrequency);
        readData(8, var_readAddresses, conn_readAddresses);
        readData(9, var_sendAddresses, conn_sendAddresses);
        break;
      }
      default:
        break;
    }
  }

  void FORTE_F_ModbusCreateRtuId::writeOutputData(const TEventID paEIID) {
    switch(paEIID) {
      case scmEventCNFID: {
        writeData(10, var_, conn_);
        break;
      }
      default:
        break;
    }
  }

  CIEC_ANY *FORTE_F_ModbusCreateRtuId::getDI(const size_t paIndex) {
    switch(paIndex) {
      case 0: return &var_device;
      case 1: return &var_baudrate;
      case 2: return &var_parity;
      case 3: return &var_dataBits;
      case 4: return &var_stopBits;
      case 5: return &var_flowControl;
      case 6: return &var_slaveId;
      case 7: return &var_pollFrequency;
      case 8: return &var_readAddresses;
      case 9: return &var_sendAddresses;
    }
    return nullptr;
  }

  CIEC_ANY *FORTE_F_ModbusCreateRtuId::getDO(const size_t paIndex) {
    switch(paIndex) {
      case 0: return &var_;
    }
    return nullptr;
  }

  CEventConnection *FORTE_F_ModbusCreateRtuId::getEOConUnchecked(const TPortId paIndex) {
    switch(paIndex) {
      case 0: return &conn_CNF;
    }
    return nullptr;
  }

  CDataConnection **FORTE_F_ModbusCreateRtuId::getDIConUnchecked(const TPortId paIndex) {
    switch(paIndex) {
      case 0: return &conn_device;
      case 1: return &conn_baudrate;
      case 2: return &conn_parity;
      case 3: return &conn_dataBits;
      case 4: return &conn_stopBits;
      case 5: return &conn_flowControl;
      case 6: return &conn_slaveId;
      case 7: return &conn_pollFrequency;
      case 8: return &conn_readAddresses;
      case 9: return &conn_sendAddresses;
    }
    return nullptr;
  }

  CDataConnection *FORTE_F_ModbusCreateRtuId::getDOConUnchecked(const TPortId paIndex) {
    switch(paIndex) {
      case 0: return &conn_;
    }
    return nullptr;
  }

  void FORTE_F_ModbusCreateRtuId::executeEvent(const TEventID, CEventChainExecutionThread *const paECET) {
    var_ = func_F_ModbusCreateRtuId__impl(var_device, var_baudrate, var_parity, var_dataBits, var_stopBits, var_flowControl, var_slaveId, var_pollFrequency, var_readAddresses, var_sendAddresses);
    sendOutputEvent(scmEventCNFID, paECET);
  }

  CIEC_WSTRING func_F_ModbusCreateRtuId(const CIEC_WSTRING &st_lv_device, const CIEC_UDINT &st_lv_baudrate, const CIEC_WSTRING &st_lv_parity, const CIEC_USINT &st_lv_dataBits, const CIEC_USINT &st_lv_stopBits, const CIEC_WSTRING &st_lv_flowControl, const CIEC_USINT &st_lv_slaveId, const CIEC_UDINT &st_lv_pollFrequency, const CIEC_WSTRING &st_lv_readAddresses, const CIEC_WSTRING &st_lv_sendAddresses) {
    return func_F_ModbusCreateRtuId__impl(st_lv_device, st_lv_baudrate, st_lv_parity, st_lv_dataBits, st_lv_stopBits, st_lv_flowControl, st_lv_slaveId, st_lv_pollFrequency, st_lv_readAddresses, st_lv_sendAddresses);
  }

  namespace {
    CIEC_WSTRING func_F_ModbusCreateRtuId__impl(const CIEC_WSTRING &st_lv_device, const CIEC_UDINT &st_lv_baudrate, const CIEC_WSTRING &st_lv_parity, const CIEC_USINT &st_lv_dataBits, const CIEC_USINT &st_lv_stopBits, const CIEC_WSTRING &st_lv_flowControl, const CIEC_USINT &st_lv_slaveId, const CIEC_UDINT &st_lv_pollFrequency, const CIEC_WSTRING &st_lv_readAddresses, const CIEC_WSTRING &st_lv_sendAddresses) {
      CIEC_WSTRING st_ret_val = u""_WSTRING;
      const CIEC_WSTRING st_lv_PREFIX = u"modbus[rtu:"_WSTRING;
      const CIEC_WSTRING st_lv_SEPARATOR = u":"_WSTRING;
      const CIEC_WSTRING st_lv_SUFFIX = u"]"_WSTRING;

      #line 22 "F_ModbusCreateRtuId.fct"
      st_ret_val = func_CONCAT(st_lv_PREFIX, st_lv_device, st_lv_SEPARATOR, func_UDINT_AS_WSTRING(st_lv_baudrate), st_lv_SEPARATOR, st_lv_parity, st_lv_SEPARATOR, func_USINT_AS_WSTRING(st_lv_dataBits), st_lv_SEPARATOR, func_USINT_AS_WSTRING(st_lv_stopBits), st_lv_SEPARATOR, st_lv_flowControl, st_lv_SEPARATOR, func_USINT_AS_WSTRING(st_lv_slaveId), st_lv_SEPARATOR, func_UDINT_AS_WSTRING(st_lv_pollFrequency), st_lv_SEPARATOR, st_lv_readAddresses, st_lv_SEPARATOR, st_lv_sendAddresses, st_lv_SUFFIX);

      return st_ret_val;
    }
  }
}