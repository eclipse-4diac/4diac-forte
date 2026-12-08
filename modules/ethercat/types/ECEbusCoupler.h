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

#pragma once

#include "ECDevice.h"
#include "ECEbusAdapter.h"

namespace forte::eclipse4diac::io::ethercat {

  //! Terminal-bus coupler (e.g. EK1100): ECEthIn (X1 IN), ECEbusOut to its terminals.
  class FORTE_ECEbusCoupler : public FORTE_ECDeviceBase {
      DECLARE_GENERIC_FIRMWARE_FB(FORTE_ECEbusCoupler)

    public:
      FORTE_ECEbusCoupler(forte::StringId paInstanceNameId, CFBContainer &paContainer);

    protected:
      bool createInterfaceSpec(const char *paConfigString, SFBInterfaceSpec &paInterfaceSpec) override;

      forte::IPlugPin *getPlugPinUnchecked(size_t paIndex) override;
      forte::ISocketPin *getSocketPinUnchecked(size_t paIndex) override;

      forte::CSocketPin<FORTE_ECEthAdapter_Socket> var_ECEthIn;
      forte::CPlugPin<FORTE_ECEbusAdapter_Plug> var_ECEbusOut;
  };

} // namespace forte::eclipse4diac::io::ethercat
