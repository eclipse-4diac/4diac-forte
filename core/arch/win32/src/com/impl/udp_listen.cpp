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

#include "udp_listen.h"
#include "net.h"

#include "forte/stringid.h"
#include "forte/com/factory.h"

#include <ws2tcpip.h>

using namespace forte::literals;

namespace forte::com::impl {
  namespace {
    [[maybe_unused]] ComChannelFactory<ComBuffer>::EntryImpl<UDPListenChannel> entry("udp_listen"_STRID);
  }

  bool UDPListenChannel::supports(const std::span<const ComChannelDescriptor> paDescriptors) const {
    return supportsChannel("udp_listen"_STRID, paDescriptors);
  }

  ComResultValue<Socket> UDPListenChannel::socket(const std::string_view paConfigString) {
    ADDRINFOA hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_protocol = IPPROTO_UDP;
    hints.ai_flags = AI_PASSIVE;
    return net::open(paConfigString, hints);
  }

  ComResult UDPListenChannel::close() {
    const ComResult result = SocketChannel::close();
    mConnected = false;
    mPeerAddress = {};
    return result;
  }

  ComResultValue<std::size_t> UDPListenChannel::recv() {
    char byte;
    WSABUF buffer;
    DWORD flags = 0;
    DWORD bytesReceived = 0;
    sockaddr_storage remoteAddr{};
    int remoteAddrLen = static_cast<int>(sizeof(remoteAddr));
    const bool bufferFull = getBuffer().size() >= getMaxReceiveSize();
    if (bufferFull) {
      buffer.len = 1;
      buffer.buf = &byte;
      flags = MSG_PEEK;
    } else {
      buffer.len = static_cast<ULONG>(getMaxReceiveSize() - getBuffer().size());
      buffer.buf = reinterpret_cast<CHAR *>(getBuffer().data() + getBuffer().size());
    }
    if (WSARecvFrom(getSocket().get(), &buffer, 1, &bytesReceived, &flags, reinterpret_cast<sockaddr *>(&remoteAddr),
                    &remoteAddrLen, nullptr, nullptr)) {
      if (const int error = WSAGetLastError(); error != WSAEMSGSIZE) {
        return {.mResult = net::mapSocketError(error, ComResult::RecvFailed)};
      }
      bytesReceived = buffer.len; // truncated message; use full buffer len
    }
    if (!mConnected) {
      if (WSAConnect(getSocket().get(), reinterpret_cast<sockaddr *>(&remoteAddr), remoteAddrLen, nullptr, nullptr,
                     nullptr, nullptr)) {
        return {.mResult = net::mapSocketError(WSAGetLastError(), ComResult::RecvFailed)};
      }
      mConnected = true;
      mPeerAddress = remoteAddr;
    } else if (!net::sameAddress(remoteAddr, mPeerAddress)) {
      if (bufferFull) { // consume peeked datagram from unexpected peer
        flags = 0;
        if (WSARecvFrom(getSocket().get(), &buffer, 1, &bytesReceived, &flags, nullptr, nullptr, nullptr, nullptr)) {
          if (const int error = WSAGetLastError(); error != WSAEMSGSIZE) {
            return {.mResult = net::mapSocketError(error, ComResult::RecvFailed)};
          }
        }
      }
      return {.mResult = ComResult::UnexpectedPeer};
    }
    if (bufferFull) {
      return {.mResult = ComResult::WouldBlock};
    }
    return {.mValue = static_cast<std::size_t>(bytesReceived)};
  }
} // namespace forte::com::impl
