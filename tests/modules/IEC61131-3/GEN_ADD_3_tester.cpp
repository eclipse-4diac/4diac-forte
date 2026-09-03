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
  struct GEN_ADD_3_TestFixture : public test::CFBTestFixtureBase {
      static constexpr TEventID REQ = 0;
      static constexpr TEventID CNF = 0;

      GEN_ADD_3_TestFixture() : CFBTestFixtureBase("iec61131::arithmetic::ADD_3"_STRID) {
        setInputData({&mIn1, &mIn2, &mIn3});
        setOutputData({&mOut});
        setup();
      }

      CIEC_DINT mIn1;
      CIEC_DINT mIn2;
      CIEC_DINT mIn3;

      CIEC_DINT mOut;
  };

  BOOST_FIXTURE_TEST_SUITE(GenAdd3Tests, GEN_ADD_3_TestFixture)

  BOOST_AUTO_TEST_CASE(validAddition) {
    mIn1 = 2_DINT;
    mIn2 = 3_DINT;
    mIn3 = 4_DINT;
    triggerEvent(REQ);
    BOOST_CHECK(checkForSingleOutputEventOccurence(CNF));
    BOOST_CHECK_EQUAL(9, static_cast<CIEC_DINT::TValueType>(mOut));
  }

  BOOST_AUTO_TEST_SUITE_END()

  struct GEN_ADD_3_MixedTypeTestFixture : public test::CFBTestFixtureBase {
      static constexpr TEventID REQ = 0;
      static constexpr TEventID CNF = 0;

      GEN_ADD_3_MixedTypeTestFixture() : CFBTestFixtureBase("iec61131::arithmetic::ADD_3"_STRID) {
        setInputData({&mIn1, &mIn2, &mIn3});
        setOutputData({&mOut});
        setup();
      }

      CIEC_DINT mIn1;
      CIEC_DINT mIn2;
      CIEC_ANY_MAGNITUDE_VARIANT mIn3;

      CIEC_DINT mOut;
  };

  BOOST_FIXTURE_TEST_SUITE(GenAdd3IncompatibleTypeTests, GEN_ADD_3_MixedTypeTestFixture)

  // an incompatible input after a successful step resets OUT, it does not keep the partial sum IN1 + IN2
  BOOST_AUTO_TEST_CASE(incompatibleTypeResetsOutput) {
    // first a valid request, so that OUT is not zero any more
    mIn1 = 2_DINT;
    mIn2 = 3_DINT;
    mIn3 = 4_DINT;
    triggerEvent(REQ);
    BOOST_CHECK(checkForSingleOutputEventOccurence(CNF));
    BOOST_CHECK_EQUAL(9, static_cast<CIEC_DINT::TValueType>(mOut));

    mIn3 = 2.5_REAL;
    triggerEvent(REQ);
    BOOST_CHECK(checkForSingleOutputEventOccurence(CNF));
    BOOST_CHECK_EQUAL(0, static_cast<CIEC_DINT::TValueType>(mOut));
  }

  BOOST_AUTO_TEST_SUITE_END()
} // namespace forte::iec61131::arithmetic
