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

#include "../../core/fbtests/fbtestfixture.h"
#include "../../core/fbtests/fbtesterglobalfixture.h"
#include "forte/device.h"
#include "forte/datatypes/forte_time.h"
#include "forte/arch/forte_sync.h"
#include "forte/arch/forte_thread.h"
#include "forte/stringid.h"
#include "forte/timerha.h"
#include "forte/util/criticalregion.h"

#include <chrono>
#include <cstdint>
#include <deque>
#include <optional>

using namespace forte::literals;
using namespace std::chrono_literals;

/* The EO of E_DELAY is sent by the timer handler thread, so its arrival depends on scheduling. The tests record when
 * each EO arrives and check it against an interval instead of looking at the event queue at fixed points in time:
 * - lower bound in timer ticks: the EO may not arrive before the delay has elapsed on the timer, counted from before
 *   START was triggered. Under load the timer thread may lag behind and catch up missed ticks at once, so wall clock
 *   time would not be exact here.
 * - upper bound in wall clock time: the delay counted from after START was queued, plus a tolerance for slow runners.
 *
 * Events triggered by the test and timer expiries are processed in the order in which they were queued.
 */
namespace forte::iec61499::events::test {
  using Clock = std::chrono::steady_clock;

  //! How late an EO may arrive after the delay has elapsed
  constexpr auto lateTolerance = 300ms;

  //! How often a trial is repeated when the test thread was too slow to queue an event in time
  constexpr int maxTrials = 5;

  using Ticks = uint_fast64_t;

  const StringId E_DelayFBTypeID = "iec61499::events::E_DELAY"_STRID;

  struct E_DELAY_TestFixture : public forte::test::CFBTestFixtureBase {
      static constexpr TEventID START = 0;
      static constexpr TEventID STOP = 1;
      static constexpr TEventID EO = 0;

      struct OutputEvent {
          TEventID mEventID;
          Clock::time_point mArrival;
          Ticks mArrivalTick;
      };

      E_DELAY_TestFixture() : CFBTestFixtureBase(E_DelayFBTypeID) {
        setInputData({&mDT});
        setup();
      }

      void setDelay(std::chrono::milliseconds paDelay) {
        mDT.setFromMilliSeconds(paDelay.count());
      }

      static void sleepUntil(Clock::time_point paTimePoint) {
        while (Clock::now() < paTimePoint) {
          arch::CThread::sleepThread(1);
        }
      }

      //! Triggers an input event, returns when it has been queued
      Clock::time_point trigger(TEventID paEIID) {
        triggerEvent(paEIID);
        return Clock::now();
      }

      //! Current time of the timer handler in ticks
      static Ticks timerTicks() {
        return forte::test::CFBTestDataGlobalFixture::getDevice().getTimer().getForteTime();
      }

      //! Timer tick at which a delay started at paStartTick (or later) expires at the earliest
      static Ticks expiryTick(Ticks paStartTick, std::chrono::milliseconds paDelay) {
        return paStartTick + static_cast<Ticks>(paDelay.count()) * CTimerHandler::getTicksPerSecond() / 1000;
      }

      //! Takes the next output event, waiting at most until the deadline. Its arrival time is checked separately.
      std::optional<OutputEvent> waitForOutputEvent(Clock::time_point paDeadline) {
        while (true) {
          {
            util::CCriticalRegion criticalRegion(mArrivalLock);
            if (!mOutputEvents.empty()) {
              OutputEvent event = mOutputEvents.front();
              mOutputEvents.pop_front();
              return event;
            }
          }
          if (Clock::now() >= paDeadline) {
            return std::nullopt;
          }
          arch::CThread::sleepThread(1);
        }
      }

      bool noOutputEvents() {
        util::CCriticalRegion criticalRegion(mArrivalLock);
        return mOutputEvents.empty();
      }

      void clearOutputEvents() {
        util::CCriticalRegion criticalRegion(mArrivalLock);
        mOutputEvents.clear();
      }

      //! Checks that the next output event is an EO which arrived not before paEarliestTick and not after paLatest
      OutputEvent checkEOWithin(Ticks paEarliestTick, Clock::time_point paLatest) {
        const auto event = waitForOutputEvent(paLatest);
        BOOST_REQUIRE_MESSAGE(event.has_value(), "no EO arrived until the latest expected arrival");
        BOOST_CHECK_EQUAL(event->mEventID, EO);
        BOOST_CHECK_MESSAGE(event->mArrivalTick >= paEarliestTick, "EO arrived before the delay elapsed");
        BOOST_CHECK_MESSAGE(event->mArrival <= paLatest, "EO arrived too late");
        return *event;
      }

