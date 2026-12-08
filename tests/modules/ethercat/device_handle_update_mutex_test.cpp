/*******************************************************************************
 * Copyright (c) 2026 MSR Software GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0 AND CC0-1.0
 *
 * AI Disclosure: This file was largely generated with Anthropic Claude and Cursor.
 * The AI-generated portions are made available under CC0-1.0.
 *
 * Contributors:
 *   Tim Grocki - initial tests
 *******************************************************************************/

#include <boost/test/unit_test.hpp>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <future>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "forte/datatypes/forte_dword.h"
#include "forte/datatypes/forte_word.h"
#include "forte/io/mapper/io_mapper.h"
#include "forte/io/mapper/io_observer.h"

#include "../../../modules/ethercat/device/ec_device.h"
#include "../../../modules/ethercat/device/handle.h"

namespace forte::eclipse4diac::io::ethercat {

  namespace {

    class TestDeviceHandler final : public ECDeviceHandler {
      public:
        TestDeviceHandler() : ECDeviceHandler(nullptr, ECBusDeviceHandler::ECDevice, 0) {
        }
    };

    uint16_t readDomainWord(const uint8_t *paDomain) {
      return static_cast<uint16_t>(static_cast<uint16_t>(paDomain[0]) | (static_cast<uint16_t>(paDomain[1]) << 8));
    }

    uint32_t readDomainDWord(const uint8_t *paDomain) {
      return static_cast<uint32_t>(paDomain[0]) | (static_cast<uint32_t>(paDomain[1]) << 8) |
             (static_cast<uint32_t>(paDomain[2]) << 16) | (static_cast<uint32_t>(paDomain[3]) << 24);
    }

    // Reads the handle's value from inside onChange. Returns false so no indication
    // event is fired: the test handle has no controller.
    class ReentrantGetObserver final : public forte::io::IOObserver {
      public:
        bool onChange() override {
          CIEC_WORD value;
          getHandle()->get(value);
          mLastValue = static_cast<TForteWord>(value);
          ++mChangeCount;
          return false;
        }

        CIEC_ANY::EDataTypeID getIOObserverDataType() override {
          return CIEC_ANY::e_WORD;
        }

        forte::io::IOMapper::Direction getDirection() override {
          return forte::io::IOMapper::In;
        }

        TForteWord mLastValue = 0;
        unsigned int mChangeCount = 0;
    };

    struct ReentrantSetup {
        TestDeviceHandler mDevice;
        ReentrantGetObserver mObserver;
        std::vector<uint8_t> mDomain{0x34, 0x12};
    };

  } // namespace

  BOOST_AUTO_TEST_SUITE(ECDeviceHandleUpdateMutex_Tests)

  BOOST_AUTO_TEST_CASE(setGetRoundTripWord) {
    TestDeviceHandler device;
    device.initBuffer(2, 0);

    auto handleOwned =
        std::make_unique<ECDeviceHandle>(nullptr, forte::io::IOMapper::Out, CIEC_ANY::e_WORD, 0, "out0", device);
    ECDeviceHandle *handle = handleOwned.get();
    device.addHandle(std::move(handleOwned));

    CIEC_WORD written(0xA55A);
    handle->set(written);

    CIEC_WORD readBack;
    handle->get(readBack);
    BOOST_TEST(static_cast<TForteWord>(readBack) == static_cast<TForteWord>(0xA55A));

    std::vector<uint8_t> domain(2, 0);
    device.update(domain.data());
    BOOST_TEST(readDomainWord(domain.data()) == static_cast<uint16_t>(0xA55A));
  }

