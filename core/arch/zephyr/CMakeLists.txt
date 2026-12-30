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

forte_register_architecture(Zephyr)

if(NOT "${FORTE_ARCHITECTURE}" STREQUAL "Zephyr")
    return()
endif()

set(FORTE_LOGLEVEL "LOGERROR" CACHE STRING "Loglevel to use")
set(FORTE_ZEPHYR_INCLUDES "" CACHE STRING "Folders to include from the Zephyr OS")

if(FORTE_ZEPHYR_INCLUDES)
    target_include_directories(forte-core SYSTEM PRIVATE ${FORTE_ZEPHYR_INCLUDES})
endif()

add_subdirectory(include)
add_subdirectory(src)
