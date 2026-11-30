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

#include "forte/arch/forte_sync.h"
#include "forte/util/criticalregion.h"

#include <array>
#include <charconv>
#include <cstdio>
#include <string>
#include <string_view>

namespace forte::arch {
  std::string getRealtimeString();
}

namespace forte::util::log {
  namespace {
    arch::CSyncObject sConsoleLock;

    void write(std::FILE *paStream, std::string_view paText) {
      std::fwrite(paText.data(), 1, paText.size(), paStream);
    }

    // The file name without its directories
    constexpr std::string_view getFileName(const std::source_location &paLocation) {
      const std::string_view path = paLocation.file_name();
      const std::size_t lastSeparator = path.find_last_of("/\\");
      return (lastSeparator == std::string_view::npos) ? path : path.substr(lastSeparator + 1);
    }
  } // namespace

  // Write the following format: "LEVEL: <timestamp>: <file>:<line>: <message>"
  // The location (<file>:<line>) is only included in an debug build
  void writeToConsole(Level paLevel, std::string_view paMessage, const std::source_location &paLocation) noexcept {
    const std::string timestamp = arch::getRealtimeString();
    std::FILE *stream = (paLevel >= Level::Error) ? stderr : stdout;

    std::string_view fileName;
    if constexpr (cSourceLocationEnabled) {
        fileName = getFileName(paLocation);
    }

    util::CCriticalRegion criticalRegion(sConsoleLock);
    write(stream, toString(paLevel));
    write(stream, ": ");
    write(stream, timestamp);
    write(stream, ": ");
    if constexpr (cSourceLocationEnabled) {
      if (!fileName.empty()) {
        std::array<char, 10> lineBuffer;
        auto [ptr, _] = std::to_chars(lineBuffer.data(), lineBuffer.data() + lineBuffer.size(), paLocation.line());
        write(stream, fileName);
        write(stream, ":");
        write(stream, std::string_view(lineBuffer.data(), ptr));
        write(stream, ": ");
      }
    }
    write(stream, paMessage);
    write(stream, "\n");
    std::fflush(stream);
  }
} // namespace forte::util::log
