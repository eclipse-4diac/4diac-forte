#############################################################################
# Copyright (c) 2026 Meisterschulen am Ostbahnhof
#
# This program and the accompanying materials are made available under the
# terms of the Eclipse Public License 2.0 which is available at
# http://www.eclipse.org/legal/epl-2.0.
#
# SPDX-License-Identifier: EPL-2.0
#############################################################################

target_sources(forte-modbus PUBLIC
        FILE_SET HEADERS
        FILES
        F_ModbusCreateAddress_fct.h
        F_ModbusCreateRtuId_fct.h
        F_ModbusCreateTcpId_fct.h
)
