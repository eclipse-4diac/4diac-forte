# *******************************************************************************
# Copyright (c) 2014 AIT, fortiss GmbH, HR Agrartechnik GmbH
# This program and the accompanying materials are made available under the
# terms of the Eclipse Public License 2.0 which is available at
# http://www.eclipse.org/legal/epl-2.0.
#
# SPDX-License-Identifier: EPL-2.0
#
# Contributors: Filip Andren, Alois Zoitl - initial API and implementation
# and/or initial documentation Michael Gafert - automatic download and linking
# of openPOWERLINK and tinyXML
# Franz Höpfinger - migration to openPOWERLINK V2 and tinyxml2
# *******************************************************************************/

if (NOT WIN32 AND NOT LINUX)
    return()
endif ()

option(FORTE_MODULE_POWERLINK "openPOWERLINK Service Interface Function Blocks" OFF)

if (NOT FORTE_MODULE_POWERLINK)
    return()
endif ()

# ############################################################################
# External sources: openPOWERLINK V2 and tinyxml2
#
# Both are fetched as plain source trees and compiled here, their own CMake
# projects are not used. For offline builds point
# FETCHCONTENT_SOURCE_DIR_OPENPOWERLINK / FETCHCONTENT_SOURCE_DIR_TINYXML2 to
# local checkouts.
# ############################################################################

set(FORTE_MODULE_POWERLINK_OPLK_GIT_REPOSITORY
    "https://github.com/Meisterschulen-am-Ostbahnhof-Munchen/openPOWERLINK_V2.git"
    CACHE STRING "Git repository of the openPOWERLINK V2 stack"
)
set(FORTE_MODULE_POWERLINK_OPLK_GIT_TAG
    "V2.7.3"
    CACHE STRING "Git tag or commit of the openPOWERLINK V2 stack"
)
set(FORTE_MODULE_POWERLINK_TINYXML2_GIT_TAG
    "11.0.0"
    CACHE STRING "Git tag of tinyxml2"
)

# a shallow clone only works for tags and branches, not for a commit hash
if (FORTE_MODULE_POWERLINK_OPLK_GIT_TAG MATCHES "^[0-9a-fA-F]+$")
    set(OPLK_GIT_SHALLOW FALSE)
else ()
    set(OPLK_GIT_SHALLOW TRUE)
endif ()

include(FetchContent)
# SOURCE_SUBDIR points to a directory without CMakeLists.txt, so the
# dependencies are only downloaded and not added as sub-projects
FetchContent_Declare(openpowerlink
                     GIT_REPOSITORY ${FORTE_MODULE_POWERLINK_OPLK_GIT_REPOSITORY}
                     GIT_TAG ${FORTE_MODULE_POWERLINK_OPLK_GIT_TAG}
                     GIT_SHALLOW ${OPLK_GIT_SHALLOW}
                     SOURCE_SUBDIR forte-do-not-add
)
FetchContent_Declare(tinyxml2
                     GIT_REPOSITORY https://github.com/leethomason/tinyxml2.git
                     GIT_TAG ${FORTE_MODULE_POWERLINK_TINYXML2_GIT_TAG}
                     GIT_SHALLOW TRUE
                     SOURCE_SUBDIR forte-do-not-add
)
FetchContent_MakeAvailable(openpowerlink tinyxml2)

# ############################################################################
# openPOWERLINK MN library (directly linked user and kernel stack)
# ############################################################################

set(OPLK_BASE_DIR ${openpowerlink_SOURCE_DIR})
set(OPLK_STACK_DIR ${OPLK_BASE_DIR}/stack)
include(${OPLK_STACK_DIR}/cmake/directories.cmake)
include(${OPLK_STACK_DIR}/cmake/stackfiles.cmake)

