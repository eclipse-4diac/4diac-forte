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

target_sources(forte-core PUBLIC
    FILE_SET HEADERS
    FILES
        forte_sem.h
        forte_sync.h
        forte_thread.h
        sockhand.h
        zephyrtiha.h
)
