/*******************************************************************************
 * Copyright (c) 2026 MSR Software GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Tim Grocki - initial API and implementation
 *******************************************************************************/
#include <boost/test/unit_test.hpp>

#include <array>

#include "forte/dataconn.h"
#include "../../core/fbcontainermock.h"
#include "../../../modules/ethercat/types/ECController.h"

using namespace forte::literals;

namespace forte::eclipse4diac::io::ethercat {

  namespace {
    /*! \brief Data connection that feeds the current value of a caller-owned variable into one input of the FB
     *  under test.
     */
    class CTestInputDataConn final : public CDataConnection {
      public:
        CTestInputDataConn(CFunctionBlock &paSrcFB, CIEC_ANY &paValue) : CDataConnection(paSrcFB, {}), mValue(paValue) {
        }

        void writeData(const CIEC_ANY &paValue) override {
          mValue.setValue(paValue.unwrap());
        }

        void readData(CIEC_ANY &paValue) const override {
          paValue.setValue(mValue.unwrap());
        }

        CIEC_ANY &getValue() override {
          return mValue;
        }

        CIEC_ANY::EDataTypeID getDataTypeID() const override {
          return mValue.getDataTypeID();
        }

      private:
        CIEC_ANY &mValue;
    };
  } // namespace

  BOOST_AUTO_TEST_SUITE(ECController_Tests)

  BOOST_AUTO_TEST_CASE(updateIntervalDefaultIsPositive) {
    FORTE_ECController fb("ECController"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_TEST(fb.var_UpdateInterval.getInNanoSeconds() > 0);
  }

  BOOST_AUTO_TEST_CASE(updateIntervalResetMatchesConstructorDefault) {
    FORTE_ECController fb("ECController"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    const auto defaultInterval = fb.var_UpdateInterval.getInNanoSeconds();
    fb.var_UpdateInterval = 0_TIME;
    BOOST_TEST((fb.changeExecutionState(EMGMCommandType::Start) == EMGMResponse::Ready));
    BOOST_TEST((fb.changeExecutionState(EMGMCommandType::Stop) == EMGMResponse::Ready));
    BOOST_TEST((fb.changeExecutionState(EMGMCommandType::Reset) == EMGMResponse::Ready));
    BOOST_TEST(fb.var_UpdateInterval.getInNanoSeconds() == defaultInterval);
  }

  BOOST_AUTO_TEST_CASE(initEventsAreEInit) {
    FORTE_ECController fb("ECController"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    const SFBInterfaceSpec &spec = fb.getFBInterfaceSpec();
    BOOST_TEST((spec.mEITypeNames[spec.getEIID("INIT"_STRID)] == "EInit"_STRID));
    BOOST_TEST((spec.mEITypeNames[spec.getEIID("REQ"_STRID)] == "Event"_STRID));
    BOOST_TEST((spec.mEOTypeNames[spec.getEOID("INITO"_STRID)] == "EInit"_STRID));
    BOOST_TEST((spec.mEOTypeNames[spec.getEOID("CNF"_STRID)] == "Event"_STRID));
  }

  // The input sets are checked on the stored input values: their effects (the cycle enable on REQ, the
  // configuration on the automatic restart after a bus error) need a running EtherCAT bus.
  BOOST_AUTO_TEST_CASE(eventsReadTheInputsOfTheirWithLists) {
    FORTE_ECController fb("ECController"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_REQUIRE(fb.initialize());
    const SFBInterfaceSpec &spec = fb.getFBInterfaceSpec();
    const auto defaultInterval = fb.var_UpdateInterval.getInNanoSeconds();

    // QI stays FALSE: INIT then takes the deInit path and does not need a device or an EtherCAT bus.
    CIEC_BOOL qi = false_BOOL;
    CIEC_BOOL enable = true_BOOL;
    CIEC_UINT controllerId = 5_UINT;
    CIEC_TIME updateInterval = 2000000_TIME;
    std::array connections{CTestInputDataConn(fb, qi), CTestInputDataConn(fb, enable),
                           CTestInputDataConn(fb, controllerId), CTestInputDataConn(fb, updateInterval)};
    for (size_t i = 0; i < connections.size(); ++i) {
      BOOST_TEST((connections[i].connect(fb, std::array{spec.mDINames[i]}) == EMGMResponse::Ready));
    }
    BOOST_TEST((fb.changeExecutionState(EMGMCommandType::Start) == EMGMResponse::Ready));

    fb.var_QI = true_BOOL;
    fb.receiveInputEvent(spec.getEIID("REQ"_STRID), nullptr);
    BOOST_TEST(!static_cast<bool>(fb.var_QI));
    BOOST_TEST(static_cast<bool>(fb.var_Enable));
    BOOST_TEST(static_cast<TForteUInt16>(fb.var_ControllerId) == 0);
    BOOST_TEST(fb.var_UpdateInterval.getInNanoSeconds() == defaultInterval);

    enable = false_BOOL;
    fb.var_QI = true_BOOL;
    fb.receiveInputEvent(spec.getEIID("INIT"_STRID), nullptr);
    BOOST_TEST(!static_cast<bool>(fb.var_QI));
    BOOST_TEST(static_cast<bool>(fb.var_Enable));
    BOOST_TEST(static_cast<TForteUInt16>(fb.var_ControllerId) == 5);
    BOOST_TEST(fb.var_UpdateInterval.getInNanoSeconds() == 2000000);

    BOOST_TEST((fb.changeExecutionState(EMGMCommandType::Stop) == EMGMResponse::Ready));
    for (size_t i = 0; i < connections.size(); ++i) {
      BOOST_TEST((connections[i].disconnect(fb, std::array{spec.mDINames[i]}) == EMGMResponse::Ready));
    }
  }

  BOOST_AUTO_TEST_SUITE_END()

} // namespace forte::eclipse4diac::io::ethercat
