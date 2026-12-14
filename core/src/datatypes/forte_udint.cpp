/*******************************************************************************
 * Copyright (c) 2005 - 2013 Profactor GmbH, ACIN
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *    Thomas Strasser, Ingomar Müller, Alois Zoitl, Rene Smodic, Ingo Hegny,
 *    Monika Wenger
 *      - initial implementation and rework communication infrastructure
 *******************************************************************************/
#include "forte/datatypes/forte_udint.h"

using namespace forte::literals;

namespace forte {
  DEFINE_FIRMWARE_DATATYPE(UDINT, "UDINT"_STRID)

  template CIEC_UDINT &CIEC_UDINT::operator= <>(const CIEC_USINT &paValue);

  template CIEC_UDINT &CIEC_UDINT::operator= <>(const CIEC_UINT &paValue);

  const StringId CDataTypeTrait<CIEC_UDINT>::scmDataTypeName = "UDINT"_STRID;

  void CIEC_UDINT::toASN1Binary(std::vector<uint8_t> &paTargetBuf) const {
    paTargetBuf.push_back(csmASN1DataTags[getDataTypeID()]);
    std::span<const uint8_t> data{getConstDataPtr(), 4};
    paTargetBuf.insert(paTargetBuf.end(), data.rbegin(), data.rend());
  }
} // namespace forte
