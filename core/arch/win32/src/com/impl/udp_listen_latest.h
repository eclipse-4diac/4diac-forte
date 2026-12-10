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

#pragma once

#include "udp_listen.h"

namespace forte::com::impl {

  class UDPListenLatestChannel : public UDPListenChannel {
    public:
      explicit UDPListenLatestChannel(ComObserver<ComBuffer> &paObserver) : UDPListenChannel(paObserver) {
      }

      [[nodiscard]] bool supports(std::span<const ComChannelDescriptor> paDescriptors) const override;

    protected:
      ComResultValue<std::size_t> recv() override;
  };

} // namespace forte::com::impl
