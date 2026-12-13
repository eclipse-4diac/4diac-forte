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
 *  Franz Höpfinger - synchronize the thread handle, fix join after a restart
 *******************************************************************************/

#pragma once

#include "forte/util/criticalregion.h"
#include "forte/util/devlog.h"
#include "forte/datatypes/forte_time.h"
#include "forte/arch/forte_sem.h"
#include "forte/arch/forte_sync.h"

#include <memory>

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
        return mAlive;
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
        util::CCriticalRegion criticalRegion(mThreadHandleMutex);
        return mThreadHandle;
      }

    protected:
      constexpr long getStackSize() const {
        return mStackSize;
      }

      explicit CThreadBase(long paStackSize);

      virtual ~CThreadBase();

      /*! \brief set the alive flag for this flag
       */
      void setAlive(bool paVal) {
        bool oldAlive = mAlive;
        mAlive = paVal;
        if (oldAlive != mAlive) {
          onAliveChanged(mAlive);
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

      //! Completion of the current run, posted when the run ends. Each run gets its own, so a joiner of an earlier run
      //! can neither end a join of a later run nor be ended by it. Guarded by mThreadHandleMutex.
      std::shared_ptr<CSemaphore> mRunDone;

      TThreadHandle mThreadHandle;

      //! Protects mThreadHandle, which the thread itself clears when it ends
      CSyncObject mThreadHandleMutex;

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
      volatile bool mAlive;

      /*! \brief Mutex to avoid two different threads accessing start() or end() at the same time
       *  If two threads call start() at the same time, the thread will be created twice. A similar problem with end().
       *  See https://bugs.eclipse.org/bugs/show_bug.cgi?id=547620
       */
      CSyncObject mThreadMutex;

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
      mAlive(false) {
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
    util::CCriticalRegion handleRegion(mThreadHandleMutex);
    if (nullHandle == mThreadHandle) {
      mRunDone = std::make_shared<CSemaphore>();
      mThreadHandle = createThread(mStackSize);
      if (nullHandle == mThreadHandle) {
        DEVLOG_ERROR("Error could not create the thread!\n");
      }
    }
  }

  template<typename TThreadHandle, TThreadHandle nullHandle, typename ThreadDeletePolicy>
  void CThreadBase<TThreadHandle, nullHandle, ThreadDeletePolicy>::stop() {
    if (nullHandle != getThreadHandle()) {
      setAlive(false);
    }
  }

  template<typename TThreadHandle, TThreadHandle nullHandle, typename ThreadDeletePolicy>
  void CThreadBase<TThreadHandle, nullHandle, ThreadDeletePolicy>::end() {
    util::CCriticalRegion criticalRegion(mThreadMutex);
    if (nullHandle != getThreadHandle()) {
      stop();
      join();
    }
  }

  template<typename TThreadHandle, TThreadHandle nullHandle, typename ThreadDeletePolicy>
  void CThreadBase<TThreadHandle, nullHandle, ThreadDeletePolicy>::join() {
    std::shared_ptr<CSemaphore> runDone;
    {
      util::CCriticalRegion handleRegion(mThreadHandleMutex);
      if (nullHandle == mThreadHandle) {
        return;
      }
      runDone = mRunDone;
    }
    runDone->waitIndefinitely();
    runDone->inc(); // allow many joins
    // the thread posts its completion with mThreadHandleMutex held, it is done with this object once it released it
    util::CCriticalRegion handleRegion(mThreadHandleMutex);
  }

  template<typename TThreadHandle, TThreadHandle nullHandle, typename ThreadDeletePolicy>
  void CThreadBase<TThreadHandle, nullHandle, ThreadDeletePolicy>::runThread(CThreadBase *paThread) {
    // if pointer is ok
    if (nullptr != paThread) {
      TThreadHandle threadHandle;
      std::shared_ptr<CSemaphore> runDone;
      {
        // waits until start() has stored the handle
        util::CCriticalRegion handleRegion(paThread->mThreadHandleMutex);
        threadHandle = paThread->mThreadHandle;
        runDone = paThread->mRunDone;
      }
      paThread->setAlive(true);
      paThread->run();
      paThread->setAlive(false);
      {
        // one step for start() and join(): a new run can only be started once the completion of this one is posted
        util::CCriticalRegion handleRegion(paThread->mThreadHandleMutex);
        paThread->mThreadHandle = nullHandle;
        runDone->inc();
      }
      ThreadDeletePolicy::deleteThread(threadHandle);
    } else {
      DEVLOG_ERROR("pThread pointer is 0!");
    }
  }

} // namespace forte::arch
