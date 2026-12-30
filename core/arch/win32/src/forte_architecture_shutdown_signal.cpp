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
#include <thread>
#include <windows.h>

#include "forte/util/devlog.h"

namespace forte::arch {
  namespace {
    /*! Auto-reset event the console control handler sets for each shutdown request.
     *
     * Windows calls the handler in a new thread for every control event and SetConsoleCtrlHandler(FALSE) does not
     * wait for handlers that are already running. A handler may therefore still use the event after the destructor
     * has returned, so the event is created once and never closed: the process ends soon after anyway.
     */
    HANDLE requestEvent() {
      static const HANDLE event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
      return event;
    }

    BOOL WINAPI consoleCtrlHandler(DWORD paCtrlType) {
      if (paCtrlType != CTRL_C_EVENT && paCtrlType != CTRL_BREAK_EVENT) {
        return FALSE; // leave closing the console, logoff and system shutdown to the default handler
      }
      // Only hand the request over: the worker thread runs the callback, one request at a time
      SetEvent(requestEvent());
      return TRUE;
    }
  } // namespace

  struct CShutdownSignal::SImpl {
      TCallback mOnShutdownRequest = nullptr;
      std::atomic<bool> mStopping{false};
      std::thread mThread;

      void run() {
        while (true) {
          if (WaitForSingleObject(requestEvent(), INFINITE) != WAIT_OBJECT_0) {
            DEVLOG_ERROR("Waiting for shutdown requests failed: error %lu. Ctrl+C and Ctrl+Break no longer stop "
                         "FORTE.\n",
                         GetLastError());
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
  }

  CShutdownSignal::~CShutdownSignal() {
    if (mImpl->mThread.joinable()) {
      SetConsoleCtrlHandler(consoleCtrlHandler, FALSE);
      mImpl->mStopping = true;
      SetEvent(requestEvent());
      mImpl->mThread.join(); // a callback that is still running finishes before main tears FORTE down
    }
  }

  void CShutdownSignal::listen(TCallback paOnShutdownRequest) {
    if (requestEvent() == nullptr) {
      DEVLOG_ERROR("Creating the shutdown event failed: error %lu. Ctrl+C and Ctrl+Break do not stop FORTE.\n",
                   GetLastError());
      return;
    }
    mImpl->mOnShutdownRequest = paOnShutdownRequest;
    mImpl->mThread = std::thread(&SImpl::run, mImpl.get());
    if (SetConsoleCtrlHandler(consoleCtrlHandler, TRUE) == 0) {
      DEVLOG_ERROR("Installing the console control handler failed: error %lu. Ctrl+C and Ctrl+Break do not stop "
                   "FORTE.\n",
                   GetLastError());
    }
  }
} // namespace forte::arch
