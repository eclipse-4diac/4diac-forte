/*******************************************************************************
 * Copyright (c) 2026 MSR Software GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0 AND CC0-1.0
 *
 * AI Disclosure: This file was largely generated with Anthropic Claude.
 * The AI-generated portions are made available under CC0-1.0.
 *
 * Contributors:
 *   Moritz Pflaum - initial API and implementation and/or initial documentation
 *******************************************************************************/

#include <boost/test/unit_test.hpp>

#include <atomic>
#include <memory>
#include <thread>
#include <vector>

#include "forte/io/configFB/io_master_multi.h"
#include "../fbtests/fbtesterglobalfixture.h"

namespace forte::test {
  namespace {
    const SFBInterfaceSpec cTestInterfaceSpec = {};

    class CTestMultiMaster : public io::IOConfigFBMultiMaster {
      public:
        explicit CTestMultiMaster(CFBContainer &paContainer) :
            IOConfigFBMultiMaster(paContainer, cTestInterfaceSpec, {}) {
        }

        StringId getFBTypeId() const override {
          return {};
        }

        CIEC_ANY *getDI(TPortId) override {
          return nullptr;
        }

        CIEC_ANY *getDO(TPortId) override {
          return nullptr;
        }

        CEventConnection *getEOConUnchecked(TPortId) override {
          return nullptr;
        }

        CDataConnection **getDIConUnchecked(TPortId) override {
          return nullptr;
        }

        CDataConnection *getDOConUnchecked(TPortId) override {
          return nullptr;
        }

        void readInputData(TEventID) override {
        }

        void writeOutputData(TEventID) override {
        }

        void setInitialValues() override {
        }

      protected:
        io::IODeviceController *createDeviceController(CDeviceExecution &) override {
          return nullptr;
        }

        void setConfig() override {
        }
    };

    // the id is private; the masters get consecutive ids starting at 0
    TForteUInt16 findId(const io::IOConfigFBMultiMaster *paMaster) {
      for (TForteUInt16 id = 0; id < 0xFFFF; ++id) {
        if (io::IOConfigFBMultiMaster::getMasterById(id) == paMaster) {
          return id;
        }
      }
      return 0xFFFF;
    }
  } // namespace

  BOOST_AUTO_TEST_SUITE(IO_CONFIG_FB_MULTI_MASTER)

  BOOST_AUTO_TEST_CASE(DELETED_MASTER_LEAVES_THE_LIST) {
    auto first = std::make_unique<CTestMultiMaster>(CFBTestDataGlobalFixture::getResource());
    auto second = std::make_unique<CTestMultiMaster>(CFBTestDataGlobalFixture::getResource());
    const TForteUInt16 firstId = findId(first.get());
    const TForteUInt16 secondId = findId(second.get());
    BOOST_REQUIRE(firstId != 0xFFFF);
    BOOST_REQUIRE(secondId != 0xFFFF);

    first.reset();
    BOOST_TEST(nullptr == io::IOConfigFBMultiMaster::getMasterById(firstId));
    BOOST_TEST(second.get() == io::IOConfigFBMultiMaster::getMasterById(secondId));
  }

  // getMasterById() runs on another thread while masters are created and destroyed. Without the
  // list lock this fails under the sanitizers of the test build (reallocation in push_back,
  // erase of destroyed masters). Ids are process-wide, so the lookup covers more than this test's.
  BOOST_AUTO_TEST_CASE(CONCURRENT_LOOKUP_WHILE_CREATING_AND_DESTROYING) {
    constexpr unsigned masterCount = 64;
    std::atomic<bool> running{false};
    std::atomic<bool> stop{false};
    std::thread lookupThread([&running, &stop] {
      running.store(true);
      while (!stop.load()) {
        for (TForteUInt16 id = 0; id < 0x400; ++id) {
          (void) io::IOConfigFBMultiMaster::getMasterById(id);
        }
      }
    });
    while (!running.load()) {
      std::this_thread::yield();
    }

    std::vector<std::unique_ptr<CTestMultiMaster>> masters;
    for (unsigned i = 0; i < masterCount; ++i) {
      masters.push_back(std::make_unique<CTestMultiMaster>(CFBTestDataGlobalFixture::getResource()));
    }
    const TForteUInt16 firstId = findId(masters.front().get());
    masters.clear();
    stop.store(true);
    lookupThread.join();

    BOOST_REQUIRE(firstId != 0xFFFF);
    for (unsigned i = 0; i < masterCount; ++i) {
      BOOST_TEST(nullptr == io::IOConfigFBMultiMaster::getMasterById(static_cast<TForteUInt16>(firstId + i)));
    }
  }

  BOOST_AUTO_TEST_SUITE_END()

} // namespace forte::test
