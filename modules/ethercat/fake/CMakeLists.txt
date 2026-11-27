#*******************************************************************************
# Copyright (c) 2026 MSR Software GmbH
#
# This program and the accompanying materials are made available under the
# terms of the Eclipse Public License 2.0 which is available at
# http://www.eclipse.org/legal/epl-2.0.
#
# SPDX-License-Identifier: EPL-2.0 AND CC0-1.0
#
# AI Disclosure: This file was largely generated with Anthropic Claude.
# The AI-generated portions are made available under CC0-1.0.
#
# Contributors:
#   Moritz Pflaum - initial implementation
#*******************************************************************************

# ############################################################################
# forte-fakeethercat: runs FORTE against EtherLab FakeEtherCAT
# ############################################################################

if (NOT FORTE_BUILD_EXECUTABLE)
    message(FATAL_ERROR "FORTE_MODULE_ETHERCAT_FAKE needs FORTE_BUILD_EXECUTABLE")
endif ()

include(GNUInstallDirs)

find_library(FORTE_FAKE_ETHERCAT_LIBRARY NAMES libfakeethercat.so.1
             DOC "libfakeethercat.so.1 of EtherLab FakeEtherCAT, used by forte-fakeethercat")
if (NOT FORTE_FAKE_ETHERCAT_LIBRARY)
    message(FATAL_ERROR
            "FORTE_MODULE_ETHERCAT_FAKE needs libfakeethercat.so.1 (EtherLab FakeEtherCAT, e.g. the package "
            "libfakeethercat). Install it, set FORTE_FAKE_ETHERCAT_LIBRARY, or turn FORTE_MODULE_ETHERCAT_FAKE off.")
endif ()
message(STATUS "forte-fakeethercat: using ${FORTE_FAKE_ETHERCAT_LIBRARY}")

# The launcher puts a folder in front of LD_LIBRARY_PATH that holds only libethercat.so.1 -> libfakeethercat.so.1,
# so the loader never loads the real libethercat. Build tree: folder next to forte; install: under the libdir.
set(FORTE_FAKE_ETHERCAT_LIBDIR fake-ethercat)
configure_file(forte-fakeethercat.in launcher-build/forte-fakeethercat @ONLY
               FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)

file(RELATIVE_PATH FORTE_FAKE_ETHERCAT_LIBDIR ${CMAKE_INSTALL_FULL_BINDIR}
     ${CMAKE_INSTALL_FULL_LIBDIR}/forte/fake-ethercat)
configure_file(forte-fakeethercat.in launcher-install/forte-fakeethercat @ONLY
               FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)

set(forteDir $<TARGET_FILE_DIR:forte>)
add_custom_target(forte-fakeethercat ALL
                  COMMAND ${CMAKE_COMMAND} -E make_directory ${forteDir}/fake-ethercat
                  COMMAND ${CMAKE_COMMAND} -E create_symlink ${FORTE_FAKE_ETHERCAT_LIBRARY}
                          ${forteDir}/fake-ethercat/libethercat.so.1
                  COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_BINARY_DIR}/launcher-build/forte-fakeethercat
                          ${forteDir}/forte-fakeethercat
                  COMMENT "forte-fakeethercat next to forte"
                  VERBATIM)
add_dependencies(forte forte-fakeethercat)

install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/launcher-install/forte-fakeethercat TYPE BIN)
install(CODE "
  set(fakeDir \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/forte/fake-ethercat\")
  message(STATUS \"Installing: \${fakeDir}/libethercat.so.1 -> ${FORTE_FAKE_ETHERCAT_LIBRARY}\")
  file(MAKE_DIRECTORY \"\${fakeDir}\")
  file(CREATE_LINK \"${FORTE_FAKE_ETHERCAT_LIBRARY}\" \"\${fakeDir}/libethercat.so.1\" SYMBOLIC)
")
