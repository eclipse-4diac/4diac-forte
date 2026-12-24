/*******************************************************************************
 * Copyright (c) 2026 Martin Erich Jobst
 *
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *    Martin Erich Jobst - initial implementation
 *******************************************************************************/

#include "ForteBootFileLoader.h"

namespace forte::iec61499::system {
  ForteBootFileLoader::ForteBootFileLoader(BootFileCallback, const std::optional<std::string> &) {
  }

  ForteBootFileLoader::ForteBootFileLoader(CDevice &, const std::optional<std::string> &) {
  }

  ForteBootFileLoader::~ForteBootFileLoader() = default;

  LoadBootResult ForteBootFileLoader::loadBootFile() const {
    return FILE_NOT_OPENED;
  }

  DeviceBootFileLoadResult ForteBootFileLoader::loadDeviceBootFile() {
    return DeviceBootFileLoadResult::Skipped;
  }
} // namespace forte::iec61499::system
