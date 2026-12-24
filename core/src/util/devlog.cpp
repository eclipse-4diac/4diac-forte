/*******************************************************************************
 * Copyright (c) 2006 ACIN, Malte Grave
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Rene Smodic, Alois Zoitl, Ingo Hegny
 *    - initial API and implementation and/or initial documentation
 *   Malte Grave - Adapted to C++20 std::format based logging
 *******************************************************************************/
#include "forte/util/devlog.h"

#include "forte/config/devlog_config.h"
#include "forte/arch/forte_printer.h"

#include <algorithm>
#include <array>
#include <cstdarg>
#include <cstddef>
#include <iterator>

#ifdef FORTE_STACKTRACE
#include <iostream>
#ifdef FORTE_STACKTRACE_BOOST
#include <boost/stacktrace.hpp>
#endif // FORTE_STACKTRACE_BOOST
#ifdef FORTE_STACKTRACE_CXX23
#include <stacktrace>
#endif // FORTE_STACKTRACE_CXX23
#endif // FORTE_STACKTRACE

namespace forte::util::log::detail {
  namespace {
    static_assert(cgLogMsgBufSize >= 8, "FORTE_LOGGER_BUFFER_SIZE is too small");

    //! Message buffer including space for the terminating '\0'
    using MessageBuffer = std::array<char, cgLogMsgBufSize>;
    constexpr std::size_t scMaxMessageLength = cgLogMsgBufSize - 1;
    constexpr std::string_view scTruncationMarker = "...";

    /*! \brief Output iterator writing into a fixed buffer and silently dropping what does not fit,
     *  while counting the total number of characters produced.
     */
    class BoundedOutputIterator {
      public:
        using difference_type = std::ptrdiff_t;

        BoundedOutputIterator() = default;
        BoundedOutputIterator(char *pos, char *end) : mPos(pos), mEnd(end) {
        }

        char &operator*() {
          return (mPos != mEnd) ? *mPos : mOverflow;
        }

        BoundedOutputIterator &operator++() {
          if (mPos != mEnd) {
            ++mPos;
          }
          ++mCount;
          return *this;
        }

        BoundedOutputIterator operator++(int) {
          BoundedOutputIterator old = *this;
          ++*this;
          return old;
        }

        std::size_t count() const {
          return mCount;
        }

      private:
        char *mPos = nullptr;
        char *mEnd = nullptr;
        std::size_t mCount = 0;
        char mOverflow = 0;
    };
    static_assert(std::output_iterator<BoundedOutputIterator, const char &>);

    /*! \brief Terminates the message, marks truncation and hands it to the handler.
     *
     * @param paTotalLength length the message would have had without truncation
     */
    void dispatch(Level paLevel,
                  const std::source_location &paLocation,
                  MessageBuffer &paBuffer,
                  std::size_t paTotalLength) noexcept {
      std::size_t length = std::min(paTotalLength, scMaxMessageLength);
      if (paTotalLength > scMaxMessageLength) {
        std::ranges::copy(scTruncationMarker, paBuffer.data() + length - scTruncationMarker.size());
      }
      // legacy messages frequently carry their own newline, the handler contract is without
      while (length > 0 && (paBuffer[length - 1] == '\n' || paBuffer[length - 1] == '\r')) {
        --length;
      }
      paBuffer[length] = '\0';

      handleLogMessage(paLevel, std::string_view(paBuffer.data(), length), paLocation);

#ifdef FORTE_STACKTRACE
      if (paLevel == Level::Error) {
#ifdef FORTE_STACKTRACE_BOOST
        std::cerr << boost::stacktrace::stacktrace() << std::endl;
#endif // FORTE_STACKTRACE_BOOST
#ifdef FORTE_STACKTRACE_CXX23
        std::cerr << std::stacktrace::current() << std::endl;
#endif // FORTE_STACKTRACE_CXX23
      }
#endif // FORTE_STACKTRACE
    }
  } // namespace

  void vlog(Level paLevel,
            const std::source_location &paLocation,
            std::string_view paFormat,
            std::format_args paArgs) noexcept {
    MessageBuffer buffer;
    std::size_t totalLength = 0;
#if __cpp_exceptions
    try {
#endif
      totalLength =
          std::vformat_to(BoundedOutputIterator(buffer.data(), buffer.data() + scMaxMessageLength), paFormat, paArgs)
              .count();
#if __cpp_exceptions
    } catch (...) {
      constexpr std::string_view errorMsg = "<log formatting failed>";
      std::ranges::copy(errorMsg, buffer.data());
      totalLength = errorMsg.size();
    }
#endif
    dispatch(paLevel, paLocation, buffer, totalLength);
  }

  void logPrintf(Level paLevel, const std::source_location &paLocation, const char *paFormat, ...) noexcept {
    MessageBuffer buffer;
    va_list args;
    va_start(args, paFormat);
    const int result = forte_vsnprintf(buffer.data(), buffer.size(), paFormat, args);
    va_end(args);
    dispatch(paLevel, paLocation, buffer, (result > 0) ? static_cast<std::size_t>(result) : 0);
  }
} // namespace forte::util::log::detail
