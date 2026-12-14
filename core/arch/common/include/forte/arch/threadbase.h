/*******************************************************************************
 * Copyright (c) 2016, 2017, 2018 fortiss GmbH, TU Vienna/ACIN
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *  Alois Zoitl - initial API and implementation and/or initial documentation
 *  Martin Melik-Merkumians - updates due to changes in CPThreadSemaphore
 *  Thomas Oellinger - per-run state so join() waits for the right run
 *******************************************************************************/

#pragma once

#include <atomic>

#include "forte/util/criticalregion.h"
#include "forte/util/devlog.h"
#include "forte/datatypes/forte_time.h"
#include "forte/arch/forte_sem.h"
#include "forte/arch/forte_sync.h"

namespace forte::arch {

  class EmptyThreadDeletePolicy {
    public:
      template<typename TThreadHandle>
      static void deleteThread(TThreadHandle) {
        // the empty delete policy does nothing
      }
  };

  template<typename TThreadHandle,
           TThreadHandle nullHandle = static_cast<TThreadHandle>(0),
           typename ThreadDeletePolicy = EmptyThreadDeletePolicy>
  class CThreadBase {
    public:
      typedef TThreadHandle TThreadHandleType;

      /*! \brief Indicates if the thread is allowed to execute.
       *
       *  This functions checks if the Thread is still executing user code in its run()-method.
       *  \return true if there the run method is active.
       */
      bool isAlive() const {
        return mAlive.load();
      }

      /*! \brief starts the Thread
       *
       *  By calling this method the execution in the run()-Method will be started. If necessary additional data
       *  can be created here. Because of inheritance reasons the best place for executing create is in this method.
       */
      void start();

      /*! \brief Stops the execution of the thread
       *
       *  This function immediately stops the execution of the thread (setting alive to false).
       */
      void stop();

      /*! \brief Stops the execution of the thread and waits for its end
       *
       *  This function immediately stops the execution of the thread (setting alive to false) and waits till
       *  this is finished.
       */
      void end();

      /*! \brief Waits for the Thread to finish its execution.
       *
       *  This function waits till the execution in the thread decides to end the execution. Blocks the caller!!!
       *  A start() that arrives while a stopped run is still unwinding makes the same thread run again; join() then
       *  also waits for that run, because the thread keeps using this object until it has left it.
       */
      void join();

      /*! \brief Set the deadline of the thread.
       *
       *  The default behaviour is to ignore the deadline.
       *  Architecture specific thread implementations may override this behaviour.
       */
      virtual void setDeadline(const CIEC_TIME &paVal) {
        mDeadline = paVal;
      }

      //! Get the current deadline of the thread.
      const CIEC_TIME &getDeadline() const {
        return mDeadline;
      }

      TThreadHandleType getThreadHandle() {
        return mThreadHandle;
      }

    protected:
      constexpr long getStackSize() const {
        return mStackSize;
      }

      explicit CThreadBase(long paStackSize);

      virtual ~CThreadBase();

      /*! \brief set the alive flag for this flag
       *
       * CThreadBase itself only calls this while holding mRunSync, so onAliveChanged() must not call start(), stop(),
       * end(), or join().
       */
      void setAlive(bool paVal) {
        if (mAlive.exchange(paVal) != paVal) {
          onAliveChanged(paVal);
        }
      }

      /*! \brief Helper method to run the thread.
       *
       * This method prepares the given thread and then runs it. This method will also handle everything needed for
       * the join implementation.
       *
       * This method is to be called by the system specific thread function.
       */
      static void runThread(CThreadBase *paThread);

      //! true while a caller waits in join(); lets tests release a run only once a join() has registered for it
      bool hasJoinWaiters() {
        util::CCriticalRegion runRegion(mRunSync);
        return nullptr != mJoinWaiters;
      }

      /*! \brief Pointer to the memory to be used for this thread'mSuspendSemaphore stack
       *
       *  This pointer is only not 0 if the stack is to be allocated by the architecture specific class.
       *  This depends on the operating system. If needed it should be allocated in the derived classes constructor.
       *  It will be deleted in the CThreadBase Destructor
       */
      char *mStack;

    private:
      /*! \brief Abstract method for the code to execute in the thread.
       *
       *  This thread class has to provide means that the code a inheriting class will add to the run()-method will
       *  be executed in a separated thread regarding the creator of the CThread class.
       *
       *  The inheriting class has to fulfill the following rules when using the run method:
       *    - To end the thread execution simple leave the run()-method
       *    - In order to allow the deletion and stopping of the thread add frequent checks to isAlive() and end the
       *      execution if isAlive() returns false.
       */
      virtual void run() = 0;