if (LINUX)
    option(FORTE_MODULE_POWERLINK_USE_PCAP
           "Use the libpcap Ethernet driver instead of raw sockets on Linux" OFF)

    set(OPLK_PROJ_DIR ${OPLK_STACK_DIR}/proj/linux/liboplkmn)
    set(OPLK_SOURCES
        ${USER_SOURCES}
        ${SDO_LINUX_SOURCES}
        ${USER_MN_SOURCES}
        ${CTRL_UCAL_DIRECT_SOURCES}
        ${DLL_UCAL_CIRCBUF_SOURCES}
        ${ERRHND_UCAL_LOCAL_SOURCES}
        ${EVENT_UCAL_LINUXUSER_SOURCES}
        ${PDO_UCAL_LOCAL_SOURCES}
        ${USER_TIMER_LINUXUSER_SOURCES}
        ${KERNEL_SOURCES}
        ${CTRL_KCAL_DIRECT_SOURCES}
        ${DLL_KCAL_CIRCBUF_SOURCES}
        ${ERRHND_KCAL_LOCAL_SOURCES}
        ${EVENT_KCAL_LINUXUSER_SOURCES}
        ${PDO_KCAL_LOCAL_SOURCES}
        ${COMMON_SOURCES}
        ${COMMON_LINUXUSER_SOURCES}
        ${TARGET_LINUX_SOURCES}
        ${CIRCBUF_POSIX_SOURCES}
        ${MEMMAP_NULL_SOURCES}
    )
    if (FORTE_MODULE_POWERLINK_USE_PCAP)
        list(APPEND OPLK_SOURCES ${HARDWARE_DRIVER_LINUXUSER_SOURCES})
    else ()
        list(APPEND OPLK_SOURCES ${HARDWARE_DRIVER_LINUXUSERRAWSOCKET_SOURCES})
    endif ()
elseif (WIN32)
    set(OPLK_PROJ_DIR ${OPLK_STACK_DIR}/proj/windows/liboplkmn)
    set(OPLK_SOURCES
        ${USER_SOURCES}
        ${SDO_WINDOWS_SOURCES}
        ${USER_MN_SOURCES}
        ${CTRL_UCAL_DIRECT_SOURCES}
        ${DLL_UCAL_CIRCBUF_SOURCES}
        ${ERRHND_UCAL_LOCAL_SOURCES}
        ${EVENT_UCAL_WINDOWS_SOURCES}
        ${PDO_UCAL_LOCAL_SOURCES}
        ${USER_TIMER_WINDOWS_SOURCES}
        ${KERNEL_SOURCES}
        ${CTRL_KCAL_DIRECT_SOURCES}
        ${DLL_KCAL_CIRCBUF_SOURCES}
        ${ERRHND_KCAL_LOCAL_SOURCES}
        ${EVENT_KCAL_WINDOWS_SOURCES}
        ${PDO_KCAL_LOCAL_SOURCES}
        ${HARDWARE_DRIVER_WINDOWS_SOURCES}
        ${COMMON_SOURCES}
        ${COMMON_WINDOWS_SOURCES}
        ${TARGET_WINDOWS_SOURCES}
        ${CIRCBUF_WINDOWS_SOURCES}
        ${MEMMAP_NULL_SOURCES}
    )
endif ()

if (CMAKE_SYSTEM_PROCESSOR MATCHES "^(i.86|x86(_64)?|AMD64|amd64)$")
    list(APPEND OPLK_SOURCES ${ARCH_X86_SOURCES})
elseif (CMAKE_C_BYTE_ORDER STREQUAL "LITTLE_ENDIAN")
    list(APPEND OPLK_SOURCES ${ARCH_LE_SOURCES})
else ()
    message(FATAL_ERROR "openPOWERLINK: unsupported processor ${CMAKE_SYSTEM_PROCESSOR}")
endif ()

