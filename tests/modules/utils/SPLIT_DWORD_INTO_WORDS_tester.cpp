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
 *   Franz Höpfinger - initial tests
 *******************************************************************************/
#include "../../core/fbtests/fbtestfixture.h"

#include "forte/datatypes/forte_dword.h"
#include "forte/datatypes/forte_word.h"

using namespace forte::literals;

namespace forte::eclipse4diac::utils::splitting {
  struct SPLIT_DWORD_INTO_WORDS_TestFixture : public test::CFBTestFixtureBase {

      static constexpr TEventID REQ = 0;
      static constexpr TEventID CNF = 0;

      SPLIT_DWORD_INTO_WORDS_TestFixture() :
          CFBTestFixtureBase("eclipse4diac::utils::splitting::SPLIT_DWORD_INTO_WORDS"_STRID) {
        setInputData({&mIN});
        setOutputData({&mWORD_00, &mWORD_01});
        setup();
      }

      CIEC_DWORD mIN;

      CIEC_WORD mWORD_00;
      CIEC_WORD mWORD_01;
  };

  BOOST_FIXTURE_TEST_SUITE(SPLIT_DWORD_INTO_WORDS_Tests, SPLIT_DWORD_INTO_WORDS_TestFixture)

  BOOST_AUTO_TEST_CASE(splitLowerAndUpperWord) {
    mIN = CIEC_DWORD(0x12345678);
    triggerEvent(REQ);
    BOOST_CHECK(checkForSingleOutputEventOccurence(CNF));
    BOOST_CHECK_EQUAL(0x5678, static_cast<CIEC_WORD::TValueType>(mWORD_00));
    BOOST_CHECK_EQUAL(0x1234, static_cast<CIEC_WORD::TValueType>(mWORD_01));
  }

  BOOST_AUTO_TEST_SUITE_END()
} // namespace forte::eclipse4diac::utils::splitting
