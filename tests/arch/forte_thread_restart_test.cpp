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
// join state of such a restarted thread, a stop() that arrives before the new thread is scheduled, a start() that
// arrives while a stopped run is still unwinding, and joins of two runs that follow each other closely.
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
        //! keeps the first run inside run() after it was told to stop, until the test clears it
        std::atomic<bool> mHoldFirstExit{false};
        std::atomic<bool> mFirstExitHeld{false};
        //! false if the second run reused the thread of the first one (a restart), true if it got a thread of its own
        std::atomic<bool> mSecondRunOnNewThread{false};
        //! upper bound per run so a lost stop fails the test instead of hanging it
        std::chrono::milliseconds mRunLimit{500ms};

        using arch::CThread::hasJoinWaiters;

        ~CRestartProbeThread() override {
          end(); // run() is overridden here and uses this class's members, so the base destructor would end too late
        }

      private:
        void run() override {
          static thread_local int runsOnThisThread = 0;
          const int run = mRunsStarted + 1; // runs follow each other, so only one thread writes mRunsStarted
          if (2 == run) {
            mSecondRunOnNewThread = (0 == runsOnThisThread);
          }
          ++runsOnThisThread;
          // published after mSecondRunOnNewThread, so a test that sees the second run also sees where it runs
          mRunsStarted = run;

          const auto limit = Clock::now() + mRunLimit;
          while (isAlive() && !mRelease && Clock::now() < limit) {
            std::this_thread::sleep_for(1ms);
          }
          if (1 == run && mHoldFirstExit) {
            mFirstExitHeld = true;
            const auto holdLimit = Clock::now() + mRunLimit;
            while (mHoldFirstExit && Clock::now() < holdLimit) {
              std::this_thread::sleep_for(1ms);
            }
          }
          ++mRunsFinished;
        }
    };

    class CShortRunThread : public arch::CThread {
      public:
        ~CShortRunThread() override {
          end();
        }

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

    std::jthread releaser([&] {
      std::this_thread::sleep_for(100ms);
      thread.mRelease = true;
    });
    thread.join();
    // join() must not return before the second run has ended
    BOOST_CHECK_EQUAL(thread.mRunsFinished.load(), 2);
    releaser.join();
  }

  // Whether stop() comes before the new thread is scheduled is left to the scheduler: forcing that order would need a
  // hook in the platform's thread creation. Against the code without the fix this failed in every one of 12 runs.
  BOOST_AUTO_TEST_CASE(stopRightAfterStartEndsTheRun) {
    int slowEnds = 0;
    for (int round = 0; round < 10; ++round) {
      CRestartProbeThread thread;
      thread.start();
      thread.stop();
      const auto begin = Clock::now();
      // join() and not end(): a second stop() would end a run that lost the first one
      thread.join();
      if (Clock::now() - begin > 250ms) {
        ++slowEnds; // the run ignored stop() and only ended at mRunLimit
      }
    }
    BOOST_CHECK_EQUAL(slowEnds, 0);
  }

  BOOST_AUTO_TEST_CASE(startWhileStoppedRunUnwindsRestarts) {
    CRestartProbeThread thread;
    thread.mHoldFirstExit = true;
    thread.mRunLimit = 2s;

    thread.start();
    BOOST_REQUIRE(waitFor([&] { return thread.isAlive(); }, 1s));
    thread.stop();
    // the first run was told to stop but has not left run(), so the start() below meets it unwinding
    BOOST_REQUIRE(waitFor([&] { return thread.mFirstExitHeld.load(); }, 1s));
    // a join() of the stopped run also waits for the run its thread starts again, as the thread still uses the object
    std::atomic<int> finishedWhenJoined{-1};
    std::jthread joiner([&] {
      thread.join();
      finishedWhenJoined = thread.mRunsFinished.load();
    });
    BOOST_REQUIRE(waitFor([&] { return thread.hasJoinWaiters(); }, 1s));
    // same guard CEventChainExecutionThread::changeExecutionState(Start) uses
    if (!thread.isAlive()) {
      thread.start();
    }
    thread.mHoldFirstExit = false;
    BOOST_CHECK(waitFor([&] { return thread.mRunsStarted == 2 && thread.isAlive(); }, 1s));
    BOOST_CHECK(!thread.mSecondRunOnNewThread);
    thread.end();
    BOOST_CHECK_EQUAL(thread.mRunsFinished.load(), 2);
    joiner.join();
    BOOST_CHECK_EQUAL(finishedWhenJoined.load(), 2);
  }

  // A join() belongs to the run that was active when it was called. When that run ends and the next one starts
  // right away, the join of the first run has to end, and a join of the second run has to wait for the second run.
  BOOST_AUTO_TEST_CASE(joinEndsWithTheRunItJoined) {
    int newThreadRounds = 0;
    for (int round = 0; round < 200; ++round) {
      CRestartProbeThread thread;
      thread.mRunLimit = 3s;
      thread.start();
      BOOST_REQUIRE(waitFor([&] { return thread.isAlive(); }, 1s));

      std::atomic<bool> firstJoined{false};
      std::atomic<int> finishedWhenFirstJoined{-1};
      std::jthread firstJoiner([&] {
        thread.join();
        finishedWhenFirstJoined = thread.mRunsFinished.load();
        firstJoined = true;
      });
      // the first run may only end once the join has registered for it
      BOOST_REQUIRE(waitFor([&] { return thread.hasJoinWaiters(); }, 1s));

      thread.mRelease = true;
      // alive turns false in runThread() once run() has returned, just before the run ends
      BOOST_REQUIRE(waitFor([&] { return !thread.isAlive(); }, 1s));
      thread.mRelease = false;
      thread.start();
      BOOST_REQUIRE(waitFor([&] { return thread.mRunsStarted == 2; }, 1s));

      if (thread.mSecondRunOnNewThread) {
        ++newThreadRounds;
        BOOST_CHECK_MESSAGE(waitFor([&] { return firstJoined.load(); }, 1s), "round " << round);
        BOOST_CHECK_MESSAGE(1 == finishedWhenFirstJoined, "round " << round);

        std::atomic<bool> secondJoined{false};
        std::atomic<int> finishedWhenSecondJoined{-1};
        std::jthread secondJoiner([&] {
          thread.join();
          finishedWhenSecondJoined = thread.mRunsFinished.load();
          secondJoined = true;
        });
        // the first join has left, so a registered waiter is the second one
        BOOST_CHECK_MESSAGE(waitFor([&] { return thread.hasJoinWaiters(); }, 1s), "round " << round);
        BOOST_CHECK_MESSAGE(!secondJoined, "round " << round);
        thread.stop();
        secondJoiner.join();
        BOOST_CHECK_MESSAGE(2 == finishedWhenSecondJoined, "round " << round);
      } else {
        thread.stop();
      }
      firstJoiner.join();
    }
    BOOST_CHECK(newThreadRounds > 0);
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

  // A resource runs its ECET again on Stop -> Start. The join after the restart has to wait for the second run, and
  // the resource can be destroyed right after it. The ECET is stopped and started directly: a resource Stop keeps its
  // E_RESTART running until the ECET has delivered the STOP event, which a join right after the Stop can cut off. Each
  // Stop is joined, so every Start begins a fresh run; a restart while a run unwinds is covered by
  // startWhileStoppedRunUnwindsRestarts.
  BOOST_AUTO_TEST_CASE(resourceEcetStopStartJoinDestroy) {
    for (int round = 0; round < 20; ++round) {
      iec61499::system::EMB_RES res("RESTART_RES"_STRID, CFBTestDataGlobalFixture::getResource().getParent());
      BOOST_REQUIRE(res.initialize());
      res.changeExecutionState(EMGMCommandType::Reset);
      BOOST_REQUIRE(EMGMResponse::Ready == res.changeExecutionState(EMGMCommandType::Start));
      CEventChainExecutionThread &ecet = *res.getResourceEventExecution();
      BOOST_REQUIRE(waitFor([&] { return ecet.isAlive(); }, 1s));
      ecet.changeExecutionState(EMGMCommandType::Stop);
      ecet.joinEventChainExecutionThread();
      BOOST_REQUIRE(!ecet.isAlive());
      ecet.changeExecutionState(EMGMCommandType::Start);
      BOOST_CHECK(ecet.isAlive());
      ecet.changeExecutionState(EMGMCommandType::Stop);
      ecet.joinEventChainExecutionThread();
      BOOST_CHECK(!ecet.isAlive());
    }
  }

  BOOST_AUTO_TEST_SUITE_END()
} // namespace forte::test
