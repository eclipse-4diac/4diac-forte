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

option(FORTE_MODULE_ZEPHYR "Zephyr RTOS hardware I/O support" OFF)
option(FORTE_MODULE_WDT "Multi-channel watchdog support" ON)

if (NOT FORTE_MODULE_ZEPHYR)
    return()
endif ()

set(FORTE_ZEPHYR_BASE "" CACHE PATH "Path to Zephyr base directory")
set(FORTE_ZEPHYR_EDT_PICKLE "" CACHE FILEPATH "Path to Zephyr compiled edt.pickle")
set(FORTE_ZEPHYR_BOARD "" CACHE STRING "Zephyr target board name")
set(FORTE_ZEPHYR_FBT_OUTPUT_DIR "" CACHE PATH "Directory where generated ZephyrIO .fbt is written")
set(FORTE_ZEPHYR_IO_FB_NAME "" CACHE STRING "Override IEC 61499 FB type name (defaults to ZephyrIO_<board>)")

if (NOT FORTE_ZEPHYR_EDT_PICKLE OR NOT EXISTS "${FORTE_ZEPHYR_EDT_PICKLE}")
    message(FATAL_ERROR "FORTE_MODULE_ZEPHYR requires FORTE_ZEPHYR_EDT_PICKLE pointing to a valid edt.pickle")
endif ()

find_package(Python3 REQUIRED COMPONENTS Interpreter)

if (FORTE_ZEPHYR_IO_FB_NAME)
    set(ZEPHYR_IO_FB_NAME "${FORTE_ZEPHYR_IO_FB_NAME}")
else ()
    string(REGEX REPLACE "[^A-Za-z0-9_]" "_" _ZEPHYR_BOARD_ID "${FORTE_ZEPHYR_BOARD}")
    set(ZEPHYR_IO_FB_NAME "ZephyrIO_${_ZEPHYR_BOARD_ID}")
endif ()

set(ZEPHYR_IO_GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(ZEPHYR_IO_GEN_INC "${ZEPHYR_IO_GEN_DIR}/forte_zephyr_io_gen.inc")

if (FORTE_ZEPHYR_FBT_OUTPUT_DIR)
    set(ZEPHYR_IO_GEN_FBT "${FORTE_ZEPHYR_FBT_OUTPUT_DIR}/${ZEPHYR_IO_FB_NAME}.fbt")
else ()
    set(ZEPHYR_IO_GEN_FBT "${ZEPHYR_IO_GEN_DIR}/${ZEPHYR_IO_FB_NAME}.fbt")
endif ()

set(ZEPHYR_IO_GEN_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/scripts/generate_zephyr_io.py")

add_custom_command(
        OUTPUT "${ZEPHYR_IO_GEN_INC}" "${ZEPHYR_IO_GEN_FBT}"
        COMMAND "${Python3_EXECUTABLE}" "${ZEPHYR_IO_GEN_SCRIPT}"
                --zephyr-base "${FORTE_ZEPHYR_BASE}"
                --edt-pickle "${FORTE_ZEPHYR_EDT_PICKLE}"
                --board-name "${FORTE_ZEPHYR_BOARD}"
                --fb-type-name "${ZEPHYR_IO_FB_NAME}"
                --out-inc "${ZEPHYR_IO_GEN_INC}"
                --out-fbt "${ZEPHYR_IO_GEN_FBT}"
        DEPENDS "${FORTE_ZEPHYR_EDT_PICKLE}" "${ZEPHYR_IO_GEN_SCRIPT}"
        COMMENT "Generating ${ZEPHYR_IO_FB_NAME} C++ devicetree descriptors and .fbt for ${FORTE_ZEPHYR_BOARD}"
)

add_custom_target(forte_zephyr_io_gen DEPENDS "${ZEPHYR_IO_GEN_INC}" "${ZEPHYR_IO_GEN_FBT}")

add_library(forte-zephyr STATIC)
add_dependencies(forte-zephyr forte_zephyr_io_gen)
set_property(GLOBAL APPEND PROPERTY FORTE_TARGETS forte-zephyr)
target_link_libraries(forte-zephyr PUBLIC forte-core forte-wdt)
target_link_libraries(forte PUBLIC forte-zephyr)
install(TARGETS forte-zephyr EXPORT forte-export)

target_include_directories(forte-zephyr PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/types/include>
)

target_include_directories(forte-zephyr PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/handler
        ${CMAKE_CURRENT_SOURCE_DIR}/handle
        ${ZEPHYR_IO_GEN_DIR}
)

target_sources(forte-zephyr PRIVATE
        types/include/forte/ZephyrIOBase.h
        types/include/forte/ZephyrIO_fbt.h
        handler/IODeviceController.h
        handler/IOHandleDescriptor.h
        handler/IOHandleGPIODescriptor.h
        handler/IOHandleADCDescriptor.h
        handler/IOHandlePWMDescriptor.h
        handler/IOHandleLEDStripDescriptor.h
        handle/IOHandleGPIO.h
        handle/IOHandleADC.h
        handle/IOHandlePWM.h
        handle/IOHandleLEDStrip.h
        handler/IOHandleQDECDescriptor.h
        handle/IOHandleQDEC.h
        types/src/ZephyrIOBase.cpp
        types/src/ZephyrIO_fbt.cpp
        handler/IODeviceController.cpp
        handle/IOHandleGPIO.cpp
        handle/IOHandleADC.cpp
        handle/IOHandlePWM.cpp
        handle/IOHandleLEDStrip.cpp
        handle/IOHandleQDEC.cpp
)

