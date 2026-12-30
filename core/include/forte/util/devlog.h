/*******************************************************************************
 * Copyright (c) 2005 ACIN, Profactor GmbH, fortiss GmbH, Malte Grave
 * This program and the accompanying materials are made available under the
 * terms of the Eclipse Public License 2.0 which is available at
 * http://www.eclipse.org/legal/epl-2.0.
 *
 * SPDX-License-Identifier: EPL-2.0
 *
 * Contributors:
 *   Rene Smodic, Thomas Strasser, Alois Zoitl, Ingo Hegny, Monika Wenger
 *    - initial API and implementation and/or initial documentation
 *   Malte Grave - Adapted to C++20 std::format based logging
 *******************************************************************************/

#pragma once

#include <cstdint>
#include <format>
#include <source_location>
#include <string_view>
#include <type_traits>

/*!\ingroup FORTE_HAL
 * \brief Logging infrastructure of the FORTE runtime.
 *
 * The log level is fixed at compile time (CMake option FORTE_LOGLEVEL). Format strings use
 * std::format syntax and are checked at compile time, also for compiled out levels.
 *
 * The logger API offers two different methods of loggin:
 * - <b>Cheap arguments</b> (numbers, pointers, string views, existing variables): call the functions
 *   error(), warning(), info(), debug(), trace().
 * - <b>Expensive arguments</b> (anything that computes, allocates, locks or has side effects, e.g.
 *   toString(), building strings, lookups): use the macros FORTE_LOG_ERROR, FORTE_LOG_WARNING,
 *   FORTE_LOG_INFO, FORTE_LOG_DEBUG, FORTE_LOG_TRACE.
 *
 * \code
 *   forte::log::error("Connection to {} failed with code {}", url, rc);
 *   FORTE_LOG_DEBUG("FB state: {}", fb.getStateString());
 * \endcode
 *
 * When a level is compiled out, the logging itself (formatting, output) never generates code in
 * either form. But function arguments are always evaluated before the call (I don't know any way to preven this): the
 * compiler can only drop them if it can prove they have no side effects, and never in unoptimized builds. The macros
 * discard the whole call including its arguments at compile time.
 *
 * Every message that passes the level is formatted into a fixed buffer (FORTE_LOGGER_BUFFER_SIZE,
 * longer messages end with "...") and handed to handleLogMessage(). By default this writes to the
 * console. With FORTE_EXTERNAL_LOG_HANDLER=ON the default (which is console) is not built and the integrator must
 * provide handleLogMessage().
 *
 * The source location (<file>:<line>) of the log call is only recorded with FORTE_LOG_SOURCE_LOCATION
 * (default: Debug and RelWithDebInfo builds). Otherwise no file names end up in the binary and
 * handlers receive an empty std::source_location (file_name() is "", line() is 0).
 */
namespace forte::util::log {

  enum class Level : std::uint8_t { Trace, Debug, Info, Warning, Error, Off };

  inline constexpr Level cLevel =
#if defined(FORTE_NOLOG)
      Level::Off;
#elif defined(FORTE_LOGERROR)
      Level::Error;
#elif defined(FORTE_LOGWARNING)
      Level::Warning;
#elif defined(FORTE_LOGINFO)
      Level::Info;
#else
      Level::Debug; // default if nothing is set
#endif

// The source location recorded for a log call, empty unless FORTE_LOG_SOURCE_LOCATION is set
#ifdef FORTE_LOG_SOURCE_LOCATION
#define FORTE_DETAIL_LOG_LOCATION std::source_location::current()
#else
#define FORTE_DETAIL_LOG_LOCATION std::source_location()
#endif

  inline constexpr bool cSourceLocationEnabled =
#ifdef FORTE_LOG_SOURCE_LOCATION
      true;
#else
      false;
#endif

