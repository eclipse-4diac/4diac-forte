#############################################################################
# Copyright (c) 2023, 2026 KT Elektronik GmbH, Jose Cabral
#
# This program and the accompanying materials are made available under the
# terms of the Eclipse Public License 2.0 which is available at
# http://www.eclipse.org/legal/epl-2.0.
#
# SPDX-License-Identifier: EPL-2.0
#
# Contributors:
#   Dirk Kaar - initial API and implementation and/or initial documentation
#############################################################################

cmake_minimum_required(VERSION 3.25)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(forte_zephyr_ci LANGUAGES C CXX)
target_sources(app PRIVATE stub.cpp)
include(ExternalProject)
zephyr_get_include_directories_for_lang_as_string(C Z_C_INC)
zephyr_get_include_directories_for_lang_as_string(CXX Z_CXX_INC)
zephyr_get_compile_definitions_for_lang_as_string(C Z_C_DEF)
zephyr_get_compile_definitions_for_lang_as_string(CXX Z_CXX_DEF)
zephyr_get_compile_options_for_lang_as_string(C Z_C_OPT)
zephyr_get_compile_options_for_lang_as_string(CXX Z_CXX_OPT)
set(RAW_C_FLAGS "${CMAKE_C_FLAGS} ${Z_C_OPT} ${Z_C_DEF} ${Z_C_INC}")
set(RAW_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${Z_CXX_OPT} ${Z_CXX_DEF} ${Z_CXX_INC}")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/cache.cmake.in ${CMAKE_CURRENT_BINARY_DIR}/cache.cmake.gen @ONLY)
file(GENERATE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/cache.cmake INPUT ${CMAKE_CURRENT_BINARY_DIR}/cache.cmake.gen)
ExternalProject_Add(forte_ci
  DEPENDS zephyr_generated_headers
  SOURCE_DIR "${FORTE_DIR}"
  BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/forte"
  CMAKE_ARGS -GNinja -C "${CMAKE_CURRENT_BINARY_DIR}/cache.cmake" -DFORTE_ARCHITECTURE=Zephyr -DFORTE_BUILD_EXECUTABLE=OFF -DFORTE_TESTS=OFF -DFORTE_IO=ON -DFORTE_COM_ETH=ON -DFORTE_MODULE_ZEPHYR=ON -DFORTE_MODULE_WDT=ON -DFORTE_ZEPHYR_BASE=$ENV{ZEPHYR_BASE} -DFORTE_ZEPHYR_EDT_PICKLE=${CMAKE_BINARY_DIR}/zephyr/edt.pickle -DFORTE_ZEPHYR_BOARD=qemu_cortex_m3 -DFORTE_ZEPHYR_FBT_OUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/fbt
  CMAKE_ARGS -DCMAKE_INSTALL_PREFIX=${CMAKE_CURRENT_BINARY_DIR}/install
  INSTALL_COMMAND ""
)
