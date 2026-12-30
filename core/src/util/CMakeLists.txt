# *******************************************************************************
# Copyright (c) 2011 ACIN, fortiss GmbH, Malte Grave
# This program and the accompanying materials are made available
# under the terms of the Eclipse Public License 2.0 which is available at
# http://www.eclipse.org/legal/epl-2.0.
#
# SPDX-License-Identifier: EPL-2.0
#
# Contributors: Alois Zoitl *    - initial API and implementation and/or
# initial documentation
# *******************************************************************************/
# ############################################################################
# core/util
# ############################################################################

include(CMakeDependentOption)

set(FORTE_LOGLEVEL "$<IF:$<CONFIG:Debug,RelWithDebInfo>,LOGINFO,LOGERROR>" CACHE STRING "Loglevel to use")
set_property(CACHE FORTE_LOGLEVEL PROPERTY STRINGS LOGDEBUG LOGERROR LOGWARNING LOGINFO NOLOG)

cmake_dependent_option(FORTE_STACKTRACE "Include stacktrace when logging errors" OFF "NOT FORTE_LOGLEVEL STREQUAL NOLOG" OFF)
if (FORTE_STACKTRACE)
    set(FORTE_STACKTRACE_IMPL "boost" CACHE STRING "Stacktrace implementation to use")
endif ()

option(FORTE_LOGGER_READABLE_TIME "Logger time in IEC 61131-3 date time literal" OFF)

option(FORTE_EXTERNAL_LOG_HANDLER "Do not build the console log handler, forte::log::handleLogMessage is provided externally" OFF)
mark_as_advanced(FORTE_EXTERNAL_LOG_HANDLER)

option(FORTE_LOG_LEGACY_DEPRECATED "Emit deprecation warnings for uses of the legacy DEVLOG_* / FORTE_TRACE macros" OFF)
mark_as_advanced(FORTE_LOG_LEGACY_DEPRECATED)

# Like FORTE_LOGLEVEL the default depends on the build type; set ON/OFF to override.
set(FORTE_LOG_SOURCE_LOCATION "$<CONFIG:Debug,RelWithDebInfo>" CACHE STRING "Include file:line of the log call in log messages")
set_property(CACHE FORTE_LOG_SOURCE_LOCATION PROPERTY STRINGS ON OFF)

option(FORTE_FORMAT_REAL_PRINTF "Use printf instead of std::to_chars for floating-point values" OFF)
mark_as_advanced(FORTE_FORMAT_REAL_PRINTF)

target_sources(forte-core PRIVATE
        configFileParser.cpp
        configFileParser.h
        mainparam_utils.cpp
        parameterParser.cpp
        string_utils.cpp
        $<$<NOT:$<STREQUAL:${FORTE_LOGLEVEL},NOLOG>>:${CMAKE_CURRENT_SOURCE_DIR}/devlog.cpp>
        $<$<NOT:$<STREQUAL:${FORTE_LOGLEVEL},NOLOG>>:${CMAKE_CURRENT_SOURCE_DIR}/devlog_console.cpp>
        $<$<NOT:$<OR:$<STREQUAL:${FORTE_LOGLEVEL},NOLOG>,$<BOOL:${FORTE_EXTERNAL_LOG_HANDLER}>>>:${CMAKE_CURRENT_SOURCE_DIR}/devlog_default_handler.cpp>
        $<IF:$<BOOL:${FORTE_LOGGER_READABLE_TIME}>,${CMAKE_CURRENT_SOURCE_DIR}/readableTimeString.cpp,${CMAKE_CURRENT_SOURCE_DIR}/plainTimeString.cpp>
        $<IF:$<BOOL:${FORTE_FORMAT_REAL_PRINTF}>,${CMAKE_CURRENT_SOURCE_DIR}/string_utils_printf.cpp,${CMAKE_CURRENT_SOURCE_DIR}/string_utils_to_chars.cpp>
)
target_compile_definitions(forte-core PUBLIC "FORTE_${FORTE_LOGLEVEL}")
if (FORTE_EXTERNAL_LOG_HANDLER)
    target_compile_definitions(forte-core PUBLIC "FORTE_EXTERNAL_LOG_HANDLER")
endif ()
target_compile_definitions(forte-core PUBLIC $<$<BOOL:${FORTE_LOG_SOURCE_LOCATION}>:FORTE_LOG_SOURCE_LOCATION>)
if (FORTE_LOG_LEGACY_DEPRECATED)
    target_compile_definitions(forte-core PUBLIC "FORTE_LOG_LEGACY_DEPRECATED")
endif ()

if (FORTE_STACKTRACE)
    target_compile_definitions(forte-core PRIVATE "FORTE_STACKTRACE")
    if (FORTE_STACKTRACE_IMPL MATCHES "boost")
        find_package(Boost REQUIRED)
        target_link_libraries(forte-core PRIVATE backtrace)
        target_compile_definitions(forte-core PRIVATE "FORTE_STACKTRACE_BOOST" "BOOST_STACKTRACE_USE_BACKTRACE")

        if (WIN32 OR MINGW)
            target_link_options(forte-core PUBLIC -no-pie)
        elseif (UNIX)
            target_link_options(forte-core PUBLIC -rdynamic)
            target_link_libraries(forte-core PRIVATE dl)
        endif ()
    endif ()

    if (FORTE_STACKTRACE_IMPL MATCHES "cxx23")
        target_compile_features(forte-core PRIVATE cxx_std_23)
        target_compile_definitions(forte-core PRIVATE "FORTE_STACKTRACE_CXX23")
        if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
            target_link_libraries(forte-core PRIVATE stdc++exp)
        endif ()
    endif ()
endif ()