  BOOST_AUTO_TEST_CASE(concurrentSetAndUpdateDoesNotTearWord) {
    TestDeviceHandler device;
    device.initBuffer(2, 0);

    auto handleOwned =
        std::make_unique<ECDeviceHandle>(nullptr, forte::io::IOMapper::Out, CIEC_ANY::e_WORD, 0, "out0", device);
    ECDeviceHandle *handle = handleOwned.get();
    device.addHandle(std::move(handleOwned));

    std::atomic<bool> run{true};
    std::atomic<uint64_t> tornCount{0};
    std::atomic<uint64_t> sampleCount{0};

    std::thread writer([&]() {
      CIEC_WORD low(0x0000);
      CIEC_WORD high(0xFFFF);
      bool toggle = false;
      while (run.load(std::memory_order_relaxed)) {
        handle->set(toggle ? high : low);
        toggle = !toggle;
      }
    });

    std::thread bus([&]() {
      std::vector<uint8_t> domain(2, 0);
      while (run.load(std::memory_order_relaxed)) {
        device.update(domain.data());
        const uint16_t value = readDomainWord(domain.data());
        sampleCount.fetch_add(1, std::memory_order_relaxed);
        if (value != 0x0000 && value != 0xFFFF) {
          tornCount.fetch_add(1, std::memory_order_relaxed);
        }
      }
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    run.store(false, std::memory_order_relaxed);
    writer.join();
    bus.join();

    BOOST_TEST(sampleCount.load() > 0);
    BOOST_TEST(tornCount.load() == static_cast<uint64_t>(0));
  }

  BOOST_AUTO_TEST_CASE(concurrentSetAndUpdateDoesNotTearDWord) {
    TestDeviceHandler device;
    device.initBuffer(4, 0);

    auto handleOwned =
        std::make_unique<ECDeviceHandle>(nullptr, forte::io::IOMapper::Out, CIEC_ANY::e_DWORD, 0, "out0", device);
    ECDeviceHandle *handle = handleOwned.get();
    device.addHandle(std::move(handleOwned));

    std::atomic<bool> run{true};
    std::atomic<uint64_t> tornCount{0};
    std::atomic<uint64_t> sampleCount{0};

    std::thread writer([&]() {
      CIEC_DWORD low(0x00000000);
      CIEC_DWORD high(0xFFFFFFFF);
      bool toggle = false;
      while (run.load(std::memory_order_relaxed)) {
        handle->set(toggle ? high : low);
        toggle = !toggle;
      }
    });

    std::thread bus([&]() {
      std::vector<uint8_t> domain(4, 0);
      while (run.load(std::memory_order_relaxed)) {
        device.update(domain.data());
        const uint32_t value = readDomainDWord(domain.data());
        sampleCount.fetch_add(1, std::memory_order_relaxed);
        if (value != 0x00000000U && value != 0xFFFFFFFFU) {
          tornCount.fetch_add(1, std::memory_order_relaxed);
        }
      }
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    run.store(false, std::memory_order_relaxed);
    writer.join();
    bus.join();

    BOOST_TEST(sampleCount.load() > 0);
    BOOST_TEST(tornCount.load() == static_cast<uint64_t>(0));
  }

  BOOST_AUTO_TEST_CASE(inputSyncAndGetRoundTrip) {
    TestDeviceHandler device;
    device.initBuffer(0, 2);

    auto handleOwned =
        std::make_unique<ECDeviceHandle>(nullptr, forte::io::IOMapper::In, CIEC_ANY::e_WORD, 0, "in0", device);
    ECDeviceHandle *handle = handleOwned.get();
    device.addHandle(std::move(handleOwned));

    std::vector<uint8_t> domain = {0x34, 0x12};
    device.update(domain.data());

    CIEC_WORD readBack;
    handle->get(readBack);
    BOOST_TEST(static_cast<TForteWord>(readBack) == static_cast<TForteWord>(0x1234));
  }

  BOOST_AUTO_TEST_CASE(observerGetInOnChangeDoesNotDeadlock) {
    const std::string id("ecUpdateMutexReentrantIn");
    auto setup = std::make_unique<ReentrantSetup>();
    setup->mDevice.initBuffer(0, 2);

    auto handleOwned =
        std::make_unique<ECDeviceHandle>(nullptr, forte::io::IOMapper::In, CIEC_ANY::e_WORD, 0, id, setup->mDevice);
    forte::io::IOMapper &mapper = forte::io::IOMapper::getInstance();
    BOOST_TEST_REQUIRE(mapper.registerHandle(id, *handleOwned));
    setup->mDevice.addHandle(std::move(handleOwned));
    BOOST_TEST_REQUIRE(mapper.registerObserver(id, &setup->mObserver));

    ReentrantSetup *const shared = setup.get();
    std::packaged_task<void()> cycle([shared]() { shared->mDevice.update(shared->mDomain.data()); });
    std::future<void> done = cycle.get_future();
    std::thread bus(std::move(cycle));

    if (done.wait_for(std::chrono::seconds(2)) != std::future_status::ready) {
      // The bus thread is stuck holding the locks: leave it and its data behind so
      // the failure is reported instead of hanging or crashing the test run.
      bus.detach();
      static_cast<void>(setup.release());
      BOOST_FAIL("update() deadlocked when onChange called get()");
    }
    bus.join();

    BOOST_TEST(setup->mObserver.mChangeCount == 1U);
    BOOST_TEST(setup->mObserver.mLastValue == static_cast<TForteWord>(0x1234));
  }

  BOOST_AUTO_TEST_SUITE_END()

} // namespace forte::eclipse4diac::io::ethercat
