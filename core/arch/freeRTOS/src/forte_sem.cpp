/************************************************************************************
 * Copyright (c) 2016 fortiss GmbH
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 * Milan Vathoopan, Guru Chandrasekhara - initial API and implementation and/or initial documentation
 * Thomas Oellinger - tolerate a semaphore that could not be created, wait at least one tick
 ************************************************************************************/

#include "forte/arch/forte_sem.h"
#include "forte/util/devlog.h"
#include <freertos/task.h>
#include <errno.h>
#include <string.h>

namespace forte {
  namespace arch {

    CFreeRTOSSemaphore::CFreeRTOSSemaphore(unsigned int paInitialValue) {
      mSemaphore = xSemaphoreCreateBinary();
      while (mSemaphore != nullptr && paInitialValue--) {
        xSemaphoreGive(mSemaphore);
      }
    }

    // xSemaphoreCreateBinary() returns nullptr when it cannot allocate the semaphore. Such a semaphore can
    // never be signalled: giving or deleting it must be skipped, and a timed wait on it can only time out.
    CFreeRTOSSemaphore::~CFreeRTOSSemaphore() {
      if (mSemaphore != nullptr) {
        vSemaphoreDelete(mSemaphore);
      }
    }

    void CFreeRTOSSemaphore::inc() {
      if (mSemaphore != nullptr) {
        xSemaphoreGive(mSemaphore);
      }
    }

    void CFreeRTOSSemaphore::waitIndefinitely() {
      if (mSemaphore != nullptr) {
        xSemaphoreTake(mSemaphore, portMAX_DELAY);
        return;
      }
      // nothing can signal this semaphore: sleep one tick instead of returning at once, so a caller waiting in a
      // loop yields and can still notice that it should stop. Blocking for good would keep its thread from ending.
      vTaskDelay(1);
    }

    bool CFreeRTOSSemaphore::timedWait(const TForteUInt64 paRelativeTimeout) {
      TickType_t ticks = pdMS_TO_TICKS(paRelativeTimeout / 1000000);
      if (ticks == 0 && paRelativeTimeout > 0) {
        // a timeout below one tick would not block at all, and a caller polling in a loop
        // would then keep a lower-priority task from running. The wait is therefore at least one
        // tick: 10 ms at configTICK_RATE_HZ = 100 (CONFIG_FREERTOS_HZ in ESP-IDF). Applications
        // that need shorter waits have to raise the tick rate.
        ticks = 1;
      }
      if (mSemaphore != nullptr) {
        return xSemaphoreTake(mSemaphore, ticks);
      }
      // nothing can signal this semaphore, so the wait can only time out
      vTaskDelay(ticks);
      return false;
    }

    bool CFreeRTOSSemaphore::tryNoWait() {
      if (mSemaphore != nullptr) {
        return xSemaphoreTake(mSemaphore, 0);
      }
      return false;
    }
  } /* namespace arch */
} /* namespace forte */
