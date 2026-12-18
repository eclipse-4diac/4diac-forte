// Copyright (c) 2026 KT Elektronik GmbH
// SPDX-License-Identifier: EPL-2.0
#pragma once
#include <cstdint>
namespace forte::wdt {
  int registerChannel(uint32_t paTimeoutMs);
  bool feedChannel(int paChannelId);
  void unregisterChannel(int paChannelId);
  void setDevMode(bool paDevMode);
  bool isDevMode();
  void setSwapTimeout(uint32_t paTimeoutMs);
  uint32_t getSwapTimeout();
} // namespace forte::wdt
