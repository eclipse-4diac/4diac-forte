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
 ******************************************************************************/

#include <boost/test/unit_test.hpp>

#include <string>
#include <string_view>

#include "forte/com/factory.h"
#include "com_impl_config.h"
#include "forte/stringid.h"
#include "forte_boost_output_support.h"
#include "socket_test_helpers.h"

using namespace forte::literals;

namespace forte::com::test {
  namespace {
    struct UDPLatestFixture {
        UDPLatestFixture() :
            mServer(createLoopbackDatagramSocket(mAddress)),
            mConfig("127.0.0.1:" + std::to_string(ntohs(mAddress.sin_port))),
            mChannel(ComChannelFactory<ComBuffer>::create("udp_latest"_STRID, mObserver)) {
          BOOST_TEST_REQUIRE(static_cast<bool>(mServer));
          BOOST_TEST_REQUIRE(mChannel);
        }

        ComResult openChannel(const std::size_t paMaxReceiveSize, const std::size_t paMinReceiveSize = 0) {
          const ComResult maxResult = mChannel->setMaxReceiveSize(paMaxReceiveSize);
          if (maxResult != ComResult::Ok) {
            return maxResult;
          }
          const ComResult minResult = mChannel->setMinReceiveSize(paMinReceiveSize);
          if (minResult != ComResult::Ok) {
            return minResult;
          }
          return mChannel->open(mConfig, {});
        }

        bool establishPeer() {
          std::string request{"request"};
          return mChannel->send(ComBuffer(request)) == ComResult::Ok && receiveDatagram(mServer, request, mPeer);
        }

        BufferObserver mObserver;
        sockaddr_in mAddress{};
        sockaddr_in mPeer{};
        Socket mServer;
        std::string mConfig;
        std::unique_ptr<ComChannel<ComBuffer>> mChannel;
    };

    struct UDPListenLatestFixture {
        UDPListenLatestFixture() :
            mReservation(createLoopbackDatagramSocket(mAddress)),
            mConfig("127.0.0.1:" + std::to_string(ntohs(mAddress.sin_port))),
            mChannel(ComChannelFactory<ComBuffer>::create("udp_listen_latest"_STRID, mObserver)) {
          BOOST_TEST_REQUIRE(static_cast<bool>(mReservation));
          BOOST_TEST_REQUIRE(mChannel);
          BOOST_TEST_REQUIRE(mReservation.close() == 0);
        }

        ComResult openChannel(const std::size_t paMaxReceiveSize, const std::size_t paMinReceiveSize = 0) {
          const ComResult maxResult = mChannel->setMaxReceiveSize(paMaxReceiveSize);
          if (maxResult != ComResult::Ok) {
            return maxResult;
          }
          const ComResult minResult = mChannel->setMinReceiveSize(paMinReceiveSize);
          if (minResult != ComResult::Ok) {
            return minResult;
          }
          return mChannel->open(mConfig, {});
        }

        BufferObserver mObserver;
        sockaddr_in mAddress{};
        Socket mReservation;
        std::string mConfig;
        std::unique_ptr<ComChannel<ComBuffer>> mChannel;
    };

    bool udpLatestDrainLimitIsSafe() {
      if (forte::com::impl::cgUdpLatestDrainLimit <= 64) {
        return true;
      }
      BOOST_TEST_MESSAGE(
          "UDP latest bounded-drain tests require cgUdpLatestDrainLimit <= 64; larger bursts may overflow "
          "the socket receive queue");
      return false;
    }
  } // namespace

  BOOST_FIXTURE_TEST_SUITE(UDP_LATEST_CHANNEL, UDPLatestFixture)

  BOOST_AUTO_TEST_CASE(DRAINS_TO_LAST_DATAGRAM_AND_EMPTY_FINAL) {
    BOOST_TEST_REQUIRE(openChannel(32) == ComResult::Ok);
    BOOST_TEST(mChannel->poll() == ComResult::WouldBlock);
    BOOST_TEST_REQUIRE(establishPeer());

    BOOST_TEST_REQUIRE(sendDatagram(mServer, mPeer, "older"));
    BOOST_TEST_REQUIRE(sendDatagram(mServer, mPeer, "newest packet"));
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == "newest packet");
    BOOST_TEST(mChannel->poll() == ComResult::WouldBlock);

