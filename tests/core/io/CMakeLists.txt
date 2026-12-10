#*******************************************************************************
# Copyright (c) 2026 Malte Grave
# This program and the accompanying materials are made available under the
# terms of the Eclipse Public License 2.0 which is available at
# http://www.eclipse.org/legal/epl-2.0.
#
# SPDX-License-Identifier: EPL-2.0
#
# Contributors:
#    Malte Grave - initial API and implementation
#    Thomas Oellinger - IO mapper tests
# *******************************************************************************/

if (NOT FORTE_IO)
     return()
 endif ()

forte_test_add_sourcefile_cpp(ioconfigfbcontrollertests.cpp)
forte_test_add_sourcefile_cpp(iomastermultitests.cpp)
forte_test_add_sourcefile_cpp(io_mapper_direction_tests.cpp)
forte_test_add_sourcefile_cpp(io_mapper_tests.cpp)
