/*******************************************************************************
 * Copyright (c) 2026 Meisterschulen am Ostbahnhof
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *******************************************************************************/
#include <boost/test/unit_test.hpp>

#include "forte/eclipse4diac/modbus/F_ModbusCreateAddress_fct.h"
#include "forte/eclipse4diac/modbus/F_ModbusCreateRtuId_fct.h"
#include "forte/eclipse4diac/modbus/F_ModbusCreateTcpId_fct.h"

using namespace forte::literals;

namespace forte::eclipse4diac::modbus::test {
  BOOST_AUTO_TEST_SUITE(ModbusIdFunctions)

  BOOST_AUTO_TEST_CASE(singleAddress) {
    BOOST_TEST((func_F_ModbusCreateAddress(u"h"_WSTRING, 0x9300_UINT, 0x9300_UINT) == u"h37632"_WSTRING));
    BOOST_TEST((func_F_ModbusCreateAddress(u"c"_WSTRING, 0_UINT, 0_UINT) == u"c0"_WSTRING));
    BOOST_TEST((func_F_ModbusCreateAddress(u"i"_WSTRING, 65535_UINT, 65535_UINT) == u"i65535"_WSTRING));
  }

  BOOST_AUTO_TEST_CASE(addressRange) {
    BOOST_TEST((func_F_ModbusCreateAddress(u"c"_WSTRING, 0_UINT, 7_UINT) == u"c0..7"_WSTRING));
    BOOST_TEST((func_F_ModbusCreateAddress(u"h"_WSTRING, 0x9000_UINT, 0x9004_UINT) == u"h36864..36868"_WSTRING));
  }

  BOOST_AUTO_TEST_CASE(endBeforeStartGivesSingleAddress) {
    BOOST_TEST((func_F_ModbusCreateAddress(u"d"_WSTRING, 5_UINT, 0_UINT) == u"d5"_WSTRING));
  }

  BOOST_AUTO_TEST_CASE(tcpId) {
    BOOST_TEST((func_F_ModbusCreateTcpId(u"192.168.1.10"_WSTRING, 502_UINT, 1_USINT, 100_UDINT, u"h0..3"_WSTRING,
                                         u"h10"_WSTRING) == u"modbus[tcp:192.168.1.10:502:1:100:h0..3:h10]"_WSTRING));
  }

  BOOST_AUTO_TEST_CASE(tcpIdWithoutSendAddresses) {
    BOOST_TEST((func_F_ModbusCreateTcpId(u"localhost"_WSTRING, 502_UINT, 255_USINT, 1000_UDINT, u"i0,c0..7"_WSTRING,
                                         u""_WSTRING) == u"modbus[tcp:localhost:502:255:1000:i0,c0..7:]"_WSTRING));
  }

  BOOST_AUTO_TEST_CASE(rtuId) {
    BOOST_TEST((func_F_ModbusCreateRtuId(u"/dev/ttyUSB0"_WSTRING, 115200_UDINT, u"N"_WSTRING, 8_USINT, 1_USINT,
                                         u"delay"_WSTRING, 1_USINT, 100_UDINT, u"h0..3"_WSTRING, u"h10"_WSTRING) ==
                u"modbus[rtu:/dev/ttyUSB0:115200:N:8:1:delay:1:100:h0..3:h10]"_WSTRING));
  }

  BOOST_AUTO_TEST_SUITE_END()
} // namespace forte::eclipse4diac::modbus::test
