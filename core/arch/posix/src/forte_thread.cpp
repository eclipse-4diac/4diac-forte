/*******************************************************************************
 * Copyright (c) 2005 - 2017 ACIN, fortiss GmbH, Red Hat Inc
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *  Alois Zoitl, Rene Smodic, Martin Melik Merkiumians - initial API and implementation and/or initial documentation
 *  Alois Zoitl - extracted common functions to new base class CThreadBase
 *  Jens Reimann - fix waiting for thread initialization
 *******************************************************************************/
#include "forte/arch/forte_thread.h"
#include "forte/util/devlog.h"
#include <errno.h>
#include <cstring>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include "forte/util/criticalregion.h"

namespace forte::arch {
  CThreadBase<pthread_t>::TThreadHandleType CPosixThread::createThread(long paStackSize) {
    TThreadHandleType retVal = 0;

    if (paStackSize) {
      pthread_attr_t stAttr;

      if (pthread_attr_init(&stAttr)) {
        util::log::error("Error could not get the default thread attributes! {}", strerror(errno));
        return 0;
      }
#ifdef __CYGWIN__
      if (pthread_attr_setstacksize(&stAttr, paStackSize)) {
        log::error("Error could not set the stacksize for the thread! {}", strerror(errno));
        return 0;
      }
#else //__CYGWIN__
      if (pthread_attr_setstack(&stAttr, mStack, paStackSize)) {
        util::log::error("Error could not set the stacksize for the thread! {}", strerror(errno));
        return 0;
      }
#endif //__CYGWIN__
      if (pthread_create(&retVal, &stAttr, threadFunction, this)) {
        util::log::error("Error could not create the thread! {}", strerror(errno));
        return 0;
      }
      if (pthread_attr_destroy(&stAttr)) {
        util::log::error("Error could not free the thread attributes! {}", strerror(errno));
        return 0;
      }
    } else {
      if (pthread_create(&retVal, nullptr, threadFunction, this)) {
        util::log::error("Error could not create the thread! {}", strerror(errno));
        return 0;
      }
    }
    // Detach because we don't care about the thread anymore/don't need to join. To cleanup either call pthread_detach
    // or pthread_join
    pthread_detach(retVal);

    return retVal;
  }

  void *CPosixThread::threadFunction(void *paArguments) {
    // Get pointer to CThread object out of void pointer
    runThread(static_cast<CPosixThread *>(paArguments));
    return nullptr;
  }

  CPosixThread::CPosixThread(long paStackSize) : CThreadBase<pthread_t>(paStackSize) {
    if (0 != paStackSize) {
      mStack = new char[paStackSize];
    }
  }

  CPosixThread::~CPosixThread() = default;

  void CPosixThread::sleepThread(unsigned int paMilliSeconds) {
    struct timespec stReq = {static_cast<time_t>(paMilliSeconds / 1000),
                             static_cast<long>(1000000 * (paMilliSeconds % 1000))};
    nanosleep(&stReq, nullptr);
  }
} // namespace forte::arch