  // Event tracing is switched separately by FORTE_TRACE_EVENTS (independent of the log level)
  // Do weed still need it? It is currently an edge case that needs special treadment.
  inline constexpr bool cTraceEnabled =
#ifdef FORTE_TRACE_EVENTS
      cLevel != Level::Off;
#else
      false;
#endif

  consteval bool isEnabled(Level level) {
    if (level == Level::Off) {
      return false;
    }
    if (level == Level::Trace) {
      return cTraceEnabled;
    }
    return level >= cLevel;
  }

  constexpr std::string_view toString(Level level) {
    switch (level) {
      case Level::Trace: return "TRACE";
      case Level::Debug: return "DEBUG";
      case Level::Info: return "INFO";
      case Level::Warning: return "WARNING";
      case Level::Error: return "ERROR";
      case Level::Off: break;
    }
    return "OFF";
  }

  /*! \brief Receives every log message that passes the compile time level.
   *
   * Contract for implementations:
   *  - The parameter message is the fully formatted message without trailing newline. Its data is
   *    null-terminated, so message.data() can be passed to C APIs.
   *  - May be called concurrently from multiple threads; the implementation has to
   *    provide its own synchronization if it needs any.
   *  - Must not call the logging API itself.
   *  - location is empty (file_name() is "") when FORTE_LOG_SOURCE_LOCATION is not set.
   *
   * The default implementation forwards to writeToConsole(). With FORTE_EXTERNAL_LOG_HANDLER=ON
   * it has to be provided by the integrator.
   */
  void handleLogMessage(Level level, std::string_view message, const std::source_location &location) noexcept;

  //! Writes a message to stdout (stderr for errors). Always available, e.g. for external handlers.
  void writeToConsole(Level level, std::string_view message, const std::source_location &location) noexcept;

  /*! \brief A format string checked at compile time against the argument types,
   *  capturing the source location of the log call.
   */
  template<typename... Args>
  struct FormatString {
      template<typename T>
        requires std::convertible_to<const T &, std::string_view>
      consteval FormatString(const T &paFormat, std::source_location location = FORTE_DETAIL_LOG_LOCATION) :
          mFormat(paFormat),
          mLocation(location) {
      }

      std::format_string<Args...> mFormat;
      std::source_location mLocation;
  };

  namespace detail {
    void vlog(Level paLevel,
              const std::source_location &location,
              std::string_view paFormat,
              std::format_args paArgs) noexcept;

#ifdef FORTE_LOG_LEGACY_DEPRECATED
#define FORTE_DETAIL_LEGACY_LOG_DEPRECATED                                                                             \
  [[deprecated("DEVLOG_* and FORTE_TRACE are deprecated. Use the new marco API for expensive arguments "               \
               "FORTE_LOG_ERROR/WARNING/INFO/DEBUG/TRACE or the new method API "                                       \
               "forte::log::trace/debug/info/warning/error - for light arguments")]]
#else
#define FORTE_DETAIL_LEGACY_LOG_DEPRECATED
#endif

    /*! printf style variant, only for the legacy DEVLOG_* macros
     *  \deprecated Only used by the deprecated DEVLOG_* macros. With the CMake option
     *  FORTE_LOG_LEGACY_DEPRECATED=ON every remaining call site produces a deprecation warning.
     */
    FORTE_DETAIL_LEGACY_LOG_DEPRECATED
#if defined(__GNUC__) || defined(__clang__)
    [[gnu::format(printf, 3, 4)]]
#endif
    void logPrintf(Level paLevel, const std::source_location &paLocation, const char *paFormat, ...) noexcept;

    template<Level L, typename... Args>
    inline void emit(const std::source_location &paLocation, std::string_view paFormat, Args &...paArgs) {
      if constexpr (isEnabled(L)) {
        vlog(L, paLocation, paFormat, std::make_format_args(paArgs...));
      }
    }
  } // namespace detail

  template<typename... Args>
  inline void error(FormatString<std::type_identity_t<Args>...> paFormat, Args &&...paArgs) {
    detail::emit<Level::Error>(paFormat.mLocation, paFormat.mFormat.get(), paArgs...);
  }

