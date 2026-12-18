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

target_sources(forte-core PRIVATE
    forte_architecture_time.cpp
    forte_sem.cpp
    forte_sync.cpp
    forte_thread.cpp
    zephyrtiha.cpp
    zephyrforte_fileio.cpp
    ../../common/src/forte_specific_architecture.cpp
    ../../common/src/genforte_printer.cpp
)

set_property(TARGET forte-core APPEND PROPERTY FORTE_TIMER_HANDLERS "forte::arch::CZephyrTimerHandler:forte/arch/zephyrtiha.h")

if(FORTE_COM_ETH)
    target_sources(forte-core PRIVATE
        ../../common/src/fdselecthand.cpp
        ../../common/src/bsdsocketinterf.cpp
        sockhand.cpp
    )
    set_property(TARGET forte-core APPEND PROPERTY FORTE_HANDLERS "forte::arch::CFDSelectHandler:forte/arch/sockhand.h")
endif()

if(FORTE_MODULE_WDT)
    target_sources(forte-core PRIVATE wdt_backend.cpp)
endif()
