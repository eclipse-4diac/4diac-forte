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
 *   Tim Grocki - eth branch index without master; ECEbusCoupler INIT order
 *   Andrii Kozhushko - fix the destruction order in the adapter types test; X2 DeINIT and IND tests;
 *     default master id
 *******************************************************************************/
#include <boost/test/unit_test.hpp>

#include "../../core/fbcontainermock.h"
#include "../../core/fbtests/fbtesterglobalfixture.h"
#include "../../../modules/ethercat/device/ec_device.h"
#include "../../../modules/ethercat/device/ec_module.h"
#include "../../../modules/ethercat/handler/bus.h"
#include "../../../modules/ethercat/types/ECController.h"
#include "../../../modules/ethercat/types/ECCoupler.h"
#include "../../../modules/ethercat/types/ECDevice.h"
#include "../../../modules/ethercat/types/ECEbusCoupler.h"
#include "../../../modules/ethercat/types/ECModule.h"
#include "../../../modules/ethercat/types/ECTerminal.h"
#include "../../../modules/ethercat/utils/esi_catalog.h"
#include "../../../modules/ethercat/utils/esi_io_configurator.h"
#include "forte/adapterconn.h"
#include "forte/io/configFB/io_adapter_multi.h"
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

    forte::io::IOConfigFBMultiAdapter &adapterOf(IAdapterPin &paPin) {
      return *static_cast<forte::io::IOConfigFBMultiAdapter *>(paPin.getAdapterBlock());
    }

    //! Marks a plug as connected for has*Branch() without a full adapter connection.
    void attachPeer(CFunctionBlock &paPlugFb, StringId paPlugName, CFunctionBlock &paSocketFb, StringId paSocketName) {
      IPlugPin *plug = paPlugFb.getPlugPin(paPlugName);
      ISocketPin *socket = paSocketFb.getSocketPin(paSocketName);
      BOOST_REQUIRE(plug != nullptr);
      BOOST_REQUIRE(socket != nullptr);
      plug->setPeer(socket->getAdapterBlock());
    }

    //! Calls executeEvent without Start; adapter peers need not be Running for pin-state checks.
    class TestEbusCoupler : public FORTE_ECEbusCoupler {
      public:
        TestEbusCoupler(StringId paName, CFBContainer &paCont) : FORTE_ECEbusCoupler(paName, paCont) {
        }
        void fire(TEventID paEIID) {
          executeEvent(paEIID, nullptr);
        }
        TForteUInt32 ind() {
          return getEOMonitorData(scmEventINDID);
        }
    };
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

  BOOST_AUTO_TEST_CASE(ebusCouplerIsEthInEbusOutEthOut) {
    FORTE_ECEbusCoupler fb("Coupler"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_REQUIRE(fb.configureFB("ECEbusCoupler_0_0"));
    BOOST_TEST((socketType(fb, "ECEthIn"_STRID) == cEth));
    BOOST_TEST((plugType(fb, "ECEbusOut"_STRID) == cEbus));
    BOOST_TEST((plugType(fb, "ECEthOut"_STRID) == cEth));
  }

  //! Bus that deletes its handlers in shutdown mode, as ECBusHandler::deInit() does at runtime.
  class OwningBus : public ECBusHandler {
    public:
      using ECBusHandler::ECBusHandler;
      ~OwningBus() override {
        deInit();
      }
  };

  BOOST_AUTO_TEST_CASE(ethBranchStartsAboveTheEbusBranch) {
    OwningBus bus(forte::test::CFBTestDataGlobalFixture::getDevice().getDeviceExecution());
    bus.addDevice(new ECDeviceHandler(bus, ECBusDeviceHandler::DeviceType::ECDevice, 0));
    bus.addDevice(new ECDeviceHandler(bus, ECBusDeviceHandler::DeviceType::ECDevice, 1));
    bus.addDevice(new ECDeviceHandler(bus, ECBusDeviceHandler::DeviceType::ECDevice, 2));
    BOOST_TEST(bus.nextFreeDeviceIndex() == 3);
  }

  BOOST_AUTO_TEST_CASE(ethBranchWithoutDevicesStartsAtZero) {
    BOOST_TEST(ECBusHandler::nextFreeDeviceIndex({}) == 0);
    BOOST_TEST(ECBusHandler::nextFreeDeviceIndex({nullptr}) == 0);
  }

  BOOST_AUTO_TEST_CASE(ethBranchIndexSkipsModules) {
    OwningBus bus(forte::test::CFBTestDataGlobalFixture::getDevice().getDeviceExecution());
    bus.addDevice(new ECDeviceHandler(bus, ECBusDeviceHandler::DeviceType::ECCoupler, 0));
    bus.addDevice(new ECModuleHandler(bus, 100));
    bus.addDevice(new ECDeviceHandler(bus, ECBusDeviceHandler::DeviceType::ECDevice, 1));
    BOOST_TEST(bus.nextFreeDeviceIndex() == 2);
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

  BOOST_AUTO_TEST_CASE(ebusCouplerInitStartsEbusBeforeEth) {
    TestEbusCoupler coupler("Coupler"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    FORTE_ECTerminal terminal("Terminal"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    FORTE_ECDevice device("Device"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_REQUIRE(coupler.configureFB("ECEbusCoupler_0_0"));
    BOOST_REQUIRE(terminal.configureFB("ECTerminal_0_0"));
    BOOST_REQUIRE(device.configureFB("ECDevice_0_0"));
    attachPeer(coupler, "ECEbusOut"_STRID, terminal, "ECEbusIn"_STRID);
    attachPeer(coupler, "ECEthOut"_STRID, device, "ECEthIn"_STRID);

    auto &ethIn = adapterOf(*coupler.getSocketPin("ECEthIn"_STRID));
    auto &ebusOut = adapterOf(*coupler.getPlugPin("ECEbusOut"_STRID));
    auto &ethOut = adapterOf(*coupler.getPlugPin("ECEthOut"_STRID));

    ethIn.var_QI = true_BOOL;
    ethIn.var_Index = 0_UINT;
    ebusOut.var_QI = false_BOOL;
    ethOut.var_QI = false_BOOL;

    coupler.fire(ethIn.INIT());

    BOOST_TEST(ebusOut.var_QI == true_BOOL);
    BOOST_TEST(static_cast<CIEC_UINT::TValueType>(ebusOut.var_Index) == 1);
    BOOST_TEST(ethOut.var_QI == false_BOOL); // eth waits for ebus INITO
  }

  BOOST_AUTO_TEST_CASE(ebusCouplerWithoutMasterStillStartsEth) {
    TestEbusCoupler coupler("Coupler"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    FORTE_ECTerminal terminal("Terminal"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    FORTE_ECDevice device("Device"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_REQUIRE(coupler.configureFB("ECEbusCoupler_0_0"));
    BOOST_REQUIRE(terminal.configureFB("ECTerminal_0_0"));
    BOOST_REQUIRE(device.configureFB("ECDevice_0_0"));
    attachPeer(coupler, "ECEbusOut"_STRID, terminal, "ECEbusIn"_STRID);
    attachPeer(coupler, "ECEthOut"_STRID, device, "ECEthIn"_STRID);

    auto &ethIn = adapterOf(*coupler.getSocketPin("ECEthIn"_STRID));
    auto &ebusOut = adapterOf(*coupler.getPlugPin("ECEbusOut"_STRID));
    auto &ethOut = adapterOf(*coupler.getPlugPin("ECEthOut"_STRID));

    ethIn.var_QI = true_BOOL;
    ethIn.var_Index = 0_UINT;
    // default MasterId 0 and no master with it: every device reports "Master not found" itself
    coupler.fire(ethIn.INIT());

    ebusOut.var_QO = true_BOOL;
    ethOut.var_QI = false_BOOL;
    coupler.fire(ebusOut.INITO());

    BOOST_TEST(ethOut.var_QI == true_BOOL);
    BOOST_TEST(static_cast<CIEC_UINT::TValueType>(ethOut.var_Index) == 1);
  }

  //! DeINIT without a prior INIT must not crash (null master / never-initialized slave).
  BOOST_AUTO_TEST_CASE(ebusCouplerDeinitWithoutMasterDoesNotCrash) {
    TestEbusCoupler coupler("Coupler"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_REQUIRE(coupler.configureFB("ECEbusCoupler_0_0"));
    auto &ethIn = adapterOf(*coupler.getSocketPin("ECEthIn"_STRID));
    ethIn.var_QI = false_BOOL;
    coupler.fire(ethIn.INIT());
    coupler.fire(ethIn.INIT()); // second DeINIT after reset
    BOOST_TEST(true);
  }

  //! DeINIT reaches X2 only if INIT reached it: not without INIT, and not again after X2 was stopped.
  BOOST_AUTO_TEST_CASE(ebusCouplerDeinitReachesEthOnlyAfterInit) {
    TestEbusCoupler coupler("Coupler"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    FORTE_ECTerminal terminal("Terminal"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    FORTE_ECDevice device("Device"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_REQUIRE(coupler.configureFB("ECEbusCoupler_0_0"));
    BOOST_REQUIRE(terminal.configureFB("ECTerminal_0_0"));
    BOOST_REQUIRE(device.configureFB("ECDevice_0_0"));
    attachPeer(coupler, "ECEbusOut"_STRID, terminal, "ECEbusIn"_STRID);
    attachPeer(coupler, "ECEthOut"_STRID, device, "ECEthIn"_STRID);

    auto &ethIn = adapterOf(*coupler.getSocketPin("ECEthIn"_STRID));
    auto &ebusOut = adapterOf(*coupler.getPlugPin("ECEbusOut"_STRID));
    auto &ethOut = adapterOf(*coupler.getPlugPin("ECEthOut"_STRID));
    ethIn.var_Index = 0_UINT;
    // default MasterId 0 and no master with it: every device reports "Master not found" itself

    // DeINIT without INIT, as on the restart after a failed start: only the E-Bus branch gets it.
    ethOut.var_QI = true_BOOL; // only an INIT event sent to X2 writes its QI
    ethIn.var_QI = false_BOOL;
    coupler.fire(ethIn.INIT());
    BOOST_TEST(ethOut.var_QI == true_BOOL);
    BOOST_TEST(ebusOut.var_QI == false_BOOL);
    ebusOut.var_QO = false_BOOL;
    coupler.fire(ebusOut.INITO());

    // INIT starts the E-Bus branch and then X2.
    ethOut.var_QI = false_BOOL;
    ethIn.var_QI = true_BOOL;
    coupler.fire(ethIn.INIT());
    ebusOut.var_QO = true_BOOL;
    coupler.fire(ebusOut.INITO());
    BOOST_TEST(ethOut.var_QI == true_BOOL);
    ethOut.var_QO = true_BOOL;
    coupler.fire(ethOut.INITO());

    // DeINIT stops X2 first and the E-Bus branch after X2's INITO.
    ebusOut.var_QI = true_BOOL;
    ethIn.var_QI = false_BOOL;
    coupler.fire(ethIn.INIT());
    BOOST_TEST(ethOut.var_QI == false_BOOL);
    BOOST_TEST(ebusOut.var_QI == true_BOOL);
    ethOut.var_QO = false_BOOL;
    coupler.fire(ethOut.INITO());
    BOOST_TEST(ebusOut.var_QI == false_BOOL);
    ebusOut.var_QO = false_BOOL;
    coupler.fire(ebusOut.INITO());

    // The next DeINIT does not reach the stopped X2 again.
    ethOut.var_QI = true_BOOL;
    coupler.fire(ethIn.INIT());
    BOOST_TEST(ethOut.var_QI == true_BOOL);
  }

  //! IND only when a branch is connected, as IOConfigFBMultiSlave does for its BusAdapterOut.
  BOOST_AUTO_TEST_CASE(ebusCouplerSendsIndOnlyWithAConnectedBranch) {
    TestEbusCoupler single("Single"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_REQUIRE(single.configureFB("ECEbusCoupler_0_0"));
    auto &singleIn = adapterOf(*single.getSocketPin("ECEthIn"_STRID));
    singleIn.var_Index = 0_UINT;
    const auto singleBefore = single.ind();
    singleIn.var_QI = true_BOOL;
    single.fire(singleIn.INIT());
    singleIn.var_QI = false_BOOL;
    single.fire(singleIn.INIT());
    BOOST_TEST(single.ind() == singleBefore);

    TestEbusCoupler coupler("Coupler"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    FORTE_ECTerminal terminal("Terminal"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_REQUIRE(coupler.configureFB("ECEbusCoupler_0_0"));
    BOOST_REQUIRE(terminal.configureFB("ECTerminal_0_0"));
    attachPeer(coupler, "ECEbusOut"_STRID, terminal, "ECEbusIn"_STRID);
    auto &ethIn = adapterOf(*coupler.getSocketPin("ECEthIn"_STRID));
    ethIn.var_Index = 0_UINT;
    const auto before = coupler.ind();
    ethIn.var_QI = true_BOOL;
    coupler.fire(ethIn.INIT());
    BOOST_TEST(coupler.ind() == before + 1);
    ethIn.var_QI = false_BOOL;
    coupler.fire(ethIn.INIT());
    BOOST_TEST(coupler.ind() == before + 2);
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
    BOOST_TEST((ethOut->getAdapterCon().connect(terminal, ebusIn) == EMGMResponse::InvalidObject));
    BOOST_TEST((ebusOut->getAdapterCon().connect(terminal, ebusIn) == EMGMResponse::Ready));
  }

  BOOST_AUTO_TEST_SUITE_END()

} // namespace forte::eclipse4diac::io::ethercat
