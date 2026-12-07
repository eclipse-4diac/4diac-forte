/*******************************************************************************
 * Copyright (c) 2026 Thomas Oellinger
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Thomas Oellinger - initial API and implementation and/or initial documentation
 *******************************************************************************/
#include <boost/test/unit_test.hpp>

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>

#include "forte/arch/forte_thread.h"
#include "forte/ecet.h"

#include "../core/fbtests/fbtesterglobalfixture.h"

using namespace forte::literals;

// One thread object may run several times; CResource Stop -> Start restarts its ECET this way. These cases cover the
// join state of such a restarted thread, a stop() that arrives before the new thread is scheduled, and a start() that
// arrives while a stopped run is still unwinding.
namespace forte::test {
  namespace {
    using namespace std::chrono_literals;
    using Clock = std::chrono::steady_clock;

    template<typename TPredicate>
    bool waitFor(TPredicate paPredicate, std::chrono::milliseconds paTimeout) {
      const auto deadline = Clock::now() + paTimeout;
      while (!paPredicate()) {
        if (Clock::now() > deadline) {
          return false;
        }
        std::this_thread::sleep_for(1ms);
      }
      return true;
    }

    class CRestartProbeThread : public arch::CThread {
      public:
        std::atomic<bool> mRelease{false};
        std::atomic<int> mRunsStarted{0};
        std::atomic<int> mRunsFinished{0};
        //! time a run keeps unwinding after it was told to stop, like an ECET finishing an FB
        std::chrono::milliseconds mExitDelay{0ms};
        //! upper bound per run so a lost stop fails the test instead of hanging it
        std::chrono::milliseconds mRunLimit{500ms};

        ~CRestartProbeThread() override {
          // The base destructor's end() is the code under test and may return early on a broken build;
          // make sure no run outlives this object regardless.
          stop();
          waitFor([this] { return mRunsStarted == mRunsFinished; }, 3s);
          waitFor([this] { return getThreadHandle() == TThreadHandleType{}; }, 3s);
          std::this_thread::sleep_for(20ms); // runThread's tail posts the join semaphore after clearing the handle
        }

      private:
        void run() override {
          ++mRunsStarted;
          const auto limit = Clock::now() + mRunLimit;
          while (isAlive() && !mRelease && Clock::now() < limit) {
            std::this_thread::sleep_for(1ms);
          }
          std::this_thread::sleep_for(mExitDelay);
          ++mRunsFinished;
        }
    };

    class CShortRunThread : public arch::CThread {
      private:
        void run() override {
        }
    };
  } // namespace

  BOOST_AUTO_TEST_SUITE(ThreadRestartJoin)

  BOOST_AUTO_TEST_CASE(joinWaitsForRestartedRun) {
    CRestartProbeThread thread;
    thread.mRunLimit = 2s;

    thread.start();
    BOOST_REQUIRE(waitFor([&] { return thread.isAlive(); }, 1s));
    thread.mRelease = true;
    thread.join();
    BOOST_REQUIRE_EQUAL(thread.mRunsFinished.load(), 1);

    thread.mRelease = false;
    thread.start();
    BOOST_REQUIRE(waitFor([&] { return thread.mRunsStarted == 2; }, 1s));

    std::thread releaser([&] {
      std::this_thread::sleep_for(100ms);
      thread.mRelease = true;
    });
    thread.join();
    // join() must not return before the second run has ended
    BOOST_CHECK_EQUAL(thread.mRunsFinished.load(), 2);
    releaser.join();
  }

  BOOST_AUTO_TEST_CASE(stopRightAfterStartEndsTheRun) {
    int slowEnds = 0;
    for (int round = 0; round < 10; ++round) {
      CRestartProbeThread thread;
      thread.start();
      thread.stop();
      const auto begin = Clock::now();
      thread.end();
      if (Clock::now() - begin > 250ms) {
        ++slowEnds; // the run ignored stop() and only ended at mRunLimit
      }
    }
    BOOST_CHECK_EQUAL(slowEnds, 0);
  }

  BOOST_AUTO_TEST_CASE(startWhileStoppedRunUnwindsRestarts) {
    CRestartProbeThread thread;
    thread.mExitDelay = 100ms;
    thread.mRunLimit = 2s;

    thread.start();
    BOOST_REQUIRE(waitFor([&] { return thread.isAlive(); }, 1s));
    thread.stop();
    // same guard CEventChainExecutionThread::changeExecutionState(Start) uses
    if (!thread.isAlive()) {
      thread.start();
    }
    BOOST_CHECK(waitFor([&] { return thread.mRunsStarted == 2 && thread.isAlive(); }, 1s));
    thread.end();
    BOOST_CHECK_EQUAL(thread.mRunsFinished.load(), 2);
  }

  // A caller may destroy the thread object as soon as join() returns (eclipse-4diac/4diac-forte#1239). A run that
  // ends at once makes join() race with the end of runThread(); any write into the object after join() returned shows
  // up as a heap-use-after-free under AddressSanitizer.
  BOOST_AUTO_TEST_CASE(destroyRightAfterJoin) {
    for (int round = 0; round < 2000; ++round) {
      auto thread = std::make_unique<CShortRunThread>();
      thread->start();
      thread->join();
      BOOST_REQUIRE(!thread->isAlive());
      thread.reset();
    }
  }

  // The original symptom: destroying a resource whose ECET was restarted freed the thread object under the running
  // thread (use-after-free in setAlive(), SIGABRT, or a hang in about half of the runs before the fix). Kill does not
  // wait for the event the ECET is executing, so, like RMT_DEV::awaitShutdown(), the test joins before destroying;
  // that join is what returned early on a restarted ECET.
  BOOST_AUTO_TEST_CASE(resourceStopStartKillJoinDestroy) {
    for (int round = 0; round < 20; ++round) {
      iec61499::system::EMB_RES res("RESTART_RES"_STRID, CFBTestDataGlobalFixture::getResource().getParent());
      BOOST_REQUIRE(res.initialize());
      res.changeExecutionState(EMGMCommandType::Reset);
      BOOST_REQUIRE(EMGMResponse::Ready == res.changeExecutionState(EMGMCommandType::Start));
      BOOST_REQUIRE(waitFor([&] { return res.getResourceEventExecution()->isAlive(); }, 1s));
      BOOST_REQUIRE(EMGMResponse::Ready == res.changeExecutionState(EMGMCommandType::Stop));
      std::this_thread::sleep_for(20ms);
      BOOST_REQUIRE(EMGMResponse::Ready == res.changeExecutionState(EMGMCommandType::Start));
      BOOST_CHECK(res.getResourceEventExecution()->isAlive());
      res.getResourceEventExecution()->changeExecutionState(EMGMCommandType::Kill);
      res.getResourceEventExecution()->joinEventChainExecutionThread();
      BOOST_CHECK(!res.getResourceEventExecution()->isAlive());
    }
  }

  BOOST_AUTO_TEST_SUITE_END()
} // namespace forte::test
