/*******************************************************************************
 * Copyright (c) 2025 Martin Erich Jobst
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

#include "forte/util/devlog.h"
#include "forte/util/mainparam_utils.h"

#include <dlfcn.h>

namespace {
  class LoadOption final : public forte::util::CommandLineParser::
                               OptionImpl<"l", "load", "<module>", "Load a module from a shared library"> {
    public:
      bool parseOption(const std::string_view paArgument) override {
        if (dlopen(paArgument.data(), RTLD_NOW | RTLD_GLOBAL)) {
          forte::util::log::info("Loaded module '{}'", paArgument);
          return true;
        }
        forte::util::log::error("Could not load module '{}'", paArgument);
        return false;
      }
  };

  [[maybe_unused]] LoadOption gLoadOption;
} // namespace
