/*******************************************************************************
 * Copyright (c) 2014 fortiss GmbH
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Alois Zoitl  - initial API and implementation and/or initial documentation
 *   Malte Grave  - ported the E_Delay test to the new fbtestfixture API
 *******************************************************************************/

#include <boost/test/unit_test.hpp>

#include <chrono>
#include <cstdint>
#include <memory>
#include <vector>

#include "forte/datatypes/forte_any_duration.h"
#include "forte/device.h"
#include "forte/ecet.h"
#include "forte/stringid.h"
#include "forte/timerha.h"
#include "forte/timerhandlerfactory.h"
#include "forte/datatypes/forte_time.h"
#include "forte/iec61499/events/E_DELAY_fbt.h"

#include "../../core/fbtests/fbtesterglobalfixture.h"

using namespace forte::literals;
using namespace std::chrono_literals;

/* The tests run E_DELAY on its own test device whose timer only advances when the test calls nextTick(). Its
 * expiries are recorded instead of being processed by an event chain execution thread, and the test hands them to
 * E_DELAY itself. Events, timer ticks and expiries therefore all happen in the test thread, in the order the test
 * chooses, and are checked against exact timer ticks instead of wall clock time.
 *
 * This should prevent the former unpredictable clock time checks.
 */
namespace forte::iec61499::events::test {

  namespace {
    using Ticks = uint_fast64_t;

    //! Timer handler which only advances when the test calls nextTick()
    class ManualTimerHandler : public CTimerHandler {
      public:
        explicit ManualTimerHandler(CDeviceExecution &paDeviceExecution) : CTimerHandler(paDeviceExecution) {
        }

        void enableHandler() override {
        }

        void disableHandler() override {
        }
    };

    const StringId E_DelayNameID = "E_DELAY"_STRID;
    const StringId E_DelayManualTimerName = "E_DELAY_TestManualTimer"_STRID;
    const StringId E_DelayTestECET = "E_DELAY_TestECET"_STRID;
    const StringId E_DelayTestDevice = "E_DELAY_TestDevice"_STRID;

    //! Makes the manual timer available to the timer handler factory, only used for the test device below
    TimerHandlerFactory::EntryImpl<ManualTimerHandler> manualTimerEntry(E_DelayManualTimerName);

    //! Records the timer expiries (event chains started by the timer) instead of processing them; never started
    class RecordingECET : public CEventChainExecutionThread {
      public:
        RecordingECET() : CEventChainExecutionThread(E_DelayTestECET) {
        }

        void startEventChain(TEventEntry) override {
          ++mQueuedExpiries;
        }

        int mQueuedExpiries = 0;
    };

    //! E_DELAY which records the timer tick of each EO it sends
    class ObservedE_DELAY : public FORTE_E_DELAY {
      public:
        ObservedE_DELAY(CFBContainer &paContainer, CTimerHandler &paTimer) :
            FORTE_E_DELAY(E_DelayNameID, paContainer),
            mTimer(paTimer) {
        }

        std::vector<Ticks> mEOTicks;

      protected:
        void writeOutputData(TEventID paEO) override {
          mEOTicks.push_back(mTimer.getForteTime());
          FORTE_E_DELAY::writeOutputData(paEO);
        }

      private:
        CTimerHandler &mTimer;
    };

    //! Test device using the manual timer; the default timer of the factory is only changed while it is created
    std::unique_ptr<forte::test::CTesterDevice> createDeviceWithManualTimer() {
      const StringId previousDefault = TimerHandlerFactory::getDefaultImpl();
      BOOST_REQUIRE(TimerHandlerFactory::setDefaultImpl(E_DelayManualTimerName));
      auto device = std::make_unique<forte::test::CTesterDevice>(E_DelayTestDevice);
      TimerHandlerFactory::setDefaultImpl(previousDefault);
      return device;
    }

    struct E_DELAY_TestFixture {
        static constexpr TEventID START = 0;
        static constexpr TEventID STOP = 1;

        E_DELAY_TestFixture() :
            mDevice(createDeviceWithManualTimer()),
            mTimer(static_cast<ManualTimerHandler &>(mDevice->getTimer())),
            mFB(std::make_unique<ObservedE_DELAY>(mDevice->getTestResource(), mTimer)) {
          BOOST_REQUIRE(mFB->initialize());
          mFB->changeExecutionState(EMGMCommandType::Reset);
          mFB->changeExecutionState(EMGMCommandType::Start);
          BOOST_REQUIRE(mFB->getState() == CFunctionBlock::E_FBStates::Running);
        }

