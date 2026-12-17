/*******************************************************************************
 * Copyright (c) 2005, 2013 Profactor GmbH, ACIN, nxtControl GmbH, fortiss GmbH,
 *                          Primetals Technologies Austria GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Thomas Strasser, Ingomar Müller, Martin Melik Merkumians, Alois Zoitl,
 *      Monika Wenger, Stansilav Meduna
 *                - initial implementation and rework communication infrastructure
 *   Markus Meingast, Alois Zoitl  - migrated data type toString to std::string
 *******************************************************************************/

#pragma once

#include "forte/datatypes/forte_any.h"

namespace forte {
  /*!\ingroup COREDTS IIEC_ANY_ELEMENTARY represents the elementary data types according to
   *  IEC 61131.
   */
  class CIEC_ANY_ELEMENTARY : public CIEC_ANY {
    public:
      CIEC_ANY_ELEMENTARY(const CIEC_ANY_ELEMENTARY &paVal) : CIEC_ANY() {
        setLargestUInt(paVal.getLargestUInt());
      }

      ~CIEC_ANY_ELEMENTARY() override = default;

      EDataTypeID getDataTypeID() const override {
        return e_ANY;
      }

      void toString(std::string &paTargetBuf) const override;
      int fromString(const char *paValue) override;

      static EDataTypeID getElementaryDataTypeId(StringId paTypeNameId);

    protected:
      CIEC_ANY_ELEMENTARY() = default;

      enum EASN1DataTag {
        e_ANY_TAG = 0,
        e_BOOL_TAG = 1,
        e_SINT_TAG = 2,
        e_INT_TAG = 3,
        e_DINT_TAG = 4,
        e_LINT_TAG = 5,
        e_USINT_TAG = 6,
        e_UINT_TAG = 7,
        e_UDINT_TAG = 8,
        e_ULINT_TAG = 9,
        e_REAL_TAG = 10,
        e_LREAL_TAG = 11,
        e_TIME_TAG = 12,
        e_DATE_TAG = 13,
        e_TIME_OF_DAY_TAG = 14,
        e_DATE_AND_TIME_TAG = 15,
        e_STRING_TAG = 16,
        e_BYTE_TAG = 17,
        e_WORD_TAG = 18,
        e_DWORD_TAG = 19,
        e_LWORD_TAG = 20,
        e_CHAR_TAG = 23,
        e_WCHAR_TAG = 24,
        e_LDATE_TAG = 25,
        e_LTIME_OF_DAY_TAG = 26,
        e_LDATE_AND_TIME_TAG = 27,
        e_LTIME_TAG = 28
      };

      static constexpr auto csmASN1DataTags = std::to_array<uint8_t>({
          +e_APPLICATION + +e_PRIMITIVE + +e_ANY_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_BOOL_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_SINT_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_INT_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_DINT_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_LINT_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_USINT_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_UINT_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_UDINT_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_ULINT_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_BYTE_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_WORD_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_DWORD_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_LWORD_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_DATE_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_TIME_OF_DAY_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_DATE_AND_TIME_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_TIME_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_CHAR_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_WCHAR_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_LDATE_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_LTIME_OF_DAY_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_LDATE_AND_TIME_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_LTIME_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_REAL_TAG,
          +e_APPLICATION + +e_PRIMITIVE + +e_LREAL_TAG,
      });

    private:
      bool isTypeSpecifier(const char *paValue, const char *paHashPosition) const;
      bool isCastable(StringId paTypeNameId) const;
  };

  template<>
  struct is_generic_datatype<CIEC_ANY_ELEMENTARY> : std::true_type {};
} // namespace forte
