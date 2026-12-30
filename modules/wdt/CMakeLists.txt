# Copyright (c) 2026 KT Elektronik GmbH
# SPDX-License-Identifier: EPL-2.0

option(FORTE_MODULE_WDT "Multi-channel watchdog support" OFF)
if (NOT FORTE_MODULE_WDT)
    return()
endif ()
add_library(forte-wdt STATIC)
set_property(GLOBAL APPEND PROPERTY FORTE_TARGETS forte-wdt)
target_link_libraries(forte-wdt PUBLIC forte-core)
target_link_libraries(forte PUBLIC forte-wdt)
install(TARGETS forte-wdt EXPORT forte-export)
target_include_directories(forte-wdt PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_sources(forte-wdt PRIVATE include/forte/Watchdog_fbt.h src/Watchdog_fbt.cpp)
