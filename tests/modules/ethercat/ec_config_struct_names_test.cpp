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
 *   Tim Grocki - initial tests
 *******************************************************************************/
#include <boost/test/unit_test.hpp>

#include <memory>

#include "forte/typelib.h"
#include "forte/datatypes/forte_struct.h"

using namespace forte::literals;

namespace forte::eclipse4diac::io::ethercat {

  namespace {
    // Checks that paFullName is registered in the type library as a struct type and that an instance created by that
    // name reports it as its struct type name.
    void checkRegisteredUnderFullName(StringId paFullName) {
      BOOST_TEST_REQUIRE(getDataTypeEntry(paFullName) != nullptr);
      std::unique_ptr<CIEC_ANY> value(createDataTypeInstance(paFullName, nullptr));
      BOOST_TEST_REQUIRE(value != nullptr);
      BOOST_TEST_REQUIRE(value->getDataTypeID() == CIEC_ANY::e_STRUCT);
      BOOST_TEST(static_cast<CIEC_STRUCT &>(*value).getStructTypeNameID() == paFullName);
    }
  } // namespace

  // A deploy from the IDE asks FORTE for the config structs by their name in package eclipse4diac::io::ethercat.
  BOOST_AUTO_TEST_SUITE(ECConfigStructNames_Tests)

  BOOST_AUTO_TEST_CASE(deviceConfigRegisteredUnderFullName) {
    checkRegisteredUnderFullName("eclipse4diac::io::ethercat::ECDeviceConfig"_STRID);
  }

  BOOST_AUTO_TEST_CASE(moduleConfigRegisteredUnderFullName) {
    checkRegisteredUnderFullName("eclipse4diac::io::ethercat::ECModuleConfig"_STRID);
  }

  BOOST_AUTO_TEST_SUITE_END()

} // namespace forte::eclipse4diac::io::ethercat