add_library(forte-oplkmn STATIC ${OPLK_SOURCES})
# third-party code: do not let its warnings fail FORTE builds
set(OPLK_NO_WARNINGS $<IF:$<BOOL:${MSVC}>,/w,-w>)
set_target_properties(forte-oplkmn PROPERTIES
                      C_STANDARD 99
                      POSITION_INDEPENDENT_CODE ${BUILD_SHARED_LIBS}
                      COMPILE_WARNING_AS_ERROR OFF
)
target_compile_options(forte-oplkmn PRIVATE ${OPLK_NO_WARNINGS})
target_include_directories(forte-oplkmn
                           PUBLIC
                           $<BUILD_INTERFACE:${STACK_INCLUDE_DIR}>
                           $<BUILD_INTERFACE:${OPLK_PROJ_DIR}>
                           PRIVATE
                           ${STACK_SOURCE_DIR}
                           ${CONTRIB_SOURCE_DIR}
)
target_compile_definitions(forte-oplkmn PRIVATE CONFIG_MN CONFIG_FIND_LOCAL_INTERFACES)

if (LINUX)
    target_compile_definitions(forte-oplkmn PRIVATE _GNU_SOURCE _POSIX_C_SOURCE=200112L)
    target_compile_options(forte-oplkmn PRIVATE -fno-strict-aliasing)
    find_package(Threads REQUIRED)
    target_link_libraries(forte-oplkmn PUBLIC Threads::Threads rt)
    if (FORTE_MODULE_POWERLINK_USE_PCAP)
        find_library(PCAP_LIBRARY NAMES pcap REQUIRED)
        target_link_libraries(forte-oplkmn PUBLIC ${PCAP_LIBRARY})
    endif ()
elseif (WIN32)
    target_compile_definitions(forte-oplkmn PRIVATE _CRT_SECURE_NO_WARNINGS)
    # WinPcap/Npcap SDK as shipped with openPOWERLINK
    target_include_directories(forte-oplkmn PRIVATE ${CONTRIB_SOURCE_DIR}/pcap/windows/WpdPack/Include)
    set(WPDPACK_LIB_DIR ${CONTRIB_SOURCE_DIR}/pcap/windows/WpdPack/Lib)
    if (CMAKE_SIZEOF_VOID_P EQUAL 8)
        set(WPDPACK_LIB_DIR ${WPDPACK_LIB_DIR}/x64)
    endif ()
    # the SDK lives in the build tree, so the import library is installed for the exported interface;
    # the top level CMakeLists.txt includes GNUInstallDirs only after the modules
    include(GNUInstallDirs)
    install(FILES ${WPDPACK_LIB_DIR}/wpcap.lib DESTINATION ${CMAKE_INSTALL_LIBDIR})
    target_link_libraries(forte-oplkmn PUBLIC
        $<BUILD_INTERFACE:${WPDPACK_LIB_DIR}/wpcap.lib>
        $<INSTALL_INTERFACE:$<INSTALL_PREFIX>/${CMAKE_INSTALL_LIBDIR}/wpcap.lib>
        iphlpapi ws2_32)
    if (MSVC)
        # load wpcap.dll on first use, so FORTE also starts on systems without Npcap/WinPcap
        target_link_libraries(forte-oplkmn PUBLIC delayimp)
        target_link_options(forte-oplkmn INTERFACE /DELAYLOAD:wpcap.dll)
    endif ()
endif ()

# ############################################################################
# COM Service Interface Function Blocks
# ############################################################################

