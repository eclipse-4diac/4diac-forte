/*******************************************************************************
 * Copyright (c) 2026 HR Agrartechnik GmbH
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Franz Höpfinger - initial API and implementation and/or initial documentation
 *******************************************************************************/
#include <boost/test/unit_test.hpp>

#include "forte/arch/forte_thread.h"

#include <atomic>
#include <chrono>
#include <thread>

namespace forte::arch::test {
  namespace {
    class CRestartTestThread final : public CThread {
      public:
        std::atomic<int> mRuns{0};
        std::atomic<bool> mRunFinished{false};
        std::atomic<bool> mWaitForStop{false};

      private:
        void run() override {
          ++mRuns;
          while (mWaitForStop && isAlive()) {
            sleepThread(1);
          }
          sleepThread(100); // still busy after it was told to stop
          mRunFinished = true;
        }
    };

    // the first run ends when released, every later run runs until it is stopped and is still busy afterwards
    class CJoinRaceTestThread final : public CThread {
      public:
        using CThread::hasJoinWaiters;

        std::atomic<int> mRuns{0};
        std::atomic<int> mFinishedRuns{0};
        std::atomic<bool> mReleaseFirstRun{false};

      private:
        void run() override {
          const int thisRun = ++mRuns;
          while (thisRun == 1 && !mReleaseFirstRun) {
            sleepThread(1);
          }
          while (thisRun > 1 && isAlive()) {
            sleepThread(1);
          }
          if (thisRun > 1) {
            sleepThread(20);
          }
          mFinishedRuns = thisRun;
        }
    };
  } // namespace

  BOOST_AUTO_TEST_SUITE(forte_thread_test)

  BOOST_AUTO_TEST_CASE(endWaitsForASecondRun) {
    CRestartTestThread thread;

    // first run: ends by itself, the join leaves its completion posted
    thread.start();
    thread.join();
    BOOST_TEST(thread.mRunFinished);

    // second run: end() has to wait for this run, not take the completion of the first one
    thread.mRunFinished = false;
    thread.mWaitForStop = true;
    thread.start();
    for (int i = 0; i < 1000 && thread.mRuns < 2; ++i) {
      CThread::sleepThread(1);
    }
    BOOST_TEST(thread.mRuns == 2);
    thread.end();
    BOOST_TEST(thread.mRunFinished);
  }

  BOOST_AUTO_TEST_CASE(joinFromAnotherThreadDuringRestart) {
    // a join() of the first run in another thread races with the start() of the second run;
    // whatever the order, that join must end with the first run and end() must wait for the second one
    for (int i = 0; i < 200; ++i) {
      CJoinRaceTestThread thread;
      std::atomic<bool> joined{false};
      thread.start();
      std::jthread joiner([&thread, &joined] {
        thread.join();
        joined = true;
      });
      for (int j = 0; j < 1000 && !thread.hasJoinWaiters(); ++j) {
        CThread::sleepThread(1);
      }
      BOOST_TEST(thread.hasJoinWaiters()); // the joiner waits for the first run before that run is released
      thread.mReleaseFirstRun = true;
      // yield rather than sleep, so the restart below still races with the join
      const auto firstRunLimit = std::chrono::steady_clock::now() + std::chrono::seconds(1);
      while (thread.mFinishedRuns < 1 && std::chrono::steady_clock::now() < firstRunLimit) {
        std::this_thread::yield();
      }
      BOOST_REQUIRE(thread.mFinishedRuns == 1);
      for (int j = 0; j < 100000 && thread.mRuns < 2; ++j) {
        thread.start(); // does nothing until the first run has released its handle
        std::this_thread::yield();
      }
      BOOST_TEST(thread.mRuns == 2);
      for (int j = 0; j < 1000 && !joined; ++j) {
        CThread::sleepThread(1);
      }
      BOOST_TEST(joined); // the second run is still running, it must not hold up a join of the first one
      thread.end();
      BOOST_TEST(thread.mFinishedRuns == 2);
      joiner.join();
    }
  }

  BOOST_AUTO_TEST_SUITE_END()
} // namespace forte::arch::test
