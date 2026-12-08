/*******************************************************************************
 * Copyright (c) 2026 Sichuan Qunyuan Technology Co., Ltd., MSR Software GmbH
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Zijun Tang - initial API and implementation
 *   Moritz Pflaum - add RevisionNo to device config
 *******************************************************************************/

#include "ECDeviceConfig.h"

using namespace forte::literals;

namespace forte::eclipse4diac::io::ethercat {
  StringId CIEC_ECDeviceConfig::getStructTypeNameID() const {
    return "eclipse4diac::io::ethercat::ECDeviceConfig"_STRID;
  }

  const StringId CIEC_ECDeviceConfig::scmElementNames[] = {"Alias"_STRID, "Position"_STRID, "VendorId"_STRID,
                                                           "ProductCode"_STRID, "RevisionNo"_STRID};

  DEFINE_FIRMWARE_DATATYPE(ECDeviceConfig, "eclipse4diac::io::ethercat::ECDeviceConfig"_STRID);

} // namespace forte::eclipse4diac::io::ethercat
