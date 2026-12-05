# ==========================================================================
#         ____            _                     _____           _
#        / ___| _   _ ___| |_ ___ _ __ ___     |_   _|__   ___ | |___
#        \___ \| | | / __| __/ _ \ '_ ` _ \ _____| |/ _ \ / _ \| / __|
#         ___) | |_| \__ \ ||  __/ | | | | |_____| | (_) | (_) | \__ \
#        |____/ \__, |___/\__\___|_| |_| |_|     |_|\___/ \___/|_|___/
#               |___/
#                             --- System-Tools ---
#                  https://www.nntb.no/~dreibh/system-tools/
# ==========================================================================
#
# System-Tools
# Copyright (C) 2013-2026 by Thomas Dreibholz
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <http://www.gnu.org/licenses/>.
#
# Contact: thomas.dreibholz@gmail.com


#############################################################################
#### PROGRAMS                                                            ####
#############################################################################

ADD_EXECUTABLE(text-block text-block.cc)
TARGET_COMPILE_DEFINITIONS(text-block PRIVATE _FILE_OFFSET_BITS=64 _TIME_BITS=64)
TARGET_INCLUDE_DIRECTORIES(text-block PRIVATE
                           ${GETOPT_INCLUDE_DIR}
                           ${Intl_INCLUDE_DIRS})
TARGET_LINK_LIBRARIES(text-block ${GETOPT_LIBRARY} ${Intl_LIBRARIES})
IF(NOT MSVC)
   TARGET_COMPILE_OPTIONS(text-block PRIVATE -Wall -Wextra -Wpedantic -Wsign-conversion)
ELSE()
   TARGET_COMPILE_OPTIONS(text-block PRIVATE /W4)
ENDIF()
IF (CMAKE_VERSION VERSION_GREATER_EQUAL "3.25" AND "cxx_std_26" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
   SET_TARGET_PROPERTIES(text-block PROPERTIES
      CXX_STANDARD          26
      CXX_STANDARD_REQUIRED ON
      CXX_EXTENSIONS        OFF
   )
ELSE()
   SET_TARGET_PROPERTIES(text-block PROPERTIES
      CXX_STANDARD          23
      CXX_STANDARD_REQUIRED ON
      CXX_EXTENSIONS        OFF
   )
ENDIF()
INSTALL(TARGETS     text-block   DESTINATION ${CMAKE_INSTALL_BINDIR})
INSTALL(FILES       text-block.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
INSTALL(FILES       text-block.bash-completion
        DESTINATION ${CMAKE_INSTALL_DATADIR}/bash-completion/completions
        RENAME      text-block)


#############################################################################
#### EXAMPLES                                                            ####
#############################################################################

INSTALL(FILES text-block-tests/example1.txt
              text-block-tests/example2.txt
              text-block-tests/insert.txt
              text-block-tests/numbers.txt
        DESTINATION ${CMAKE_INSTALL_DATADIR}/text-block)


#############################################################################
#### TESTING                                                             ####
#############################################################################

IF (BUILD_TESTING)
   ADD_SUBDIRECTORY(tests)
ENDIF()