    BOOST_TEST_REQUIRE(sendDatagram(mServer, mPeer, "longer previous packet"));
    BOOST_TEST_REQUIRE(sendDatagram(mServer, mPeer, "z"));
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == "z");
    BOOST_TEST(mChannel->poll() == ComResult::WouldBlock);

    BOOST_TEST_REQUIRE(sendDatagram(mServer, mPeer, "not empty"));
    BOOST_TEST_REQUIRE(sendDatagram(mServer, mPeer, std::string_view{}));
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived.empty());
    BOOST_TEST(mChannel->poll() == ComResult::WouldBlock);
    BOOST_TEST(mChannel->close() == ComResult::Ok);
  }

  BOOST_AUTO_TEST_CASE(BOUNDED_DRAIN_LEAVES_REMAINDER_FOR_NEXT_POLL,
                       *boost::unit_test::precondition([](boost::unit_test::test_unit_id) {
                         return udpLatestDrainLimitIsSafe();
                       })) {
    BOOST_TEST_REQUIRE(openChannel(32) == ComResult::Ok);
    BOOST_TEST_REQUIRE(establishPeer());

    for (std::size_t index = 0; index <= forte::com::impl::cgUdpLatestDrainLimit; ++index) {
      BOOST_TEST_REQUIRE(sendDatagram(mServer, mPeer, std::to_string(index)));
    }

    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == std::to_string(forte::com::impl::cgUdpLatestDrainLimit - 1));
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == std::to_string(forte::com::impl::cgUdpLatestDrainLimit));
    BOOST_TEST(mChannel->poll() == ComResult::WouldBlock);
    BOOST_TEST(mChannel->close() == ComResult::Ok);
  }

  BOOST_AUTO_TEST_CASE(DISABLED_RECEIVING_PRESERVES_PENDING_DATAGRAM) {
    BOOST_TEST_REQUIRE(openChannel(0, 1) == ComResult::Ok);
    BOOST_TEST_REQUIRE(establishPeer());
    BOOST_TEST_REQUIRE(sendDatagram(mServer, mPeer, "pending"));
    BOOST_TEST(mChannel->poll() == ComResult::WouldBlock);

    BOOST_TEST_REQUIRE(mChannel->setMaxReceiveSize(32) == ComResult::Ok);
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == "pending");
    BOOST_TEST(mChannel->close() == ComResult::Ok);
  }

  BOOST_AUTO_TEST_CASE(REPLACES_RETAINED_PARTIAL_WITH_NEW_DATAGRAM) {
    mObserver.mReceiveResult = ComResult::More;
    BOOST_TEST_REQUIRE(openChannel(32, 1) == ComResult::Ok);
    BOOST_TEST_REQUIRE(establishPeer());

    BOOST_TEST_REQUIRE(sendDatagram(mServer, mPeer, "partial"));
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == "partial");
    BOOST_TEST(mChannel->poll() == ComResult::WouldBlock);
    BOOST_TEST(mObserver.mReceived == "partial");

    BOOST_TEST_REQUIRE(sendDatagram(mServer, mPeer, "replacement"));
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == "replacement");
    BOOST_TEST(mChannel->close() == ComResult::Ok);
  }

  BOOST_AUTO_TEST_CASE(TRUNCATES_OVERSIZED_FINAL_DATAGRAM) {
    BOOST_TEST_REQUIRE(openChannel(4, 1) == ComResult::Ok);
    BOOST_TEST_REQUIRE(establishPeer());
    BOOST_TEST_REQUIRE(sendDatagram(mServer, mPeer, "old"));
    BOOST_TEST_REQUIRE(sendDatagram(mServer, mPeer, "truncated"));

    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == "trun");
    BOOST_TEST(mChannel->poll() == ComResult::WouldBlock);
    BOOST_TEST(mChannel->close() == ComResult::Ok);
  }

  BOOST_AUTO_TEST_SUITE_END()

  BOOST_FIXTURE_TEST_SUITE(UDP_LISTEN_LATEST_CHANNEL, UDPListenLatestFixture)

  BOOST_AUTO_TEST_CASE(DRAINS_FIRST_PEER_TO_LATEST_DATAGRAM) {
    BOOST_TEST_REQUIRE(openChannel(32, 1) == ComResult::Ok);
    BOOST_TEST(mChannel->poll() == ComResult::WouldBlock);

    const Socket firstClient{::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)};
    BOOST_TEST_REQUIRE(static_cast<bool>(firstClient));
    BOOST_TEST_REQUIRE(firstClient.setNonBlocking() == 0);
    const Socket secondClient{::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)};
    BOOST_TEST_REQUIRE(static_cast<bool>(secondClient));
    BOOST_TEST_REQUIRE(secondClient.setNonBlocking() == 0);

    BOOST_TEST_REQUIRE(sendDatagram(firstClient, mAddress, "first"));
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == "first");

    BOOST_TEST_REQUIRE(sendDatagram(firstClient, mAddress, "latest"));
    BOOST_TEST_REQUIRE(sendDatagram(secondClient, mAddress, "other peer"));
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == "latest");

    std::string response{"reply"};
    BOOST_TEST(mChannel->send(ComBuffer(response)) == ComResult::Ok);
    BOOST_TEST_REQUIRE(receiveDatagram(firstClient, response));
    BOOST_TEST(!waitForSocketEvent(secondClient, SocketReadEvent, Clock::now() + std::chrono::milliseconds(50)));

    BOOST_TEST_REQUIRE(mChannel->setMinReceiveSize(0) == ComResult::Ok);
    BOOST_TEST_REQUIRE(sendDatagram(firstClient, mAddress, "before empty"));
    BOOST_TEST_REQUIRE(sendDatagram(firstClient, mAddress, std::string_view{}));
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived.empty());
    BOOST_TEST(mChannel->poll() == ComResult::WouldBlock);
    BOOST_TEST(mChannel->close() == ComResult::Ok);
  }

  BOOST_AUTO_TEST_CASE(DISCARDS_OTHER_PEERS_DURING_INITIAL_DRAIN) {
    BOOST_TEST_REQUIRE(openChannel(32, 1) == ComResult::Ok);
    const Socket firstClient{::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)};
    BOOST_TEST_REQUIRE(static_cast<bool>(firstClient));
    BOOST_TEST_REQUIRE(firstClient.setNonBlocking() == 0);
    const Socket otherClient{::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)};
    BOOST_TEST_REQUIRE(static_cast<bool>(otherClient));
    BOOST_TEST_REQUIRE(otherClient.setNonBlocking() == 0);

    BOOST_TEST_REQUIRE(sendDatagram(firstClient, mAddress, "first"));
    BOOST_TEST_REQUIRE(sendDatagram(otherClient, mAddress, "other peer"));
    BOOST_TEST_REQUIRE(sendDatagram(firstClient, mAddress, "latest"));
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == "latest");
    BOOST_TEST(mChannel->poll() == ComResult::WouldBlock);

    std::string response{"reply"};
    BOOST_TEST(mChannel->send(ComBuffer(response)) == ComResult::Ok);
    BOOST_TEST_REQUIRE(receiveDatagram(firstClient, response));
    BOOST_TEST(!waitForSocketEvent(otherClient, SocketReadEvent, Clock::now() + std::chrono::milliseconds(50)));
    BOOST_TEST(mChannel->close() == ComResult::Ok);
  }

  BOOST_AUTO_TEST_CASE(FAILS_IF_LAST_DRAINED_DATAGRAM_IS_FROM_OTHER_PEER) {
    BOOST_TEST_REQUIRE(openChannel(32, 1) == ComResult::Ok);
    const Socket firstClient{::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)};
    BOOST_TEST_REQUIRE(static_cast<bool>(firstClient));
    BOOST_TEST_REQUIRE(firstClient.setNonBlocking() == 0);
    const Socket otherClient{::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)};
    BOOST_TEST_REQUIRE(static_cast<bool>(otherClient));
    BOOST_TEST_REQUIRE(otherClient.setNonBlocking() == 0);

    BOOST_TEST_REQUIRE(sendDatagram(firstClient, mAddress, "first"));
    BOOST_TEST_REQUIRE(sendDatagram(otherClient, mAddress, "other peer"));
    BOOST_TEST(mChannel->poll() == ComResult::UnexpectedPeer);
    BOOST_TEST(mObserver.mReceived.empty());

    BOOST_TEST_REQUIRE(sendDatagram(firstClient, mAddress, "recovered"));
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == "recovered");
    BOOST_TEST(mChannel->close() == ComResult::Ok);
  }

  BOOST_AUTO_TEST_CASE(BOUNDED_DRAIN_EXCLUDES_FIRST_DATAGRAM,
                       *boost::unit_test::precondition([](boost::unit_test::test_unit_id) {
                         return udpLatestDrainLimitIsSafe();
                       })) {
    BOOST_TEST_REQUIRE(openChannel(32, 1) == ComResult::Ok);
    const Socket client{::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)};
    BOOST_TEST_REQUIRE(static_cast<bool>(client));
    BOOST_TEST_REQUIRE(client.setNonBlocking() == 0);

    BOOST_TEST_REQUIRE(sendDatagram(client, mAddress, "first"));
    for (std::size_t index = 0; index <= forte::com::impl::cgUdpLatestDrainLimit; ++index) {
      BOOST_TEST_REQUIRE(sendDatagram(client, mAddress, std::to_string(index)));
    }

    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == std::to_string(forte::com::impl::cgUdpLatestDrainLimit - 1));
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == std::to_string(forte::com::impl::cgUdpLatestDrainLimit));
    BOOST_TEST(mChannel->poll() == ComResult::WouldBlock);
    BOOST_TEST(mChannel->close() == ComResult::Ok);
  }

  BOOST_AUTO_TEST_CASE(BOUNDED_DRAIN_COUNTS_DISCARDED_DATAGRAMS,
                       *boost::unit_test::precondition([](boost::unit_test::test_unit_id) {
                         return udpLatestDrainLimitIsSafe();
                       })) {
    BOOST_TEST_REQUIRE(openChannel(32, 1) == ComResult::Ok);
    const Socket firstClient{::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)};
    BOOST_TEST_REQUIRE(static_cast<bool>(firstClient));
    BOOST_TEST_REQUIRE(firstClient.setNonBlocking() == 0);
    const Socket otherClient{::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)};
    BOOST_TEST_REQUIRE(static_cast<bool>(otherClient));
    BOOST_TEST_REQUIRE(otherClient.setNonBlocking() == 0);

    BOOST_TEST_REQUIRE(sendDatagram(firstClient, mAddress, "first"));
    for (std::size_t index = 0; index < forte::com::impl::cgUdpLatestDrainLimit; ++index) {
      BOOST_TEST_REQUIRE(sendDatagram(otherClient, mAddress, "other"));
    }
    BOOST_TEST_REQUIRE(sendDatagram(firstClient, mAddress, "after limit"));

    BOOST_TEST(mChannel->poll() == ComResult::UnexpectedPeer);
    BOOST_TEST(mObserver.mReceived.empty());
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == "after limit");
    BOOST_TEST(mChannel->poll() == ComResult::WouldBlock);
    BOOST_TEST(mChannel->close() == ComResult::Ok);
  }

  BOOST_AUTO_TEST_CASE(DRAINS_FIRST_PEER_BURST_TO_LATEST_DATAGRAM) {
    BOOST_TEST_REQUIRE(openChannel(32, 1) == ComResult::Ok);
    const Socket firstClient{::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)};
    BOOST_TEST_REQUIRE(static_cast<bool>(firstClient));
    BOOST_TEST_REQUIRE(firstClient.setNonBlocking() == 0);

    BOOST_TEST_REQUIRE(sendDatagram(firstClient, mAddress, "older"));
    BOOST_TEST_REQUIRE(sendDatagram(firstClient, mAddress, "latest"));
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == "latest");
    BOOST_TEST(mChannel->poll() == ComResult::WouldBlock);

    std::string response{"reply"};
    BOOST_TEST(mChannel->send(ComBuffer(response)) == ComResult::Ok);
    BOOST_TEST_REQUIRE(receiveDatagram(firstClient, response));
    BOOST_TEST(mChannel->close() == ComResult::Ok);
  }

  BOOST_AUTO_TEST_CASE(TRUNCATES_OVERSIZED_FIRST_DATAGRAM) {
    BOOST_TEST_REQUIRE(openChannel(4, 1) == ComResult::Ok);
    const Socket client{::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)};
    BOOST_TEST_REQUIRE(static_cast<bool>(client));
    BOOST_TEST_REQUIRE(client.setNonBlocking() == 0);

    BOOST_TEST_REQUIRE(sendDatagram(client, mAddress, "truncated"));
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == "trun");
    BOOST_TEST(mChannel->close() == ComResult::Ok);
  }

  BOOST_AUTO_TEST_CASE(TRUNCATES_OVERSIZED_SUBSEQUENT_DATAGRAM) {
    BOOST_TEST_REQUIRE(openChannel(4, 1) == ComResult::Ok);
    const Socket client{::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)};
    BOOST_TEST_REQUIRE(static_cast<bool>(client));
    BOOST_TEST_REQUIRE(client.setNonBlocking() == 0);

    BOOST_TEST_REQUIRE(sendDatagram(client, mAddress, "first"));
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == "firs");

    BOOST_TEST_REQUIRE(sendDatagram(client, mAddress, "old"));
    BOOST_TEST_REQUIRE(sendDatagram(client, mAddress, "truncated"));
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == "trun");
    BOOST_TEST(mChannel->poll() == ComResult::WouldBlock);
    BOOST_TEST(mChannel->close() == ComResult::Ok);
  }

  BOOST_AUTO_TEST_CASE(RECEIVES_FIRST_EMPTY_DATAGRAM) {
    BOOST_TEST_REQUIRE(openChannel(32) == ComResult::Ok);
    const Socket client{::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)};
    BOOST_TEST_REQUIRE(static_cast<bool>(client));
    BOOST_TEST_REQUIRE(client.setNonBlocking() == 0);

    BOOST_TEST_REQUIRE(sendDatagram(client, mAddress, std::string_view{}));
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived.empty());
    BOOST_TEST(mChannel->poll() == ComResult::WouldBlock);
    BOOST_TEST(mChannel->close() == ComResult::Ok);
  }

  BOOST_AUTO_TEST_CASE(DISABLED_RECEIVING_IDENTIFIES_PEER_AND_PRESERVES_PACKET) {
    BOOST_TEST_REQUIRE(openChannel(0, 1) == ComResult::Ok);
    const Socket client{::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)};
    BOOST_TEST_REQUIRE(static_cast<bool>(client));
    BOOST_TEST_REQUIRE(client.setNonBlocking() == 0);
    BOOST_TEST_REQUIRE(sendDatagram(client, mAddress, "pending"));
    BOOST_TEST(mChannel->poll() == ComResult::WouldBlock);

    std::string response{"reply"};
    BOOST_TEST(mChannel->send(ComBuffer(response)) == ComResult::Ok);
    BOOST_TEST_REQUIRE(receiveDatagram(client, response));

    BOOST_TEST_REQUIRE(mChannel->setMaxReceiveSize(32) == ComResult::Ok);
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == "pending");
    BOOST_TEST(mChannel->close() == ComResult::Ok);
  }

  BOOST_AUTO_TEST_CASE(CLOSE_REOPEN_ACCEPTS_NEW_PEER) {
    BOOST_TEST_REQUIRE(openChannel(32, 1) == ComResult::Ok);
    const Socket firstClient{::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)};
    BOOST_TEST_REQUIRE(static_cast<bool>(firstClient));
    BOOST_TEST_REQUIRE(firstClient.setNonBlocking() == 0);
    BOOST_TEST_REQUIRE(sendDatagram(firstClient, mAddress, "first"));
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == "first");
    BOOST_TEST(mChannel->close() == ComResult::Ok);

    BOOST_TEST_REQUIRE(mChannel->open(mConfig, {}) == ComResult::Ok);
    const Socket secondClient{::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)};
    BOOST_TEST_REQUIRE(static_cast<bool>(secondClient));
    BOOST_TEST_REQUIRE(secondClient.setNonBlocking() == 0);
    BOOST_TEST_REQUIRE(sendDatagram(secondClient, mAddress, "second"));
    BOOST_TEST(mChannel->poll() == ComResult::Async);
    BOOST_TEST(mObserver.mReceived == "second");

    std::string response{"reopened"};
    BOOST_TEST(mChannel->send(ComBuffer(response)) == ComResult::Ok);
    BOOST_TEST_REQUIRE(receiveDatagram(secondClient, response));
    BOOST_TEST(mChannel->close() == ComResult::Ok);
  }

  BOOST_AUTO_TEST_SUITE_END()
} // namespace forte::com::test
