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

#include "ECTerminal.h"

using namespace forte::literals;

namespace forte::eclipse4diac::io::ethercat {
  namespace {
    const auto cTerminalSocketNames = std::array{"ECEbusIn"_STRID};
    const auto cTerminalPlugNames = std::array{"ECEbusOut"_STRID};
  } // namespace

  DEFINE_GENERIC_FIRMWARE_FB(FORTE_ECTerminal, "eclipse4diac::io::ethercat::GEN_ECTerminal"_STRID)

  FORTE_ECTerminal::FORTE_ECTerminal(const forte::StringId paInstanceNameId, CFBContainer &paContainer) :
      FORTE_ECDeviceBase(paInstanceNameId, paContainer, ECBusDeviceHandler::DeviceType::ECDevice),
      var_ECEbusIn("ECEbusIn"_STRID, *this, 0),
      var_ECEbusOut("ECEbusOut"_STRID, *this, 1) {
  }

  bool FORTE_ECTerminal::createInterfaceSpec(const char *paConfigString, SFBInterfaceSpec &paInterfaceSpec) {
    if (!FORTE_ECDeviceBase::createInterfaceSpec(paConfigString, paInterfaceSpec)) {
      return false;
    }
    paInterfaceSpec.mSocketNames = cTerminalSocketNames;
    paInterfaceSpec.mPlugNames = cTerminalPlugNames;
    return true;
  }

  forte::IPlugPin *FORTE_ECTerminal::getPlugPinUnchecked(const size_t paIndex) {
    return (paIndex == 0) ? &var_ECEbusOut : nullptr;
  }

  forte::ISocketPin *FORTE_ECTerminal::getSocketPinUnchecked(const size_t paIndex) {
    return (paIndex == 0) ? &var_ECEbusIn : nullptr;
  }

} // namespace forte::eclipse4diac::io::ethercat
