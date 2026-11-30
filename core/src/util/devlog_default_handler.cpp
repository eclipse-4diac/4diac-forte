/*******************************************************************************
 * Copyright (c) 2026 Malte Grave
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Malte Grave - initial API and implementation and/or initial documentation
 *******************************************************************************/
#include "forte/util/devlog.h"

// Default log handler, not built when FORTE_EXTERNAL_LOG_HANDLER is ON.
void forte::util::log::handleLogMessage(Level level,
                                  std::string_view message,
                                  const std::source_location &location) noexcept {
  writeToConsole(level, message, location);
}
