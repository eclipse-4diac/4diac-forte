/*******************************************************************************
 * Copyright (c) 2026 Dev
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Dev - initial implementation
 *******************************************************************************/

#include "forte/datatypes/forte_lword.h"
#include <boost/test/unit_test.hpp>

#include "forte/io/device/io_controller.h"
#include "forte/io/mapper/io_observer.h"
#include "../fbtests/fbtesterglobalfixture.h"

namespace forte::io::test {
  namespace {
    class TestController : public IODeviceController {
      public:
        TestController() : IODeviceController(forte::test::CFBTestDataGlobalFixture::getDevice().getDeviceExecution()) {
        }

        void setConfig(Config *) override {
        }

      protected:
        const char *init() override {
          return nullptr;
        }
        void runLoop() override {
        }
        void deInit() override {
        }
        IOHandle *createIOHandle(HandleDescriptor &) override {
          return nullptr;
        }
    };

    class TestObserver : public IOObserver {
      public:
        explicit TestObserver(IOMapper::Direction paDirection) : mDirection(paDirection) {
        }

        ~TestObserver() override {
          if (mRegistered) {
            IOMapper::getInstance().deregisterObserver(*this);
          }
        }

        bool registerAt(std::string_view paId) {
          const bool registered = IOMapper::getInstance().registerObserver(paId, *this);
          mRegistered = mRegistered || registered;
          return registered;
        }

        bool onChange() override {
          ++changes;
          return false;
        }
        CIEC_ANY::EDataTypeID getIOObserverDataType() const override {
          return CIEC_ANY::e_LWORD;
        }
        IOMapper::Direction getDirection() const override {
          return mDirection;
        }

        unsigned int changes = 0;

      private:
        const IOMapper::Direction mDirection;
        bool mRegistered = false;
    };
    class TestHandle : public IOHandle {
      public:
        TestHandle(TestController &paController, IOMapper::Direction paDirection) :
            IOHandle(paController, paDirection, CIEC_ANY::e_LWORD) {
        }
        void set(const CIEC_ANY &) override {
          ++writes;
        }
        void get(CIEC_ANY &paValue) override {
          static_cast<CIEC_LWORD &>(paValue) = CIEC_LWORD(17);
        }
        unsigned int writes = 0;
    };
  } // namespace

  BOOST_AUTO_TEST_CASE(OutputHandleReadback) {
    TestController controller;
    TestHandle handle(controller, IOMapper::Out);
    TestObserver reader(IOMapper::In);
    TestObserver writer(IOMapper::Out);
    BOOST_REQUIRE(IOMapper::getInstance().registerHandle("readback", handle));
    BOOST_REQUIRE(reader.registerAt("readback"));
    BOOST_REQUIRE(writer.registerAt("readback"));
    CIEC_LWORD value;
    handle.read(value);
    BOOST_TEST(static_cast<uint64_t>(value) == 0U);
    const CIEC_LWORD high(UINT64_C(1) << 63);
    handle.write(high);
    handle.read(value);
    BOOST_TEST(static_cast<uint64_t>(value) == (UINT64_C(1) << 63));
    handle.write(high);
    BOOST_TEST(reader.changes == 1U);
    handle.write(CIEC_LWORD(0));
    BOOST_TEST(reader.changes == 2U);
    BOOST_TEST(writer.changes == 0U);
    BOOST_TEST(handle.writes == 3U);
    TestHandle input(controller, IOMapper::In);
    input.read(value);
    BOOST_TEST(static_cast<uint64_t>(value) == 17U);
  }
} // namespace forte::io::test
