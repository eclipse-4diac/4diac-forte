/*******************************************************************************
 * Copyright (c) 2026 MSR Software GmbH
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0 AND CC0-1.0
 *
 * AI Disclosure: This file was largely generated with Anthropic Claude and Cursor.
 * The AI-generated portions are made available under CC0-1.0.
 *
 * Contributors:
 *   Moritz Pflaum - initial tests
 *   Andrii Kozhushko - fix the destruction order in the adapter types test
 *******************************************************************************/
#include <boost/test/unit_test.hpp>

#include "../../core/fbcontainermock.h"
#include "../../../modules/ethercat/types/ECController.h"
#include "../../../modules/ethercat/types/ECCoupler.h"
#include "../../../modules/ethercat/types/ECDevice.h"
#include "../../../modules/ethercat/types/ECEbusCoupler.h"
#include "../../../modules/ethercat/types/ECModule.h"
#include "../../../modules/ethercat/types/ECTerminal.h"
#include "forte/adapterconn.h"
#include "forte/mgmcmd.h"

using namespace forte::literals;

namespace forte::eclipse4diac::io::ethercat {

  namespace {
    const StringId cEth = "eclipse4diac::io::ethercat::ECEthAdapter"_STRID;
    const StringId cEbus = "eclipse4diac::io::ethercat::ECEbusAdapter"_STRID;
    const StringId cSlot = "eclipse4diac::io::ethercat::ECSlotAdapter"_STRID;

    StringId socketType(CFunctionBlock &paFb, StringId paName) {
      ISocketPin *pin = paFb.getSocketPin(paName);
      BOOST_REQUIRE(pin != nullptr);
      return pin->getAdapterTypeId();
    }

    StringId plugType(CFunctionBlock &paFb, StringId paName) {
      IPlugPin *pin = paFb.getPlugPin(paName);
      BOOST_REQUIRE(pin != nullptr);
      return pin->getAdapterTypeId();
    }
  } // namespace

  BOOST_AUTO_TEST_SUITE(ECAdapterTypes_Tests)

  BOOST_AUTO_TEST_CASE(controllerStartsTheEthChain) {
    FORTE_ECController fb("Controller"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_TEST((plugType(fb, "ECEthOut"_STRID) == cEth));
  }

  BOOST_AUTO_TEST_CASE(deviceIsEthInEthOut) {
    FORTE_ECDevice fb("Device"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_REQUIRE(fb.configureFB("ECDevice_2_2"));
    BOOST_TEST((socketType(fb, "ECEthIn"_STRID) == cEth));
    BOOST_TEST((plugType(fb, "ECEthOut"_STRID) == cEth));
  }

  BOOST_AUTO_TEST_CASE(ebusCouplerIsEthInEbusOut) {
    FORTE_ECEbusCoupler fb("Coupler"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_REQUIRE(fb.configureFB("ECEbusCoupler_0_0"));
    BOOST_TEST((socketType(fb, "ECEthIn"_STRID) == cEth));
    BOOST_TEST((plugType(fb, "ECEbusOut"_STRID) == cEbus));
  }

  BOOST_AUTO_TEST_CASE(terminalIsEbusInEbusOut) {
    FORTE_ECTerminal fb("Terminal"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_REQUIRE(fb.configureFB("ECTerminal_8_0"));
    BOOST_TEST((socketType(fb, "ECEbusIn"_STRID) == cEbus));
    BOOST_TEST((plugType(fb, "ECEbusOut"_STRID) == cEbus));
    BOOST_TEST(fb.getSocketPin("ECEthIn"_STRID) == nullptr);
  }

  BOOST_AUTO_TEST_CASE(modularDeviceCouplerHasSlotOutput) {
    FORTE_ECCoupler fb("Coupler"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_REQUIRE(fb.configureFB("ECCoupler_0_0"));
    BOOST_TEST((socketType(fb, "ECEthIn"_STRID) == cEth));
    BOOST_TEST((plugType(fb, "ECEthOut"_STRID) == cEth));
    BOOST_TEST((plugType(fb, "ECSlotOut"_STRID) == cSlot));
  }

  BOOST_AUTO_TEST_CASE(moduleIsSlotInSlotOut) {
    FORTE_ECModule fb("Module"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_REQUIRE(fb.configureFB("ECModule_2_0"));
    BOOST_TEST((socketType(fb, "ECSlotIn"_STRID) == cSlot));
    BOOST_TEST((plugType(fb, "ECSlotOut"_STRID) == cSlot));
  }

  BOOST_AUTO_TEST_CASE(compatibleEbusPinsConnectAndEthToEbusIsRejected) {
    // The socket FB first: the plug FBs and their connections are destroyed before it.
    FORTE_ECTerminal terminal("Terminal"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    FORTE_ECEbusCoupler coupler("Coupler"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    FORTE_ECDevice device("Device"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_REQUIRE(coupler.configureFB("ECEbusCoupler_0_0"));
    BOOST_REQUIRE(terminal.configureFB("ECTerminal_8_0"));
    BOOST_REQUIRE(device.configureFB("ECDevice_2_2"));

    IPlugPin *ebusOut = coupler.getPlugPin("ECEbusOut"_STRID);
    IPlugPin *ethOut = device.getPlugPin("ECEthOut"_STRID);
    BOOST_REQUIRE(ebusOut != nullptr);
    BOOST_REQUIRE(ethOut != nullptr);

    const auto ebusIn = std::array{"ECEbusIn"_STRID};
    // Wrong physics first (socket still free), then the matching E-Bus link.
    BOOST_TEST((ethOut->getAdapterCon().connect(terminal, ebusIn) == EMGMResponse::InvalidObject));
    BOOST_TEST((ebusOut->getAdapterCon().connect(terminal, ebusIn) == EMGMResponse::Ready));
  }

  BOOST_AUTO_TEST_SUITE_END()

} // namespace forte::eclipse4diac::io::ethercat
