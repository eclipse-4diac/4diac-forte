/*******************************************************************************
 * Copyright (c) 2026 Malte Grave
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Malte Grave - initial API and implementation
 *******************************************************************************/

#include <boost/test/unit_test.hpp>

#include <algorithm>
#include <vector>

#include "forte/device.h"
#include "forte/ecet.h"
#include "forte/esfb.h"
#include "forte/stringid.h"
#include "forte/timerha.h"
#include "forte/datatypes/forte_time.h"

#include "fbtests/fbtesterglobalfixture.h"
#include "../../core/src/typelib_internal.h"

using namespace forte::literals;

/* Tests for registering and unregistering timed FBs at the timer handler.
 *
 * The tests use their own timer handler which only advances when the test calls nextTick(), and an event chain
 * execution thread which records the started event chains instead of processing them. Everything runs in the test
 * thread, so the tests are deterministic. Any event source FB can be registered; an E_DELAY instance is used.
 */
namespace forte::test {

  namespace {
    //! Timer handler which only advances when the test calls nextTick()
    class ManualTimerHandler : public CTimerHandler {
      public:
        explicit ManualTimerHandler(CDeviceExecution &paDeviceExecution) : CTimerHandler(paDeviceExecution) {
        }

        void enableHandler() override {
        }

        void disableHandler() override {
        }

        void tick(unsigned int paTicks) {
          for (unsigned int i = 0; i < paTicks; ++i) {
            nextTick();
          }
        }
    };

    //! Event chain execution thread which records started event chains instead of processing them; never started
    class RecordingECET : public CEventChainExecutionThread {
      public:
        RecordingECET() : CEventChainExecutionThread("TimerTestECET"_STRID) {
        }

        void startEventChain(TEventEntry paEventToAdd) override {
          mTriggeredFBs.push_back(&paEventToAdd.getFB());
        }

        std::vector<const CFunctionBlock *> mTriggeredFBs;
    };

    //! Timeout used for the registrations and its length in timer ticks
    constexpr unsigned int timeoutMs = 10;
    const unsigned int timeoutTicks = std::max(1U, CTimerHandler::getTicksPerSecond() * timeoutMs / 1000);

    const StringId E_DelayFBInstanceName = "TimedFB"_STRID;
    const StringId E_DelayFBTypeID = "iec61499::events::E_DELAY"_STRID;

    struct TimerFixture {
        TimerFixture() : mTimer(CFBTestDataGlobalFixture::getResource().getDevice()->getDeviceExecution()) {
          mFB = dynamic_cast<CEventSourceFB *>(
              forte::createFB(E_DelayFBInstanceName, E_DelayFBTypeID, CFBTestDataGlobalFixture::getResource()));
          BOOST_REQUIRE(mFB != nullptr);
          BOOST_REQUIRE(mFB->initialize());
          mFB->setEventChainExecutor(&mECET);
          mTimeout.setFromMilliSeconds(timeoutMs);
        }

        ~TimerFixture() {
          if (mFB != nullptr) {
            forte::deleteFB(mFB);
          }
        }

        size_t triggerCount() const {
          return mECET.mTriggeredFBs.size();
        }

        ManualTimerHandler mTimer;
        RecordingECET mECET;
        CEventSourceFB *mFB = nullptr;
        CIEC_TIME mTimeout;
    };
  } // namespace

  BOOST_FIXTURE_TEST_SUITE(TimerHandler, TimerFixture)

  //! Reference behaviour: a one shot registration fires exactly once, when its timeout has elapsed
  BOOST_AUTO_TEST_CASE(oneShotRegistrationFiresOnceAtTimeout) {
    mTimer.registerOneShotTimedFB(mFB, mTimeout);

    mTimer.tick(timeoutTicks - 1);
    BOOST_TEST(triggerCount() == 0);

    mTimer.tick(1);
    BOOST_REQUIRE(triggerCount() == 1);
    BOOST_TEST(mECET.mTriggeredFBs.front() == mFB);

    mTimer.tick(timeoutTicks * 2);
    BOOST_TEST(triggerCount() == 1);
  }

  //! An unregistration in the same tick as the registration cancels it (E_DELAY STOP right after START)
  BOOST_AUTO_TEST_CASE(unregisterCancelsRegistrationOfTheSameTick) {
    mTimer.registerOneShotTimedFB(mFB, mTimeout);
    mTimer.unregisterTimedFB(mFB);

    mTimer.tick(timeoutTicks * 2);
    BOOST_TEST(triggerCount() == 0);
  }

  //! A registration after the unregistration in the same tick is kept and fires exactly once (E_RDELAY restart)
  BOOST_AUTO_TEST_CASE(registrationAfterUnregistrationStillFires) {
    mTimer.registerOneShotTimedFB(mFB, mTimeout);
    mTimer.unregisterTimedFB(mFB);
    mTimer.registerOneShotTimedFB(mFB, mTimeout);

    mTimer.tick(timeoutTicks * 2);
    BOOST_REQUIRE(triggerCount() == 1);
    BOOST_TEST(mECET.mTriggeredFBs.front() == mFB);
  }

  //! An unregistration of a registration made in an earlier tick cancels it as well
  BOOST_AUTO_TEST_CASE(unregisterCancelsRegistrationOfAnEarlierTick) {
    mTimer.registerOneShotTimedFB(mFB, mTimeout);
    mTimer.tick(1);
    mTimer.unregisterTimedFB(mFB);

    mTimer.tick(timeoutTicks * 2);
    BOOST_TEST(triggerCount() == 0);
  }

  BOOST_AUTO_TEST_CASE(deletedFBIsNotTriggered) {
    mTimer.registerOneShotTimedFB(mFB, mTimeout);
    mTimer.unregisterTimedFB(mFB);
    forte::deleteFB(mFB);
    mFB = nullptr;

    mTimer.tick(timeoutTicks * 2);
    BOOST_TEST(triggerCount() == 0);
  }

  BOOST_AUTO_TEST_SUITE_END()

} // namespace forte::test
