/*******************************************************************************
 * Copyright (c) 2026 HR Agrartechnik GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Franz Höpfinger
 *     - initial API and implementation and/or initial documentation
 *******************************************************************************/

#include "../../core/fbtests/fbtestfixture.h"
#include "forte/datatypes/forte_any_magnitude_variant.h"

using namespace forte::literals;

namespace forte::iec61131::arithmetic {
  struct GEN_MUL_2_TestFixture : public test::CFBTestFixtureBase {
      static constexpr TEventID REQ = 0;
      static constexpr TEventID CNF = 0;

      GEN_MUL_2_TestFixture() : CFBTestFixtureBase("iec61131::arithmetic::MUL_2"_STRID) {
        setInputData({&mIn1, &mIn2});
        setOutputData({&mOut});
        setup();
      }

      CIEC_DINT mIn1;
      CIEC_DINT mIn2;

      CIEC_DINT mOut;
  };

  BOOST_FIXTURE_TEST_SUITE(GenMul2Tests, GEN_MUL_2_TestFixture)

  BOOST_AUTO_TEST_CASE(validMultiplication) {
    mIn1 = 3_DINT;
    mIn2 = 4_DINT;
    triggerEvent(REQ);
    BOOST_CHECK(checkForSingleOutputEventOccurence(CNF));
    BOOST_CHECK_EQUAL(12, static_cast<CIEC_DINT::TValueType>(mOut));
  }

  BOOST_AUTO_TEST_SUITE_END()

  struct GEN_MUL_2_MixedTypeTestFixture : public test::CFBTestFixtureBase {
      static constexpr TEventID REQ = 0;
      static constexpr TEventID CNF = 0;

      GEN_MUL_2_MixedTypeTestFixture() : CFBTestFixtureBase("iec61131::arithmetic::MUL_2"_STRID) {
        setInputData({&mIn1, &mIn2});
        setOutputData({&mOut});
        setup();
      }

      CIEC_DINT mIn1;
      CIEC_ANY_MAGNITUDE_VARIANT mIn2;

      CIEC_DINT mOut;
  };

  BOOST_FIXTURE_TEST_SUITE(GenMul2IncompatibleTypeTests, GEN_MUL_2_MixedTypeTestFixture)

  // as F_ADD/F_MUL: incompatible input types reset OUT to its default value instead of leaving IN1 there
  BOOST_AUTO_TEST_CASE(incompatibleTypesResetOutput) {
    // first a valid request, so that OUT is not zero any more
    mIn1 = 5_DINT;
    mIn2 = 4_DINT;
    triggerEvent(REQ);
    BOOST_CHECK(checkForSingleOutputEventOccurence(CNF));
    BOOST_CHECK_EQUAL(20, static_cast<CIEC_DINT::TValueType>(mOut));

    mIn2 = 2.5_REAL;
    triggerEvent(REQ);
    BOOST_CHECK(checkForSingleOutputEventOccurence(CNF));
    BOOST_CHECK_EQUAL(0, static_cast<CIEC_DINT::TValueType>(mOut));
  }

  BOOST_AUTO_TEST_SUITE_END()
} // namespace forte::iec61131::arithmetic
