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

#include <boost/test/data/test_case.hpp>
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

    class TestHandle : public IOHandle {
      public:
        TestHandle(IODeviceController &paController, IOMapper::Direction paDirection) :
            IOHandle(paController, paDirection, CIEC_ANY::e_BOOL) {
        }

        void set(const CIEC_ANY &) override {
        }
        void get(CIEC_ANY &) override {
        }

        unsigned int mConnections = 0;

      protected:
        void onNewObserver(IOObserver &) override {
          ++mConnections;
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
          return false;
        }
        CIEC_ANY::EDataTypeID getIOObserverDataType() const override {
          return CIEC_ANY::e_BOOL;
        }
        IOMapper::Direction getDirection() const override {
          return mDirection;
        }

        unsigned int mConnections = 0;

      protected:
        void onHandle() override {
          ++mConnections;
        }

      private:
        const IOMapper::Direction mDirection;
        bool mRegistered = false;
    };
  } // namespace

  BOOST_AUTO_TEST_SUITE(IOMapperDirectionTests)

  BOOST_DATA_TEST_CASE(registrationOrdersAndDirections,
                       boost::unit_test::data::make({false, true}) *
                           boost::unit_test::data::make({IOMapper::In, IOMapper::Out}) *
                           boost::unit_test::data::make({IOMapper::In, IOMapper::Out}),
                       handleFirst,
                       handleDirection,
                       observerDirection) {
    constexpr std::string_view id = "iomapper.direction";
    const bool compatible = handleDirection == IOMapper::Out || observerDirection == IOMapper::In;
    TestController controller;
    TestHandle handle(controller, handleDirection);
    TestObserver observer(observerDirection);
    auto &mapper = IOMapper::getInstance();

    if (handleFirst) {
      BOOST_REQUIRE(mapper.registerHandle(id, handle));
      BOOST_TEST(observer.registerAt(id) == compatible);
    } else {
      BOOST_REQUIRE(observer.registerAt(id));
      BOOST_TEST(mapper.registerHandle(id, handle) == compatible);
    }

    BOOST_TEST(observer.getHandle() == (compatible ? &handle : nullptr));
    BOOST_TEST(handle.isBound() == (handleFirst || compatible));
    BOOST_TEST(handle.hasObserver() == compatible);
    BOOST_TEST(handle.mConnections == (compatible ? 1U : 0U));
    BOOST_TEST(observer.mConnections == (compatible ? 1U : 0U));

    if (!compatible) {
      if (handleFirst) {
        TestHandle output(controller, IOMapper::Out);
        BOOST_REQUIRE(mapper.registerHandle("iomapper.direction.retry", output));
        BOOST_TEST(observer.registerAt("iomapper.direction.retry"));
        BOOST_TEST(observer.getHandle() == &output);
        BOOST_TEST(!handle.hasObserver());
      } else {
        BOOST_TEST(mapper.registerHandle("iomapper.direction.retry", handle));
        BOOST_TEST(handle.getId() == "iomapper.direction.retry");
        TestHandle output(controller, IOMapper::Out);
        BOOST_TEST(mapper.registerHandle(id, output));
        BOOST_TEST(observer.getHandle() == &output);
      }
    }
  }

  BOOST_AUTO_TEST_CASE(rejectedWriterPreservesInputReader) {
    constexpr std::string_view id = "iomapper.direction.reader";
    TestController controller;
    TestHandle input(controller, IOMapper::In);
    TestObserver reader(IOMapper::In);
    TestObserver writer(IOMapper::Out);
    auto &mapper = IOMapper::getInstance();

    BOOST_REQUIRE(mapper.registerHandle(id, input));
    BOOST_REQUIRE(reader.registerAt(id));
    BOOST_TEST(!writer.registerAt(id));
    BOOST_TEST(writer.getHandle() == nullptr);
    BOOST_TEST(reader.getHandle() == &input);
    BOOST_TEST(input.hasObserver());
    BOOST_TEST(reader.mConnections == 1U);
    BOOST_TEST(writer.mConnections == 0U);
    BOOST_TEST(input.mConnections == 1U);
  }

  BOOST_AUTO_TEST_CASE(inputHandleRejectsMixedObservers) {
    constexpr std::string_view id = "iomapper.direction.mixed";
    TestController controller;
    TestHandle input(controller, IOMapper::In);
    TestHandle output(controller, IOMapper::Out);
    TestObserver reader(IOMapper::In);
    TestObserver writer(IOMapper::Out);
    auto &mapper = IOMapper::getInstance();

    BOOST_REQUIRE(reader.registerAt(id));
    BOOST_REQUIRE(writer.registerAt(id));
    BOOST_TEST(!mapper.registerHandle(id, input));
    BOOST_TEST(!input.isBound());
    BOOST_TEST(reader.getHandle() == nullptr);
    BOOST_TEST(writer.getHandle() == nullptr);
    BOOST_TEST(reader.mConnections == 0U);
    BOOST_TEST(writer.mConnections == 0U);
    BOOST_TEST(input.mConnections == 0U);

    BOOST_TEST(mapper.registerHandle(id, output));
    BOOST_TEST(reader.getHandle() == &output);
    BOOST_TEST(writer.getHandle() == &output);
    BOOST_TEST(output.mConnections == 2U);
  }

  BOOST_AUTO_TEST_CASE(inputCannotReplaceOutputWithWriter) {
    constexpr std::string_view id = "iomapper.direction.replacement";
    TestController controller;
    TestHandle output(controller, IOMapper::Out);
    TestHandle input(controller, IOMapper::In);
    TestObserver writer(IOMapper::Out);
    auto &mapper = IOMapper::getInstance();

    BOOST_REQUIRE(mapper.registerHandle(id, output));
    BOOST_REQUIRE(writer.registerAt(id));
    mapper.deregisterHandle(output);
    BOOST_TEST(!mapper.registerHandle(id, input));
    BOOST_TEST(!input.isBound());
    BOOST_TEST(writer.getHandle() == nullptr);
    BOOST_TEST(writer.mConnections == 1U);
    BOOST_TEST(input.mConnections == 0U);

    BOOST_TEST(mapper.registerHandle(id, output));
    BOOST_TEST(writer.getHandle() == &output);
    BOOST_TEST(writer.mConnections == 2U);
  }

  BOOST_AUTO_TEST_SUITE_END()
} // namespace forte::io::test
