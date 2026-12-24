/*******************************************************************************
 * Copyright (c) 2025 Martin Erich Jobst
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *    Martin Erich Jobst - initial implementation
 *******************************************************************************/

#include "forte/stringid.h"

#include <algorithm>
#include <deque>
#include <string>
#include <vector>

#include "forte/arch/forte_sync.h"
#include "forte/util/criticalregion.h"

namespace forte {
  namespace {
    arch::CSyncObject &internMutex() {
      static arch::CSyncObject internMutex;
      return internMutex;
    }

    std::vector<std::string_view> &internTable() {
      static std::vector<std::string_view> internTable;
      return internTable;
    }

    std::deque<std::string> &runtimeDeque() {
      static std::deque<std::string> runtimeDeque;
      return runtimeDeque;
    }
  } // namespace

  std::string_view StringId::intern(const std::string_view paString) {
    util::CCriticalRegion lock(internMutex());
    auto &table = internTable();
    const auto it = std::lower_bound(table.begin(), table.end(), paString);
    if (it != table.end() && *it == paString) {
      return *it;
    }
    return *table.insert(it, paString);
  }

  StringId StringId::lookup(std::string_view paString) {
    util::CCriticalRegion lock(internMutex());
    const auto &table = internTable();
    const auto it = std::lower_bound(table.begin(), table.end(), paString);
    if (it == table.end() || *it != paString) {
      return {};
    }
    return StringId(*it);
  }

  StringId StringId::insert(const std::string_view paString) {
    util::CCriticalRegion lock(internMutex());
    auto &table = internTable();
    auto it = std::lower_bound(table.begin(), table.end(), paString);
    if (it == table.end() || *it != paString) {
      it = table.insert(it, runtimeDeque().emplace_back(paString));
    }
    return StringId(*it);
  }
} // namespace forte
