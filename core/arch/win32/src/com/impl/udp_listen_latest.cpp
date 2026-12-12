/*******************************************************************************
 * Copyright (c) 2026 Martin Erich Jobst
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

#include "udp_listen_latest.h"
#include "net.h"

#include "forte/stringid.h"
#include "forte/com/factory.h"
#include "com_impl_config.h"

using namespace forte::literals;

namespace forte::com::impl {
  namespace {
    [[maybe_unused]] ComChannelFactory<ComBuffer>::EntryImpl<UDPListenLatestChannel> entry("udp_listen_latest"_STRID);
  }

  bool UDPListenLatestChannel::supports(const std::span<const ComChannelDescriptor> paDescriptors) const {
    return supportsChannel("udp_listen_latest"_STRID, paDescriptors);
  }

  ComResultValue<std::size_t> UDPListenLatestChannel::recv() {
    if (getMaxReceiveSize() == 0) {
      return UDPListenChannel::recv();
    }

    getBuffer().resize(0);
    ComResultValue<std::size_t> firstResult{.mResult = ComResult::WouldBlock};
    if (!mConnected) {
      firstResult = UDPListenChannel::recv();
      if (!firstResult) {
        return firstResult;
      }
    }

    const auto latestResult =
        net::drainLatest(getSocket(), getBuffer().data(), getMaxReceiveSize(), cgUdpLatestDrainLimit, mPeerAddress);
    if (latestResult.mResult == ComResult::WouldBlock) {
      return firstResult;
    }
    return latestResult;
  }
} // namespace forte::com::impl