        ~E_DELAY_TestFixture() {
          mFB->deinitialize();
        }

        //! Sets the delay and returns its length in timer ticks
        Ticks setDelay(std::chrono::milliseconds paDelay) {
          mFB->var_DT.setFromMilliSeconds(paDelay.count());
          const auto timeToTimerUnit =
              CIEC_ANY_DURATION::csmForteTimeBaseUnitsPerSecond / CTimerHandler::getTicksPerSecond();
          const auto ticks = static_cast<CIEC_TIME::TValueType>(mFB->var_DT) / timeToTimerUnit;
          return ticks > 0 ? static_cast<Ticks>(ticks) : Ticks{1};
        }

        void send(TEventID paEIID) {
          mFB->receiveInputEvent(paEIID, &mECET);
        }

        //! Advances the timer by paTicks; each expiry is handed to E_DELAY in the tick in which it was queued
        void tick(Ticks paTicks) {
          for (Ticks i = 0; i < paTicks; ++i) {
            mTimer.nextTick();
            for (; mECET.mQueuedExpiries > 0; --mECET.mQueuedExpiries) {
              mFB->receiveInputEvent(cgExternalEventID, &mECET);
            }
          }
        }

        Ticks now() const {
          return mTimer.getForteTime();
        }

        const std::vector<Ticks> &eoTicks() const {
          return mFB->mEOTicks;
        }

        std::unique_ptr<forte::test::CTesterDevice> mDevice;
        ManualTimerHandler &mTimer;
        RecordingECET mECET;
        std::unique_ptr<ObservedE_DELAY> mFB;
    };
  } // namespace

  BOOST_FIXTURE_TEST_SUITE(E_DELAYTests, E_DELAY_TestFixture)

  //! EO is sent once, exactly when the delay has elapsed
  BOOST_AUTO_TEST_CASE(normalDelay) {
    const Ticks delay = setDelay(200ms);
    const Ticks start = now();
    send(START);

    tick(delay - 1);
    BOOST_TEST(eoTicks().empty());

    tick(1);
    BOOST_REQUIRE_EQUAL(eoTicks().size(), 1U);
    BOOST_TEST(eoTicks().front() == start + delay);

    // E_DELAY is one shot
    tick(delay * 2);
    BOOST_TEST(eoTicks().size() == 1U);
  }

  //! STOP right after START (in the same timer tick) cancels the delay
  BOOST_AUTO_TEST_CASE(abortedDelay) {
    const Ticks delay = setDelay(200ms);
    send(START);
    send(STOP);

    tick(delay * 2);
    BOOST_TEST(eoTicks().empty());
  }

  //! STOP while the delay is running cancels it
  BOOST_AUTO_TEST_CASE(stoppedWhileRunning) {
    const Ticks delay = setDelay(200ms);
    send(START);
    tick(delay / 2);
    send(STOP);

    tick(delay * 2);
    BOOST_TEST(eoTicks().empty());
  }

  //! A START while the delay is running is ignored: EO is sent once, after the delay of the first START
  BOOST_AUTO_TEST_CASE(multipleStarts) {
    const Ticks delay = setDelay(200ms);
    const Ticks start = now();
    send(START);
    tick(delay / 2);
    send(START);

    tick(delay * 2);
    BOOST_REQUIRE_EQUAL(eoTicks().size(), 1U);
    BOOST_TEST(eoTicks().front() == start + delay);
  }

  //! A START after the delay has elapsed starts a new delay
  BOOST_AUTO_TEST_CASE(startAfterElapsedDelay) {
    const Ticks delay = setDelay(200ms);
    send(START);
    tick(delay);
    BOOST_REQUIRE_EQUAL(eoTicks().size(), 1U);

    const Ticks secondStart = now();
    send(START);
    tick(delay * 2);
    BOOST_REQUIRE_EQUAL(eoTicks().size(), 2U);
    BOOST_TEST(eoTicks().back() == secondStart + delay);
  }

  BOOST_AUTO_TEST_SUITE_END()
} // namespace forte::iec61499::events::test