add_library(forte-powerlink
            EplWrapper.cpp
            EplWrapper.h
            fb/PowerlinkFunctionBlockDI.h
            fb/PowerlinkFunctionBlockDI.cpp
            fb/PowerlinkFunctionBlockDO.h
            fb/PowerlinkFunctionBlockDO.cpp
            fb/PowerlinkFunctionBlockAI.h
            fb/PowerlinkFunctionBlockAI.cpp
            fb/PowerlinkFunctionBlockAO.h
            fb/PowerlinkFunctionBlockAO.cpp
            fb/PowerlinkFunctionBlockAT.h
            fb/PowerlinkFunctionBlockAT.cpp
            fb/POWERLINK_MN_fbt.h
            fb/POWERLINK_MN_fbt.cpp
            fb/X20AI2622_fbt.h
            fb/X20AI2622_fbt.cpp
            fb/X20AI4622_fbt.h
            fb/X20AI4622_fbt.cpp
            fb/X20AO4622_fbt.h
            fb/X20AO4622_fbt.cpp
            fb/X20AT2402_fbt.h
            fb/X20AT2402_fbt.cpp
            fb/X20AT4222_fbt.h
            fb/X20AT4222_fbt.cpp
            fb/X20DI4653_fbt.h
            fb/X20DI4653_fbt.cpp
            fb/X20DI9371_fbt.h
            fb/X20DI9371_fbt.cpp
            fb/X20DI9372_fbt.h
            fb/X20DI9372_fbt.cpp
            fb/X20DO4623_fbt.h
            fb/X20DO4623_fbt.cpp
            fb/X20DO4649_fbt.h
            fb/X20DO4649_fbt.cpp
            fb/X20DO9321_fbt.h
            fb/X20DO9321_fbt.cpp
            fb/X20DO9322_fbt.h
            fb/X20DO9322_fbt.cpp
            EplXmlReader.h
            EplXmlReader.cpp
            ModuleList.h
            ModuleList.cpp
            ProcessImageMatrix.h
            ProcessImageMatrix.cpp
            startup.cpp
            # object dictionary of the MN (CiA 302-4) and its process image linking
            ${OPLK_BASE_DIR}/apps/common/src/obdcreate/obdcreate.c
            ${OPLK_BASE_DIR}/apps/common/objdicts/CiA302-4_MN/obdpi.c
            ${tinyxml2_SOURCE_DIR}/tinyxml2.cpp
)
target_include_directories(forte-powerlink
                           PRIVATE
                           ${CMAKE_CURRENT_SOURCE_DIR}
                           ${OPLK_BASE_DIR}/apps/common/src
                           ${OPLK_BASE_DIR}/apps/common/objdicts/CiA302-4_MN
                           ${tinyxml2_SOURCE_DIR}
)
set_source_files_properties(${OPLK_BASE_DIR}/apps/common/src/obdcreate/obdcreate.c
                            ${OPLK_BASE_DIR}/apps/common/objdicts/CiA302-4_MN/obdpi.c
                            ${tinyxml2_SOURCE_DIR}/tinyxml2.cpp
                            PROPERTIES SKIP_LINTING ON COMPILE_OPTIONS ${OPLK_NO_WARNINGS}
)
# must match the stack default for an MN (see stack/include/common/defaultcfg.h)
# the object dictionary must contain the objects of all features enabled in the
# stack's oplkcfg.h, the same definitions as used by the openPOWERLINK MN demo
target_compile_definitions(forte-powerlink PRIVATE
    NMT_MAX_NODE_ID=254
    CONFIG_INCLUDE_PDO
    CONFIG_INCLUDE_SDO_ASND
    CONFIG_INCLUDE_CFM
)
if (LINUX)
    target_compile_definitions(forte-powerlink PRIVATE CONFIG_INCLUDE_IP CONFIG_INCLUDE_SDO_UDP)
endif ()
if (WIN32)
    target_compile_definitions(forte-powerlink PRIVATE _CRT_SECURE_NO_WARNINGS)
endif ()
target_link_libraries(forte-powerlink PUBLIC forte-core)
target_link_libraries(forte-powerlink PRIVATE forte-oplkmn)
target_link_libraries(forte PUBLIC $<IF:$<BOOL:${BUILD_SHARED_LIBS}>,forte-powerlink,$<LINK_LIBRARY:WHOLE_ARCHIVE,forte-powerlink>>)

install(TARGETS forte-powerlink forte-oplkmn EXPORT forte-export FILE_SET HEADERS)
