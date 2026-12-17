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
#    Tim Grocki - add device_handle_update_mutex_test
# *******************************************************************************/

#############################################################################
# Tests for the EtherCAT module
#############################################################################

forte_test_add_sourcefile_cpp(ECController_tester.cpp)
forte_test_add_sourcefile_cpp(drop_handles_test.cpp)
forte_test_add_sourcefile_cpp(device_handle_update_mutex_test.cpp)
forte_test_add_sourcefile_cpp(ECUpdateInterval_tester.cpp)
forte_test_add_sourcefile_cpp(create_io_handle_test.cpp)
forte_test_add_sourcefile_cpp(ec_config_struct_names_test.cpp)
forte_test_add_sourcefile_cpp(ECParentDevice_tester.cpp)
forte_test_add_sourcefile_cpp(ec_model_tester.cpp)
forte_test_add_sourcefile_cpp(ec_device_handle_tester.cpp)
forte_test_add_sourcefile_cpp(esi_catalog_vendor_key_test.cpp)

forte_test_add_inc_directories(${CMAKE_SOURCE_DIR}/modules/ethercat/utils)
forte_test_add_link_library(tinyxml)