  template<typename... Args>
  inline void warning(FormatString<std::type_identity_t<Args>...> paFormat, Args &&...paArgs) {
    detail::emit<Level::Warning>(paFormat.mLocation, paFormat.mFormat.get(), paArgs...);
  }

  template<typename... Args>
  inline void info(FormatString<std::type_identity_t<Args>...> paFormat, Args &&...paArgs) {
    detail::emit<Level::Info>(paFormat.mLocation, paFormat.mFormat.get(), paArgs...);
  }

  template<typename... Args>
  inline void debug(FormatString<std::type_identity_t<Args>...> paFormat, Args &&...paArgs) {
    detail::emit<Level::Debug>(paFormat.mLocation, paFormat.mFormat.get(), paArgs...);
  }

  template<typename... Args>
  inline void trace(FormatString<std::type_identity_t<Args>...> paFormat, Args &&...paArgs) {
    detail::emit<Level::Trace>(paFormat.mLocation, paFormat.mFormat.get(), paArgs...);
  }

} // namespace forte::util::log

/*! \brief Logging macros for expensive arguments, see forte::log.
 *
 *  When the level is compiled out the whole call including its arguments is removed.
 */
#define FORTE_DETAIL_LOG(LEVEL, FUNCTION, ...)                                                                         \
  do {                                                                                                                 \
    if constexpr (::forte::util::log::isEnabled(::forte::util::log::Level::LEVEL)) {                                   \
      ::forte::util::log::FUNCTION(__VA_ARGS__);                                                                       \
    }                                                                                                                  \
  } while (false)

#define FORTE_LOG_ERROR(...) FORTE_DETAIL_LOG(Error, error, __VA_ARGS__)
#define FORTE_LOG_WARNING(...) FORTE_DETAIL_LOG(Warning, warning, __VA_ARGS__)
#define FORTE_LOG_INFO(...) FORTE_DETAIL_LOG(Info, info, __VA_ARGS__)
#define FORTE_LOG_DEBUG(...) FORTE_DETAIL_LOG(Debug, debug, __VA_ARGS__)
#define FORTE_LOG_TRACE(...) FORTE_DETAIL_LOG(Trace, trace, __VA_ARGS__)

// ---------------------------------------------------------------------------------------------------------------------
// Legacy printf style macros, kept for migration.
// \deprecated Use FORTE_LOG_ERROR/WARNING/INFO/DEBUG/TRACE instead (DEVLOG_X -> FORTE_LOG_X). Build with
//             FORTE_LOG_LEGACY_DEPRECATED=ON to get a warning at every remaining call site.
// ---------------------------------------------------------------------------------------------------------------------
#define FORTE_DETAIL_LEGACY_LOG(LEVEL, ...)                                                                            \
  do {                                                                                                                 \
    if constexpr (::forte::util::log::isEnabled(LEVEL)) {                                                              \
      ::forte::util::log::detail::logPrintf(LEVEL, FORTE_DETAIL_LOG_LOCATION, __VA_ARGS__);                            \
    }                                                                                                                  \
  } while (false)

#define DEVLOG_ERROR(...) FORTE_DETAIL_LEGACY_LOG(::forte::util::log::Level::Error, __VA_ARGS__)
#define DEVLOG_WARNING(...) FORTE_DETAIL_LEGACY_LOG(::forte::util::log::Level::Warning, __VA_ARGS__)
#define DEVLOG_INFO(...) FORTE_DETAIL_LEGACY_LOG(::forte::util::log::Level::Info, __VA_ARGS__)
#define DEVLOG_DEBUG(...) FORTE_DETAIL_LEGACY_LOG(::forte::util::log::Level::Debug, __VA_ARGS__)
#define FORTE_TRACE(...) FORTE_DETAIL_LEGACY_LOG(::forte::util::log::Level::Trace, __VA_ARGS__)
