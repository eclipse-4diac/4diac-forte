/*******************************************************************************
 * Copyright (c) 2026 MSR Software GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0 AND CC0-1.0
 *
 * AI Disclosure: This file was largely generated with Cursor (Composer) and Anthropic Claude.
 * The AI-generated portions are made available under CC0-1.0.
 *
 * Contributors:
 *   Tim Grocki - initial API and implementation
 *******************************************************************************/
#include <boost/test/unit_test.hpp>

#include "../../core/fbcontainermock.h"
#include "../../../modules/ethercat/types/GEN_ECDevice_fbt.h"
#include "../../../modules/ethercat/types/GEN_ECModule_fbt.h"
#include "forte/datatypes/forte_string.h"

#include <tuple>

using namespace forte::literals;

namespace forte::eclipse4diac::io::ethercat {

  namespace {
    struct Device {
        using FB = GEN_ECDevice;
        static constexpr const char *scmConfig = "ECDevice_2_1";
        static constexpr TPortId scmNumMappings = 3; // 2 IN + 1 OUT
    };

    struct Module {
        using FB = GEN_ECModule;
        static constexpr const char *scmConfig = "ECModule_2_1";
        static constexpr TPortId scmNumMappings = 3; // 2 IN + 1 OUT
    };

    using MappingFBs = std::tuple<Device, Module>;
  } // namespace

  BOOST_AUTO_TEST_SUITE(ECDevice_Tests)

  BOOST_AUTO_TEST_CASE_TEMPLATE(mappingInputsAreString, T, MappingFBs) {
    typename T::FB fb("MappingFB"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_TEST_REQUIRE(fb.configureFB(T::scmConfig));
    BOOST_TEST_REQUIRE(fb.numInMappings() + fb.numOutMappings() == T::scmNumMappings);
    for (TPortId i = 0; i < T::scmNumMappings; ++i) {
      const CIEC_ANY *mapping = fb.mappingDi(i);
      BOOST_TEST_REQUIRE(mapping != nullptr);
      BOOST_TEST(mapping->getDataTypeID() == CIEC_ANY::e_STRING);
    }
  }

  BOOST_AUTO_TEST_CASE_TEMPLATE(mappingInputTakesStringLiteral, T, MappingFBs) {
    typename T::FB fb("MappingFB"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_TEST_REQUIRE(fb.configureFB(T::scmConfig));
    auto &mapping = *static_cast<CIEC_STRING *>(fb.mappingDi(0));
    BOOST_TEST(mapping.fromString("'EL1002.1'") > 0);
    BOOST_TEST(mapping.getStorage() == "EL1002.1");
  }

  BOOST_AUTO_TEST_CASE_TEMPLATE(mappingInputRejectsWStringLiteral, T, MappingFBs) {
    typename T::FB fb("MappingFB"_STRID, test::CFBContainerMock::smDefaultFBContMock);
    BOOST_TEST_REQUIRE(fb.configureFB(T::scmConfig));
    auto &mapping = *static_cast<CIEC_STRING *>(fb.mappingDi(0));
    BOOST_TEST(mapping.fromString("\"EL1002.1\"") < 0);
    BOOST_TEST(mapping.fromString("WSTRING#\"EL1002.1\"") < 0);
    BOOST_TEST(mapping.getStorage().empty());
  }

  BOOST_AUTO_TEST_SUITE_END()

} // namespace forte::eclipse4diac::io::ethercat