      CIEC_TIME mDT;

    private:
      //! Records the output events with their arrival time; replaces the event recording of the base fixture
      void executeEvent(TEventID paEIID, CEventChainExecutionThread *const) override {
        util::CCriticalRegion criticalRegion(mArrivalLock);
        mOutputEvents.push_back({paEIID, Clock::now(), timerTicks()});
      }

      arch::CSyncObject mArrivalLock;
      std::deque<OutputEvent> mOutputEvents;
  };

  BOOST_FIXTURE_TEST_SUITE(E_DELAYTests, E_DELAY_TestFixture)

  //! EO is sent once, after the delay has elapsed
  BOOST_AUTO_TEST_CASE(normalDelay) {
    constexpr auto delay = 200ms;
    setDelay(delay);

    const auto requestedTick = timerTicks();
    const auto queued = trigger(START);

    checkEOWithin(expiryTick(requestedTick, delay), queued + delay + lateTolerance);

    // Waiting here so the event is consumed
    // We don't have a cleaner way of doing this in the test framework I think
    arch::CThread::sleepThread(100);
    BOOST_CHECK(noOutputEvents());
  }

  //! STOP processed before the delay elapsed cancels it, no EO is sent
  BOOST_AUTO_TEST_CASE(abortedDelay) {
    constexpr auto delay = 500ms;
    setDelay(delay);

    for (int trial = 1; trial <= maxTrials; ++trial) {
      clearOutputEvents();
      const auto requested = Clock::now();
      const auto requestedTick = timerTicks();
      trigger(START);
      const auto stopQueued = trigger(STOP);

      if (timerTicks() < expiryTick(requestedTick, delay)) {
        // STOP is processed before the expiry, so no EO may arrive
        sleepUntil(requested + delay + lateTolerance);
        BOOST_CHECK_MESSAGE(noOutputEvents(), "EO sent although STOP was queued before the delay elapsed");
        return;
      }

      // STOP may have been processed after the expiry: not judged, let a possible EO arrive and repeat
      BOOST_TEST_MESSAGE("abortedDelay: STOP queued too late in trial " << trial << ", repeating");
      sleepUntil(stopQueued + delay + lateTolerance);
    }
    BOOST_FAIL("STOP could not be queued before the delay elapsed in " << maxTrials << " trials");
  }

  //! A START while the delay is running is ignored: EO is sent once, after the delay of the first START
  BOOST_AUTO_TEST_CASE(multipleStarts) {
    constexpr auto delay = 400ms;
    constexpr auto secondStart = 200ms;
    setDelay(delay);

    for (int trial = 1; trial <= maxTrials; ++trial) {
      clearOutputEvents();
      const auto requested = Clock::now();
      const auto requestedTick = timerTicks();
      const auto firstQueued = trigger(START);

      sleepUntil(requested + secondStart);
      const auto secondRequestedTick = timerTicks();
      const auto secondQueued = trigger(START);

      if (timerTicks() < expiryTick(requestedTick, delay)) {
        // The second START is processed while the first delay is running and must be ignored. A restart by it would
        // send EO only after its own delay, so the first EO must arrive before that.
        const auto event = checkEOWithin(expiryTick(requestedTick, delay), firstQueued + delay + lateTolerance);
        BOOST_CHECK_MESSAGE(event.mArrivalTick < expiryTick(secondRequestedTick, delay),
                            "EO arrived only after the delay of the second START, which restarted the delay");

        // no second EO from a delay started by the second START
        sleepUntil(secondQueued + delay + lateTolerance);
        BOOST_CHECK_MESSAGE(noOutputEvents(), "the second START started another delay");
        return;
      }

      // The second START may have been processed after the first EO and then correctly starts a new delay
      // let its EO arrive and repeat
      BOOST_TEST_MESSAGE("multipleStarts: second START queued too late in trial " << trial << ", repeating");
      sleepUntil(secondQueued + delay + lateTolerance);
    }
    BOOST_FAIL("the second START could not be queued while the first delay was running in " << maxTrials << " trials");
  }

  BOOST_AUTO_TEST_SUITE_END()
} // namespace forte::iec61499::events::test
