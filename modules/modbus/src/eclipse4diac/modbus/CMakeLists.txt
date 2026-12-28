#############################################################################
# Copyright (c) 2026 Meisterschulen am Ostbahnhof
#
# This program and the accompanying materials are made available under the
# terms of the Eclipse Public License 2.0 which is available at
# http://www.eclipse.org/legal/epl-2.0.
#
# SPDX-License-Identifier: EPL-2.0
#############################################################################

target_sources(forte-modbus PRIVATE
        F_ModbusCreateAddress_fct.cpp
        F_ModbusCreateRtuId_fct.cpp
        F_ModbusCreateTcpId_fct.cpp
)