      /*! \brief create the thread and return a handle to it
       *
       * @param paStackSize size of the stack in bytes to allocate for this thread
       * @return handle to the newly created thread
       */
      virtual TThreadHandleType createThread(long paStackSize) = 0;

      /*! \brief Call back allowing children to perform child specific actions on alive state changes
       *
       * @param paNewValue the new value of the alive flag
       */
      virtual void onAliveChanged(bool paNewValue) {
        (void) paNewValue; // inhibit compiler warning
      }

      /*! \brief One caller waiting in join(), registered for the run that was active when it called.
       *
       *  Each waiter has its own semaphore, so the end of a run wakes exactly the callers that joined that run.
       *  A shared semaphore cannot tell runs apart: a post left over from one run could end a join on the next,
       *  or a start() clearing it could keep a caller of the previous run waiting for the next one.
       */
      struct SJoinWaiter {
          CSemaphore mRunEnded;
          SJoinWaiter *mNext;
          //! set by the ending run while it holds mRunSync; join() returns only once this is set
          bool mWoken = false;
      };

      //! callers waiting for the current run to end, guarded by mRunSync
      SJoinWaiter *mJoinWaiters;

      /*! \brief Fallback for a join() whose own semaphore could not be created.
       *
       *  Creating a semaphore allocates on some platforms (e.g., FreeRTOS, Win32); if that fails, waiting on it returns
       *  at once. join() then waits on this one, created once with the object, in short steps until its run has ended,
       *  instead of returning while the ending run may still use its waiter.
       */
      CSemaphore mJoinFallback;

      //! how often a join() on mJoinFallback checks whether its run has ended, in nanoseconds (1 ms)
      static constexpr TForteUInt64 scmJoinFallbackPoll = 1000000;

      TThreadHandle mThreadHandle;

      /*! \brief Size of the stack used by this thread.
       */
      long mStackSize;

      /*! \brief Flag that indicates if the Thread is alive.
       *
       *  This flag has two main purposes:
       *    -# indicate for other classes if the thread is still executing
       *    -# use in the run()-method to check if the thread is still allowed to execute (e.g. while(isAlive()) ).
       *       This is important for stopping and destroying threads.
       */
      std::atomic<bool> mAlive;

      /*! \brief Mutex to avoid two different threads accessing start() or end() at the same time
       *  If two threads call start() at the same time, the thread will be created twice. A similar problem with end().
       *  See https://bugs.eclipse.org/bugs/show_bug.cgi?id=547620
       */
      CSyncObject mThreadMutex;

      /*! \brief Guards the state of the current run: mThreadHandle, mRunActive, mRestartRequested, and alive changes.
       *
       *  Separate from mThreadMutex because end() holds that one while it waits in join(), and the ending run needs
       *  this lock to wake the waiters.
       */
      CSyncObject mRunSync;

      /*! \brief True from start() until the thread has left its last run.
       *
       *  The same object may run several times (e.g., a resource's ECET across Stop -> Start). join() waits only while
       *  this is set, and only until the thread that was running when it was called has left this object. A run that
       *  this thread starts again for a start() during its unwinding is part of that, a run on a new thread is not.
       */
      bool mRunActive;

      /*! \brief start() arrived after stop() while the stopped run was still unwinding.
       *
       *  No second thread may be created on this object then, so the running thread calls run() again instead.
       */
      bool mRestartRequested;

      //! deadline the thread needs to be finish its execution. 0 means unconstrained.
      CIEC_TIME mDeadline;

    public:
      CThreadBase(const CThreadBase &) = delete;
      CThreadBase &operator=(const CThreadBase &) = delete;
  };

  template<typename TThreadHandle, TThreadHandle nullHandle, typename ThreadDeletePolicy>
  CThreadBase<TThreadHandle, nullHandle, ThreadDeletePolicy>::CThreadBase(long paStackSize) :
      mStack(nullptr),
      mThreadHandle(nullHandle),
      mStackSize(paStackSize),
      mJoinWaiters(nullptr),
      mAlive(false),
      mRunActive(false),
      mRestartRequested(false) {
  }

  template<typename TThreadHandle, TThreadHandle nullHandle, typename ThreadDeletePolicy>
  CThreadBase<TThreadHandle, nullHandle, ThreadDeletePolicy>::~CThreadBase() {
    end();
    if (nullptr != mStack) {
      delete[] mStack;
    }
  }

