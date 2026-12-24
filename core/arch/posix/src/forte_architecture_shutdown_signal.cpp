/*******************************************************************************
 * Copyright (c) 2026 Malte Grave
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *  Malte Grave - initial API and implementation and/or initial documentation
 *******************************************************************************/

#include "forte/arch/forte_architecture_shutdown_signal.h"

#include <atomic>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <pthread.h>
#include <thread>

#include "forte/util/devlog.h"

namespace forte::arch {
  struct CShutdownSignal::SImpl {
      sigset_t mSignals;
      TCallback mOnShutdownRequest = nullptr;
      std::atomic<bool> mStopping{false};
      std::thread mThread;

      void run() {
        while (true) {
          int signal = 0;
          if (const int result = sigwait(&mSignals, &signal); result != 0) {
            if (result == EINTR) {
              continue;
            }
            // any other error would repeat at once: stop instead of spinning
            DEVLOG_ERROR("Waiting for shutdown signals failed: %s. SIGINT, SIGTERM and SIGHUP no longer stop FORTE, "
                         "other signals such as SIGKILL still do.\n",
                         strerror(result));
            return;
          }
          if (mStopping) {
            return;
          }
          mOnShutdownRequest();
        }
      }
  };

  CShutdownSignal::CShutdownSignal() : mImpl(std::make_unique<SImpl>()) {
    sigemptyset(&mImpl->mSignals);
    sigaddset(&mImpl->mSignals, SIGINT);
    sigaddset(&mImpl->mSignals, SIGTERM);
    sigaddset(&mImpl->mSignals, SIGHUP);
    pthread_sigmask(SIG_BLOCK, &mImpl->mSignals, nullptr);
  }

  CShutdownSignal::~CShutdownSignal() {
    if (mImpl->mThread.joinable()) {
      mImpl->mStopping = true;
      pthread_kill(mImpl->mThread.native_handle(), SIGTERM);
      mImpl->mThread.join();
    }
    // The signals stay blocked, unblocking them could still deliver one with its default action while the process ends.
  }

  void CShutdownSignal::listen(TCallback paOnShutdownRequest) {
    mImpl->mOnShutdownRequest = paOnShutdownRequest;
    mImpl->mThread = std::thread(&SImpl::run, mImpl.get());
  }
} // namespace forte::arch
