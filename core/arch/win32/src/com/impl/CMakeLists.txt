#############################################################################
# Copyright (c) 2025 Martin Erich Jobst
#
# This program and the accompanying materials are made available under the
# terms of the Eclipse Public License 2.0 which is available at
# http://www.eclipse.org/legal/epl-2.0.
#
# SPDX-License-Identifier: EPL-2.0
#
# Contributors:
#    Martin Erich Jobst
#      - initial API and implementation and/or initial documentation
#############################################################################

if (NOT FORTE_COM_ETH)
    return()
endif ()

set(FORTE_UDP_LATEST_DRAIN_LIMIT
        "64"
        CACHE STRING "Maximum number of datagrams drained by a UDP latest poll"
)
mark_as_advanced(FORTE_UDP_LATEST_DRAIN_LIMIT)
if (NOT "${FORTE_UDP_LATEST_DRAIN_LIMIT}" MATCHES "^[1-9][0-9]*$"
        OR FORTE_UDP_LATEST_DRAIN_LIMIT LESS 2
        OR FORTE_UDP_LATEST_DRAIN_LIMIT GREATER 65535)
    message(FATAL_ERROR "FORTE_UDP_LATEST_DRAIN_LIMIT must be an integer between 2 and 65535")
endif ()

configure_file(com_impl_config.h.in
        "${CMAKE_CURRENT_BINARY_DIR}/com_impl_config.h"
)
target_include_directories(forte-core PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

target_sources(forte-core PRIVATE
        net.cpp
        net.h
        socket.cpp
        socket.h
        tcp.cpp
        tcp.h
        tcp_parallel.cpp
        tcp_parallel.h
        tcp_listen.cpp
        tcp_listen.h
        udp.cpp
        udp.h
        udp_latest.cpp
        udp_latest.h
        udp_listen.cpp
        udp_listen.h
        udp_listen_latest.cpp
        udp_listen_latest.h
)