  template<typename TThreadHandle, TThreadHandle nullHandle, typename ThreadDeletePolicy>
  void CThreadBase<TThreadHandle, nullHandle, ThreadDeletePolicy>::start() {
    util::CCriticalRegion criticalRegion(mThreadMutex);
    util::CCriticalRegion runRegion(mRunSync);
    if (mRunActive) {
      if (!mAlive) {
        // the stopped run is still unwinding; creating a thread now would put two threads on this object
        mRestartRequested = true;
      }
      return;
    }
    mRunActive = true;
    // set here and not in runThread(): a stop() issued before the new thread gets scheduled must not be overwritten
    setAlive(true);
    mThreadHandle = createThread(mStackSize);
    if (nullHandle == mThreadHandle) {
      DEVLOG_ERROR("Error could not create the thread!\n");
      // no join() can have registered for this run: mRunSync is held since mRunActive was set
      mRunActive = false;
      setAlive(false);
    }
  }

  template<typename TThreadHandle, TThreadHandle nullHandle, typename ThreadDeletePolicy>
  void CThreadBase<TThreadHandle, nullHandle, ThreadDeletePolicy>::stop() {
    util::CCriticalRegion runRegion(mRunSync);
    mRestartRequested = false;
    if (mRunActive) {
      setAlive(false);
    }
  }

  template<typename TThreadHandle, TThreadHandle nullHandle, typename ThreadDeletePolicy>
  void CThreadBase<TThreadHandle, nullHandle, ThreadDeletePolicy>::end() {
    util::CCriticalRegion criticalRegion(mThreadMutex);
    stop();
    join();
  }

  template<typename TThreadHandle, TThreadHandle nullHandle, typename ThreadDeletePolicy>
  void CThreadBase<TThreadHandle, nullHandle, ThreadDeletePolicy>::join() {
    SJoinWaiter waiter;
    {
      util::CCriticalRegion runRegion(mRunSync);
      if (!mRunActive) {
        return;
      }
      waiter.mNext = mJoinWaiters;
      mJoinWaiters = &waiter;
    }
    // not holding mRunSync while waiting: the ending run needs it to wake the waiters
    waiter.mRunEnded.waitIndefinitely();
    for (;;) {
      {
        // The ending run wakes the waiters while it still holds mRunSync. Taking the lock here waits until it has
        // released it, so neither this object nor the waiter on this stack is destroyed while the run still uses it.
        util::CCriticalRegion runRegion(mRunSync);
        if (waiter.mWoken) {
          return;
        }
      }
      // the wait above returned without a wake-up: the waiter's semaphore could not be created
      mJoinFallback.timedWait(scmJoinFallbackPoll);
    }
  }

  template<typename TThreadHandle, TThreadHandle nullHandle, typename ThreadDeletePolicy>
  void CThreadBase<TThreadHandle, nullHandle, ThreadDeletePolicy>::runThread(CThreadBase *paThread) {
    // if pointer is ok
    if (nullptr != paThread) {
      TThreadHandle threadHandle;
      {
        // start() assigns the handle after createThread() returns, while holding mRunSync
        util::CCriticalRegion runRegion(paThread->mRunSync);
        threadHandle = paThread->mThreadHandle;
      }
      bool runAgain;
      do {
        paThread->run();
        util::CCriticalRegion runRegion(paThread->mRunSync);
        runAgain = paThread->mRestartRequested;
        paThread->mRestartRequested = false;
        if (runAgain) {
          paThread->setAlive(true);
        } else {
          paThread->setAlive(false);
          paThread->mThreadHandle = nullHandle;
          paThread->mRunActive = false;
          // a woken caller blocks on mRunSync before it leaves join(), so the waiters stay valid while this loop runs
          for (SJoinWaiter *waiter = paThread->mJoinWaiters; nullptr != waiter; waiter = waiter->mNext) {
            waiter->mWoken = true;
            waiter->mRunEnded.inc();
          }
          if (nullptr != paThread->mJoinWaiters) {
            paThread->mJoinFallback.inc();
          }
          paThread->mJoinWaiters = nullptr;
        }
      } while (runAgain);
      ThreadDeletePolicy::deleteThread(threadHandle);
    } else {
      DEVLOG_ERROR("pThread pointer is 0!");
    }
  }

} // namespace forte::arch
