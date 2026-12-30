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

#pragma once

#include <memory>

namespace forte::arch {

  /*!\brief Turns the operating system's requests to end FORTE into calls of a shutdown callback
   *
   * Shutting FORTE down locks mutexes and waits for threads, which is not allowed in a signal handler. Each
   * architecture therefore delivers the requests so that the callback runs in an ordinary thread context:
   *  - POSIX: SIGINT, SIGTERM and SIGHUP are blocked and received with sigwait() by a thread of their own.
   *  - Win32: Ctrl+C and Ctrl+Break on the console, through a console control handler, by a worker thread.
   *  - FreeRTOS: nothing, the application stops FORTE itself.
   *
   * An architecture whose executable uses the common main has to provide an implementation.
   *
   * Construct it at the start of main, before any thread is started: on POSIX only threads created afterwards
   * inherit the blocked signals. Only one instance may exist at a time.
   */
  class CShutdownSignal {
    public:
      using TCallback = void (*)();

      CShutdownSignal();
      ~CShutdownSignal();

      CShutdownSignal(const CShutdownSignal &) = delete;
      CShutdownSignal &operator=(const CShutdownSignal &) = delete;

      /*!\brief Start calling paOnShutdownRequest for each shutdown request received from now on
       *
       * On POSIX a signal that arrived since construction is handled right away.
       */
      void listen(TCallback paOnShutdownRequest);

    private:
      //! architecture-specific state, defined in the architecture's forte_architecture_shutdown_signal.cpp
      struct SImpl;
      std::unique_ptr<SImpl> mImpl;
  };

} // namespace forte::arch
