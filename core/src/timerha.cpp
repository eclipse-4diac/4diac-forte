/*******************************************************************************
 * Copyright (c) 2005, 2024 ACIN, Profactor GmbH, fortiss GmbH,
 *                          Johannes Kepler University Linz,
 *                          OFFIS e.V.
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Alois Zoitl, Rene Smodic, Thomas Strasser, Ingo Hegny
 *      - initial API and implementation and/or initial documentation
 *   Alois Zoitl - worked on reducing the jitter and overhead of timer handler
 *                 Bug #568902
 *******************************************************************************/
#include "forte/timerha.h"
#include "forte/datatypes/forte_any_duration.h"
#include "forte/devexec.h"
#include "forte/esfb.h"
#include "forte/util/criticalregion.h"
#include <algorithm>
#include <functional>

namespace forte {
  CTimerHandler::CTimerHandler(CDeviceExecution &paDeviceExecution) :
      CExternalEventHandler(paDeviceExecution),
      mForteTime(0) {
  }

  CTimerHandler::~CTimerHandler() = default;

  void CTimerHandler::registerOneShotTimedFB(CEventSourceFB *const paTimedFB, const CIEC_TIME &paTimeInterval) {
    TForteUInt32 interval = convertIntervalToTimerHandlerUnits(paTimeInterval);
    addToAddFBList(STimedFBListEntry(paTimedFB, mForteTime + interval, scmOneShotIndicator));
  }

  void CTimerHandler::registerPeriodicTimedFB(CEventSourceFB *const paTimedFB, const CIEC_TIME &paTimeInterval) {
    TForteUInt32 interval = convertIntervalToTimerHandlerUnits(paTimeInterval);
    addToAddFBList(STimedFBListEntry(paTimedFB, mForteTime + interval, interval));
  }

  TForteUInt32 CTimerHandler::convertIntervalToTimerHandlerUnits(const CIEC_TIME &paTimeInterval) {
    CIEC_TIME::TValueType interval = static_cast<CIEC_TIME::TValueType>(paTimeInterval) / scmTimeToTimerUnit;
    return interval > 0 ? static_cast<TForteUInt32>(interval) : 1U;
  }

  void CTimerHandler::addToAddFBList(const STimedFBListEntry &paTimerListEntry) {
    util::CCriticalRegion criticalRegion(mAddListSync);
    mAddFBList.push_back(paTimerListEntry);
  }

  void CTimerHandler::addTimedFBEntry(const STimedFBListEntry &paTimerListEntry) {
    auto it = std::upper_bound(mTimedFBList.begin(), mTimedFBList.end(), paTimerListEntry);
    mTimedFBList.insert(it, paTimerListEntry);
  }

  void CTimerHandler::unregisterTimedFB(CEventSourceFB *paTimedFB) {
    {
      // Registrations which have not been processed yet would be added after the removal list has been processed.
      // Drop them now, registrations made after this call are kept.
      util::CCriticalRegion criticalRegion(mAddListSync);
      std::erase_if(mAddFBList, [paTimedFB](const STimedFBListEntry &entry) { return entry.mTimedFB == paTimedFB; });
    }
    util::CCriticalRegion criticalRegion(mRemoveListSync);
    mRemoveFBList.push_back(paTimedFB);
  }

  void CTimerHandler::removeTimedFB(CEventSourceFB *paTimedFB) {
    auto it = std::remove_if(mTimedFBList.begin(), mTimedFBList.end(),
                             [&paTimedFB](const STimedFBListEntry &entry) { return entry.mTimedFB == paTimedFB; });
    mTimedFBList.erase(it, mTimedFBList.end());
  }

  void CTimerHandler::nextTick() {
    ++mForteTime;

    if (!mRemoveFBList.empty()) {
      processRemoveList();
    }

    processTimedFBList();

    if (!mAddFBList.empty()) {
      processAddList();
    }
  }

  void CTimerHandler::processTimedFBList() {
    auto last = std::upper_bound(mTimedFBList.begin(), mTimedFBList.end(), mForteTime);
    std::vector<STimedFBListEntry> triggered(mTimedFBList.begin(), last);
    mTimedFBList.erase(mTimedFBList.begin(), last);
    for (auto &fb : triggered) {
      triggerTimedFB(fb);
    }
  }

  void CTimerHandler::triggerTimedFB(STimedFBListEntry paTimerListEntry) {
    mDeviceExecution.startNewEventChain(paTimerListEntry.mTimedFB);
    if (paTimerListEntry.mInterval != scmOneShotIndicator) {
      paTimerListEntry.mTimeOut = mForteTime + paTimerListEntry.mInterval; // the next activation time of this FB
      addTimedFBEntry(paTimerListEntry); // re-register the timed FB
    }
  }

  void CTimerHandler::processAddList() {
    util::CCriticalRegion criticalRegion(mAddListSync);
    for (auto entry : mAddFBList) {
      if (entry.mTimeOut <= mForteTime) {
        triggerTimedFB(entry);
      } else {
        addTimedFBEntry(entry);
      }
    }
    mAddFBList.clear();
  }

  void CTimerHandler::processRemoveList() {
    util::CCriticalRegion criticalRegion(mRemoveListSync);
    std::for_each(mRemoveFBList.begin(), mRemoveFBList.end(), [this](CEventSourceFB *event) { removeTimedFB(event); });
    mRemoveFBList.clear();
  }
} // namespace forte
