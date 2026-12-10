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
# Copyright (C) 2013-2027 by Thomas Dreibholz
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

IF (STATIC_BUILD OR NOT WITH_SHARED_LIBRARIES)
   SET(libraryType static)
ELSE()
   SET(libraryType shared)
ENDIF()

ADD_EXECUTABLE(print-utf8 print-utf8.cc)
TARGET_COMPILE_DEFINITIONS(print-utf8 PRIVATE _FILE_OFFSET_BITS=64 _TIME_BITS=64)
TARGET_INCLUDE_DIRECTORIES(print-utf8 PRIVATE
                           ${GETOPT_INCLUDE_DIR}
                           ${Intl_INCLUDE_DIRS})
TARGET_LINK_LIBRARIES(print-utf8 PRIVATE
                      libdisplaywidth-${libraryType}
                      ${Intl_LIBRARIES}
                      ${GETOPT_LIBRARY})
IF(NOT MSVC)
   TARGET_COMPILE_OPTIONS(print-utf8 PRIVATE -Wall -Wextra -Wpedantic -Wsign-conversion)
ELSE()
   TARGET_COMPILE_OPTIONS(print-utf8 PRIVATE /W4)
ENDIF()
INSTALL(TARGETS print-utf8 DESTINATION ${CMAKE_INSTALL_BINDIR})
INSTALL(FILES print-utf8.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
INSTALL(FILES              print-utf8.bash-completion
        DESTINATION        ${CMAKE_INSTALL_DATADIR}/bash-completion/completions
        RENAME             print-utf8)


ADD_EXECUTABLE(cls cls.c)
IF(NOT MSVC)
   TARGET_COMPILE_OPTIONS(cls PRIVATE -Wall -Wextra -Wpedantic -Wsign-conversion)
ELSE()
   TARGET_COMPILE_OPTIONS(cls PRIVATE /W4)
ENDIF()
INSTALL(TARGETS cls   DESTINATION ${CMAKE_INSTALL_BINDIR})
INSTALL(FILES   cls.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)


#############################################################################
#### TESTING                                                             ####
#############################################################################

IF (BUILD_TESTING)
   ADD_SUBDIRECTORY(tests)
ENDIF()
