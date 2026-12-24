/*******************************************************************************
 * Copyright (c) 2017 fortiss GmbH, Martin Erich Jobst
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Monika Wenger
 *    - initial API and implementation and/or initial documentation
 *   Martin Erich Jobst
 *    - add convenience functions for devices
 *******************************************************************************/

#pragma once

#include "forte/arch/forte_fileio.h"
#include "forte/mgmcmdstruct.h"

#include <string>
#include <functional>
#include <optional>
#include <string_view>

namespace forte {
  class CDevice;
}

namespace forte::iec61499::system {
  enum LoadBootResult {
    LOAD_RESULT_OK,
    MISSING_COLON,
    FILE_NOT_OPENED,
    EXTERNAL_ERROR,
  };

  enum class DeviceBootFileLoadResult {
    Loaded,
    Skipped,
    Error,
    FatalMissing,
  };

  class ForteBootFileLoader {
    public:
      using BootFileCallback = std::function<bool(std::string_view, std::string_view)>;

      /**
       * Constructor which uses the the default values for the boot file location
       * @param paCallback Object to be called for each command
       */
      explicit ForteBootFileLoader(BootFileCallback paCallback,
                                   const std::optional<std::string> &paPathToFile = std::nullopt);
      explicit ForteBootFileLoader(CDevice &paDevice, const std::optional<std::string> &paPathToFile = std::nullopt);

      ForteBootFileLoader(const ForteBootFileLoader &) = delete;
      ForteBootFileLoader &operator=(const ForteBootFileLoader &) = delete;

      ~ForteBootFileLoader();

      [[nodiscard]] LoadBootResult loadBootFile() const;
      [[nodiscard]] DeviceBootFileLoadResult loadDeviceBootFile();

      [[nodiscard]] bool isOpen() const {
        return (nullptr != mBootfile);
      }

      [[nodiscard]] bool needsExit() const {
        return mNeedsExit;
      }

    private:
      decltype(forte_fopen(nullptr, nullptr)) mBootfile{nullptr};
      SManagementCMD mCommand{};
      BootFileCallback mCallback; // for now with one callback is enough for all cases
      bool mNeedsExit{false};

      bool openBootFile(const std::optional<std::string> &paPathToFile);
      bool readLine(std::string &line) const;
      static bool hasCommandEnded(const std::string &line);
  };
} // namespace forte::iec61499::system
