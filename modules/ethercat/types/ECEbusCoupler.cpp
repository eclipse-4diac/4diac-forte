/*******************************************************************************
 * Copyright (c) 2026 MSR Software GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0 AND CC0-1.0
 *
 * AI Disclosure: This file was largely generated with Anthropic Claude and Cursor.
 * The AI-generated portions are made available under CC0-1.0.
 *
 * Contributors:
 *   Moritz Pflaum - initial API and implementation
 *******************************************************************************/

#include "ECEbusCoupler.h"

using namespace forte::literals;

namespace forte::eclipse4diac::io::ethercat {
  namespace {
    const auto cEbusCouplerSocketNames = std::array{"ECEthIn"_STRID};
    const auto cEbusCouplerPlugNames = std::array{"ECEbusOut"_STRID};
  } // namespace

  DEFINE_GENERIC_FIRMWARE_FB(FORTE_ECEbusCoupler, "eclipse4diac::io::ethercat::GEN_ECEbusCoupler"_STRID)

  FORTE_ECEbusCoupler::FORTE_ECEbusCoupler(const forte::StringId paInstanceNameId, CFBContainer &paContainer) :
      FORTE_ECDeviceBase(paInstanceNameId, paContainer, ECBusDeviceHandler::DeviceType::ECDevice),
      var_ECEthIn("ECEthIn"_STRID, *this, 0),
      var_ECEbusOut("ECEbusOut"_STRID, *this, 1) {
  }

  bool FORTE_ECEbusCoupler::createInterfaceSpec(const char *paConfigString, SFBInterfaceSpec &paInterfaceSpec) {
    if (!FORTE_ECDeviceBase::createInterfaceSpec(paConfigString, paInterfaceSpec)) {
      return false;
    }
    paInterfaceSpec.mSocketNames = cEbusCouplerSocketNames;
    paInterfaceSpec.mPlugNames = cEbusCouplerPlugNames;
    return true;
  }

  forte::IPlugPin *FORTE_ECEbusCoupler::getPlugPinUnchecked(const size_t paIndex) {
    return (paIndex == 0) ? &var_ECEbusOut : nullptr;
  }

  forte::ISocketPin *FORTE_ECEbusCoupler::getSocketPinUnchecked(const size_t paIndex) {
    return (paIndex == 0) ? &var_ECEthIn : nullptr;
  }

} // namespace forte::eclipse4diac::io::ethercat
