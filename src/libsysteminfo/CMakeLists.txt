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
# System-Info Library
# Copyright (C) 2024-2027 by Thomas Dreibholz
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


SET(libsysteminfo_headers libsysteminfo.h)
SET(libsysteminfo_sources
   libsysteminfo-battery.cc
   libsysteminfo-management.cc
   libsysteminfo-memory.cc
   libsysteminfo-network.cc
   libsysteminfo-os.cc
   libsysteminfo-storage.cc
   libsysteminfo-system.cc
   libsysteminfo-user.cc
)

INSTALL(FILES       ${libsysteminfo_headers}
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

# --- Assemble library dependencies -----------------------------------------
SET(libsysteminfo_dependencies
   ${SYSTEMD_LIBRARY}
   ${Intl_LIBRARIES}
   ${SOCKET_LIBRARY}
   ${NSL_LIBRARY}
   ${KSTAT_LIBRARY}
)
IF (APPLE)
   LIST(APPEND libsysteminfo_dependencies
        "-framework IOKit"
        "-framework CoreFoundation")
ELSEIF (WIN32)
   LIST(APPEND libsysteminfo_dependencies ws2_32 iphlpapi wtsapi32 psapi)
ENDIF()

# --- Library targets -------------------------------------------------------
IF (WITH_STATIC_LIBRARIES)
   ADD_LIBRARY(libsysteminfo-static STATIC ${libsysteminfo_sources})
ENDIF()
IF (WITH_SHARED_LIBRARIES)
   ADD_LIBRARY(libsysteminfo-shared SHARED ${libsysteminfo_sources})
ENDIF()

FOREACH(TYPE shared;static)
   IF ( (("${TYPE}" STREQUAL "static") AND (WITH_STATIC_LIBRARIES)) OR
        (("${TYPE}" STREQUAL "shared") AND (WITH_SHARED_LIBRARIES)) )
      SET_TARGET_PROPERTIES(libsysteminfo-${TYPE} PROPERTIES
         OUTPUT_NAME                systeminfo
         CLEAN_DIRECT_OUTPUT        1
         VERSION                    ${PROJECT_VERSION}
         SOVERSION                  ${PROJECT_VERSION_MAJOR}
         WINDOWS_EXPORT_ALL_SYMBOLS ON
      )
      IF (MSVC)
         SET_TARGET_PROPERTIES(libsysteminfo-${TYPE} PROPERTIES
            COMPILE_PDB_NAME "systeminfo-${TYPE}"
         )
         IF ("${TYPE}" STREQUAL "static")
            SET_TARGET_PROPERTIES(libsysteminfo-${TYPE} PROPERTIES
               ARCHIVE_OUTPUT_NAME "systeminfo-static"
            )
         ENDIF()
      ENDIF()

      TARGET_COMPILE_DEFINITIONS(libsysteminfo-${TYPE} PRIVATE _FILE_OFFSET_BITS=64 _TIME_BITS=64)
      TARGET_INCLUDE_DIRECTORIES(libsysteminfo-${TYPE}
                                 PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}
                                 PRIVATE ${SYSTEMD_INCLUDE_DIR})
      IF (NOT MSVC)
         TARGET_COMPILE_OPTIONS(libsysteminfo-${TYPE} PRIVATE -Wall -Wextra -Wpedantic -Wsign-conversion)
      ELSE()
         TARGET_COMPILE_OPTIONS(libsysteminfo-${TYPE} PRIVATE /W4)
      ENDIF()

      TARGET_LINK_LIBRARIES(libsysteminfo-${TYPE} PRIVATE ${libsysteminfo_dependencies})

      INSTALL(TARGETS             libsysteminfo-${TYPE}
              RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
              ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
              LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
   ENDIF()
ENDFOREACH()

# --- Generate pkg-config metadata ------------------------------------------
SET(PC_LIBS_PRIVATE "")
FOREACH(dependency ${libsysteminfo_dependencies})
   IF (dependency MATCHES "^-")
      STRING(APPEND PC_LIBS_PRIVATE " ${dependency}")
   ELSEIF (IS_ABSOLUTE "${dependency}")
      GET_FILENAME_COMPONENT(_dep_name "${dependency}" NAME)
      IF (_dep_name MATCHES "^lib(.+)\\.dll\\.a$")
         STRING(APPEND PC_LIBS_PRIVATE " -l${CMAKE_MATCH_1}")
      ELSEIF (_dep_name MATCHES "^lib(.+)\\.(so|a|dylib)(\\.[0-9]+)*$")
         STRING(APPEND PC_LIBS_PRIVATE " -l${CMAKE_MATCH_1}")
      ELSE()
         STRING(APPEND PC_LIBS_PRIVATE " ${dependency}")
      ENDIF()
   ELSE()
      STRING(APPEND PC_LIBS_PRIVATE " -l${dependency}")
   ENDIF()
ENDFOREACH()
STRING(STRIP "${PC_LIBS_PRIVATE}" PC_LIBS_PRIVATE)

CONFIGURE_FILE(
   ${CMAKE_CURRENT_SOURCE_DIR}/libsysteminfo.pc.in
   ${CMAKE_CURRENT_BINARY_DIR}/libsysteminfo.pc
   @ONLY
)
INSTALL(FILES       ${CMAKE_CURRENT_BINARY_DIR}/libsysteminfo.pc
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
