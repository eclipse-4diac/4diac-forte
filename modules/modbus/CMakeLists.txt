#############################################################################
# Copyright (c) 2026 Meisterschulen am Ostbahnhof
#
# This program and the accompanying materials are made available under the
# terms of the Eclipse Public License 2.0 which is available at
# http://www.eclipse.org/legal/epl-2.0.
#
# SPDX-License-Identifier: EPL-2.0
#############################################################################

option(FORTE_MODULE_MODBUS "Modbus helper functions" OFF)

if (NOT FORTE_MODULE_MODBUS)
    return()
endif ()

add_library(forte-modbus)
target_link_libraries(forte-modbus PUBLIC forte-core)
target_link_libraries(forte PUBLIC $<IF:$<BOOL:${BUILD_SHARED_LIBS}>,forte-modbus,$<LINK_LIBRARY:WHOLE_ARCHIVE,forte-modbus>>)

add_subdirectory(include)
add_subdirectory(src)

install(TARGETS forte-modbus EXPORT forte-export FILE_SET HEADERS)
