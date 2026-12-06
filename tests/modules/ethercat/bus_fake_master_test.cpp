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
 *   Tim Grocki - added tests for the bus handler on the IgH fake master
 *******************************************************************************/

// These tests need FORTE_ETHERCAT_LIBRARY=fakeethercat. The IgH fake library needs no hardware and no peer process.
// It writes its files below $FAKE_EC_HOMEDIR, so each test uses its own temporary directory.
// The fake must come from IgH stable-1.7 or later: in 1.6.x, ecrt_slave_config_reg_pdo_entry_pos() always fails.

#include <boost/test/unit_test.hpp>

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <thread>

#include "forte/util/criticalregion.h"

#include "../../../modules/ethercat/device/ec_device.h"
#include "../../../modules/ethercat/device/model/ec_model.h"
#include "../../../modules/ethercat/handler/bus.h"
#include "../../../modules/ethercat/utils/esi_catalog.h"
#include "../../../modules/ethercat/utils/esi_io_configurator.h"
#include "../../core/fbtests/fbtesterglobalfixture.h"

namespace forte::eclipse4diac::io::ethercat {

  namespace {

    constexpr unsigned int cControllerId = 0;
    constexpr std::int64_t cUpdateIntervalUs = 1000;
    constexpr size_t cDeviceIndex = 0;
    constexpr uint16_t cAlias = 0;
    constexpr uint16_t cPosition = 1;
    constexpr uint32_t cVendorId = 0x00000002;
    constexpr uint32_t cProductCode = 0x07D83052;
    constexpr uint16_t cTxPdoIndex = 0x1A00;
    constexpr uint16_t cInputEntryIndex = 0x6000;
    constexpr uint8_t cInputEntrySubIndex = 0x01;
    constexpr uint8_t cInputEntryBits = 8;
    constexpr uint16_t cProcessImageBytes = 1;
    constexpr const char *cFakeName = "forte_test";
    //! Key of the slave in the fake's slave list: alias in the upper, position in the lower 16 bits.
    constexpr const char *cSlaveKey = "\"0x00000001\"";
    constexpr auto cTimeout = std::chrono::seconds(5);

    /** Points the fake library at a new temporary directory and removes it again. */
    class FakeMasterHome {
      public:
        FakeMasterHome() {
          std::string pattern = (std::filesystem::temp_directory_path() / "forte_fake_ec_XXXXXX").string();
          BOOST_TEST_REQUIRE(mkdtemp(pattern.data()) != nullptr);
          mPath = pattern;
          setenv("FAKE_EC_HOMEDIR", mPath.c_str(), 1);
          setenv("FAKE_EC_NAME", cFakeName, 1);
        }

        ~FakeMasterHome() {
          unsetenv("FAKE_EC_HOMEDIR");
          unsetenv("FAKE_EC_NAME");
          std::error_code ignored;
          std::filesystem::remove_all(mPath, ignored);
        }

        FakeMasterHome(const FakeMasterHome &) = delete;
        FakeMasterHome &operator=(const FakeMasterHome &) = delete;

        /** Returns the slave list the fake master writes when it is activated. */
        std::filesystem::path slavesFile() const {
          return mPath / std::to_string(cControllerId) / (std::string(cFakeName) + "_slaves.json");
        }

      private:
        std::filesystem::path mPath;
    };

    class TestBus : public ECBusHandler {
      public:
        using ECBusHandler::ECBusHandler;

        /** Starts the bus thread, as the configuration FB does on INIT. */
        void startBus() {
          start();
        }

        /** Stops the bus thread, then deletes every handler the bus owns. */
        ~TestBus() override {
          end();
          deInit();
        }
    };

    /** Returns the bus configuration used by these tests. */
    ECBusHandler::Config makeBusConfig() {
      ECBusHandler::Config config{};
      config.mECControllerId = cControllerId;
      config.mUpdateInterval = cUpdateIntervalUs;
      return config;
    }

