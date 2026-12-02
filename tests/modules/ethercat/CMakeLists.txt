#*******************************************************************************
# Copyright (c) 2026 MSR Software GmbH
# This program and the accompanying materials are made available under the
# terms of the Eclipse Public License 2.0 which is available at
# http://www.eclipse.org/legal/epl-2.0.
#
# SPDX-License-Identifier: EPL-2.0
#
# Contributors:
#    Tim Grocki - initial API and implementation
# *******************************************************************************/

#############################################################################
# Tests for the EtherCAT module
#############################################################################

forte_test_add_sourcefile_cpp(ECController_tester.cpp)
forte_test_add_sourcefile_cpp(ec_model_tester.cpp)
forte_test_add_sourcefile_cpp(ec_device_handle_tester.cpp)
