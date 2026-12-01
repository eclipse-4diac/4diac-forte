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
 *   Tim Grocki - initial API and implementation
 *******************************************************************************/
#include <boost/test/unit_test.hpp>

#include <array>

#include "../../core/fbtests/fbtesterglobalfixture.h"
#include "../../../modules/ethercat/device/bus_device_handler.h"
#include "../../../modules/ethercat/device/handle.h"
#include "../../../modules/ethercat/handler/bus.h"
#include "../../../modules/ethercat/utils/esi_catalog.h"
#include "../../../modules/ethercat/utils/esi_io_configurator.h"
#include "forte/datatypes/forte_bool.h"
#include "forte/datatypes/forte_byte.h"

namespace forte::eclipse4diac::io::ethercat {

  namespace {
    class CTestDeviceHandler : public ECBusDeviceHandler {
      public:
        CTestDeviceHandler(ECBusHandler &paBus, size_t paImageSize) : ECBusDeviceHandler(paBus, ECDevice, 0) {
          mUpdateRecvImage.resize(paImageSize);
          mUpdateSendImage.resize(paImageSize);
        }

        void setConfig(Config *) override {
        }
    };

    class CTestHandle : public ECDeviceHandle {
      public:
        using ECDeviceHandle::ECDeviceHandle;
        using ECDeviceHandle::syncDomainData;

        void placeInDomain(unsigned int paByteOffset, unsigned int paBitPosition) {
          *ecDomainOffsetPtr() = paByteOffset;
          *ecDomainBitPositionPtr() = paBitPosition;
        }
    };

    struct ECDeviceHandleFixture {
        ECBusHandler mBus{test::CFBTestDataGlobalFixture::getDevice().getDeviceExecution()};
        CTestDeviceHandler mDevice{mBus, 4};
    };
  } // namespace

  BOOST_FIXTURE_TEST_SUITE(ECDeviceHandle_Tests, ECDeviceHandleFixture)

  BOOST_AUTO_TEST_CASE(boolInputReadsOnlyItsBit) {
    CTestHandle set(mBus, forte::io::IOMapper::In, CIEC_ANY::EDataTypeID::e_BOOL, 1, 0x6000, 1, 0, mDevice);
    CTestHandle clear(mBus, forte::io::IOMapper::In, CIEC_ANY::EDataTypeID::e_BOOL, 2, 0x6000, 1, 0, mDevice);
    set.placeInDomain(1, 4);
    clear.placeInDomain(1, 3);
    std::array<uint8_t, 2> domain = {0xFF, 0x10};

    set.syncDomainData(domain.data());
    clear.syncDomainData(domain.data());

    CIEC_BOOL value;
    set.get(value);
    BOOST_TEST(static_cast<bool>(value));
    clear.get(value);
    BOOST_TEST(!static_cast<bool>(value));
    BOOST_TEST(mDevice.mUpdateRecvImage[1] == 1);
    BOOST_TEST(mDevice.mUpdateRecvImage[2] == 0);
  }

  BOOST_AUTO_TEST_CASE(boolOutputKeepsOtherBitsOfTheDomainByte) {
    CTestHandle handle(mBus, forte::io::IOMapper::Out, CIEC_ANY::EDataTypeID::e_BOOL, 0, 0x6000, 1, 0, mDevice);
    handle.placeInDomain(0, 4);
    std::array<uint8_t, 1> domain = {0x81};

    handle.set(CIEC_BOOL(true));
    handle.syncDomainData(domain.data());
    BOOST_TEST(domain[0] == 0x91);

    handle.set(CIEC_BOOL(false));
    handle.syncDomainData(domain.data());
    BOOST_TEST(domain[0] == 0x81);
  }

  BOOST_AUTO_TEST_CASE(byteHandleCopiesTheWholeByte) {
    CTestHandle handle(mBus, forte::io::IOMapper::In, CIEC_ANY::EDataTypeID::e_BYTE, 3, 0x6000, 1, 0, mDevice);
    handle.placeInDomain(1, 0);
    std::array<uint8_t, 2> domain = {0x00, 0x60};

    handle.syncDomainData(domain.data());

    CIEC_BYTE value;
    handle.get(value);
    BOOST_TEST(static_cast<CIEC_BYTE::TValueType>(value) == 0x60);
  }

  BOOST_AUTO_TEST_SUITE_END()

} // namespace forte::eclipse4diac::io::ethercat