    /**
     * Adds a device with one input sync manager, PDO and PDO entry to paBus and returns it. The bus deletes the
     * handler. paReg receives the registration index of the entry.
     */
    ECDeviceHandler *addInputDevice(TestBus &paBus, size_t &paReg) {
      auto *device = new ECDeviceHandler(paBus, ECBusDeviceHandler::ECDevice, cDeviceIndex);
      paBus.addDevice(device);
      ECDeviceHandler::Config config{};
      config.mAlias = cAlias;
      config.mPosition = cPosition;
      config.mVendorId = cVendorId;
      config.mProductCode = cProductCode;
      device->setConfig(&config);
      device->initBuffer(cProcessImageBytes, cProcessImageBytes);

      ECDeviceModel &model = device->mECDeviceModel;
      util::CCriticalRegion region(model.mMutex);
      model.addSync(INPUT_SYNC_INDEX, SyncDir::In);
      model.addPdo(cTxPdoIndex, SyncDir::In);
      model.addPdoEntry(cTxPdoIndex, cInputEntryIndex, cInputEntrySubIndex, cInputEntryBits);
      paReg = model.addEntryReg();
      return device;
    }

    /** Polls paCondition until it holds or cTimeout passes. Returns the last result. */
    bool waitFor(const std::function<bool()> &paCondition) {
      const auto deadline = std::chrono::steady_clock::now() + cTimeout;
      while (!paCondition()) {
        if (std::chrono::steady_clock::now() >= deadline) {
          return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
      }
      return true;
    }

    /** Returns the content of paFile, or an empty string if it cannot be read. */
    std::string readFile(const std::filesystem::path &paFile) {
      std::ifstream in(paFile);
      std::ostringstream content;
      content << in.rdbuf();
      return content.str();
    }

  } // namespace

  BOOST_AUTO_TEST_SUITE(ECBusHandlerFakeMaster_Tests)

  // An enabled bus hands its device to the master: the entry gets a domain offset and the master is activated with
  // the slave at the configured position, vendor and product.
  BOOST_AUTO_TEST_CASE(enabledBusActivatesTheMasterWithTheConfiguredDevice) {
    FakeMasterHome home;
    TestBus bus(forte::test::CFBTestDataGlobalFixture::getDevice().getDeviceExecution());
    ECBusHandler::Config config = makeBusConfig();
    bus.setConfig(&config);
    size_t reg = 0;
    ECDeviceHandler *device = addInputDevice(bus, reg);

    bus.startBus();
    bus.enableECCycle(true);

    const std::string vendor = "\"vendor_id\": " + std::to_string(cVendorId);
    const std::string product = "\"product_id\": " + std::to_string(cProductCode);
    std::string slaves;
    // On a failed activation the bus deletes its devices, so stop before device is used.
    BOOST_TEST_REQUIRE(waitFor([&] {
      slaves = readFile(home.slavesFile());
      return slaves.find(product) != std::string::npos;
    }));
    BOOST_TEST(slaves.find(cSlaveKey) != std::string::npos);
    BOOST_TEST(slaves.find(vendor) != std::string::npos);
    BOOST_TEST(device->mECDeviceModel.hasEntryReg(reg, true));
  }

  // The bus does not hand its devices to the master before the cycle is enabled, and does so once it is.
  BOOST_AUTO_TEST_CASE(busWaitsForEnableBeforeActivatingTheMaster) {
    FakeMasterHome home;
    TestBus bus(forte::test::CFBTestDataGlobalFixture::getDevice().getDeviceExecution());
    ECBusHandler::Config config = makeBusConfig();
    bus.setConfig(&config);
    size_t reg = 0;
    ECDeviceHandler *device = addInputDevice(bus, reg);

    bus.startBus();
    // The bus thread polls the enable flag every 10 ms; several polls pass here.
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    BOOST_TEST(!std::filesystem::exists(home.slavesFile()));
    BOOST_TEST(!device->mECDeviceModel.hasEntryReg(reg, true));

    // The same bus activates the master once enabled, so the checks above did not pass on a bus that never ran.
    bus.enableECCycle(true);
    BOOST_TEST(waitFor([&] { return std::filesystem::exists(home.slavesFile()); }));
  }

  BOOST_AUTO_TEST_SUITE_END()

} // namespace forte::eclipse4diac::io::ethercat
