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
# Contact: dreibh@simula.no

CMAKE_MINIMUM_REQUIRED(VERSION 3.12)
SET(BUILD_MAJOR "3")
SET(BUILD_MINOR "0")
SET(BUILD_PATCH "0~alpha0")
STRING(REGEX MATCH "^[0-9]+(\\.[0-9]+)?(\\.[0-9]+)?(\\.[0-9]+)?" CMAKE_COMPAT_VERSION "${BUILD_MAJOR}.${BUILD_MINOR}.${BUILD_PATCH}")
PROJECT(td-system-tools
        VERSION      "${CMAKE_COMPAT_VERSION}"
        LANGUAGES    C CXX
        HOMEPAGE_URL "https://www.nntb.no/~dreibh/system-tools")
SET(PROJECT_SOURCE_URL     "https://github.com/dreibh/system-tools")
SET(PROJECT_BUGTRACKER_URL "https://github.com/dreibh/system-tools/issues")
SET(PROJECT_COPYRIGHT      "Copyright (C) 2013-2027 by Thomas Dreibholz")

SET(CMAKE_C_STANDARD            23)
SET(CMAKE_C_STANDARD_REQUIRED   ON)
SET(CMAKE_C_EXTENSIONS          OFF)

SET(CMAKE_CXX_STANDARD          20)
SET(CMAKE_CXX_STANDARD_REQUIRED ON)
SET(CMAKE_CXX_EXTENSIONS        OFF)


#############################################################################
#### CMAKE INCLUDES                                                      ####
#############################################################################

INCLUDE(CheckCCompilerFlag)
INCLUDE(CheckCSourceCompiles)
INCLUDE(CheckCSourceRuns)
INCLUDE(CheckIncludeFile)
INCLUDE(CheckStructHasMember)
INCLUDE(CheckSymbolExists)
INCLUDE(GNUInstallDirs)


#############################################################################
#### TESTING                                                             ####
#############################################################################

INCLUDE(CTest)


#############################################################################
#### PACKAGING                                                           ####
#############################################################################

SET(CPACK_SOURCE_GENERATOR "TXZ")
SET(CPACK_SOURCE_PACKAGE_FILE_NAME
    "${CMAKE_PROJECT_NAME}-${BUILD_MAJOR}.${BUILD_MINOR}.${BUILD_PATCH}")
SET(CPACK_SOURCE_IGNORE_FILES "\\\\.git;\\\\.swp$;~$;\\\\.\\\\#;/\\\\#")
LIST(APPEND CPACK_SOURCE_IGNORE_FILES "^${PROJECT_SOURCE_DIR}/${CMAKE_PROJECT_NAME}[_-]")
LIST(APPEND CPACK_SOURCE_IGNORE_FILES "\\\\.make$|\\\\.log$|\\\\.pc$")
LIST(APPEND CPACK_SOURCE_IGNORE_FILES "/CMakeCache\\\\.txt$")
LIST(APPEND CPACK_SOURCE_IGNORE_FILES "/(CMakeFiles|CMakeScripts|_CPack_Packages)/")
LIST(APPEND CPACK_SOURCE_IGNORE_FILES "/LC_MESSAGES/|\\\\.pot$|\\\\.merged\\\\.po$|\\\\.g?mo$")
LIST(APPEND CPACK_SOURCE_IGNORE_FILES "/package-version\\\\.h$")
LIST(APPEND CPACK_SOURCE_IGNORE_FILES "/packaging\\\\.conf$")
LIST(APPEND CPACK_SOURCE_IGNORE_FILES "^${PROJECT_SOURCE_DIR}/(po.*/|src.*/|)Makefile$")
LIST(APPEND CPACK_SOURCE_IGNORE_FILES "/(cmake_install|CTestTestfile)\\\\.cmake$")
LIST(APPEND CPACK_SOURCE_IGNORE_FILES "^${PROJECT_SOURCE_DIR}/[^/]*\\\\.cmake$")
LIST(APPEND CPACK_SOURCE_IGNORE_FILES "^${PROJECT_SOURCE_DIR}/DartConfiguration\\\\.tcl$")
LIST(APPEND CPACK_SOURCE_IGNORE_FILES "^${PROJECT_SOURCE_DIR}/Testing/")

# Do not pack configure-time and runtime test artifacts generated under src/*/tests/:
LIST(APPEND CPACK_SOURCE_IGNORE_FILES "^${PROJECT_SOURCE_DIR}/src/[^/]+/tests/mock[-_]")
LIST(APPEND CPACK_SOURCE_IGNORE_FILES "^${PROJECT_SOURCE_DIR}/src/[^/]+/tests/inplace_")
LIST(APPEND CPACK_SOURCE_IGNORE_FILES "^${PROJECT_SOURCE_DIR}/src/[^/]+/tests/out_")
LIST(APPEND CPACK_SOURCE_IGNORE_FILES "^${PROJECT_SOURCE_DIR}/src/[^/]+/tests/run_(multiline|stdin)_.*\\\\.cmake$")
LIST(APPEND CPACK_SOURCE_IGNORE_FILES "^${PROJECT_SOURCE_DIR}/src/[^/]+/tests/(test_bin|mock_pki|conv_run|extract_run|online_certs)(/|$)")
LIST(APPEND CPACK_SOURCE_IGNORE_FILES "^${PROJECT_SOURCE_DIR}/src/[^/]+/tests/(broken_kept|recovery_state_.*)\\\\.txt$")

# Do not pack the example figures used for the README.md documentation
# (need to be in the repository, but are generated by script make-figures).
LIST(APPEND CPACK_SOURCE_IGNORE_FILES "^${PROJECT_SOURCE_DIR}/src/GIMP-Scripts/figures")

INCLUDE(CPack)

ADD_CUSTOM_TARGET(dist COMMAND ${CMAKE_MAKE_PROGRAM} clean package_source)


#############################################################################
#### UNINSTALL                                                           ####
#############################################################################

IF(NOT TARGET uninstall)
   CONFIGURE_FILE(
      "${CMAKE_CURRENT_SOURCE_DIR}/cmake/cmake-uninstall.cmake.in"
      "${CMAKE_CURRENT_BINARY_DIR}/cmake-uninstall.cmake"
      @ONLY)

   ADD_CUSTOM_TARGET(uninstall
      COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_BINARY_DIR}/cmake-uninstall.cmake)
ENDIF()


#############################################################################
#### OS-DEPENDENT                                                        ####
#############################################################################

IF (CMAKE_SYSTEM_NAME MATCHES "Linux")
   MESSAGE(STATUS "${CMAKE_SYSTEM_NAME} supported")
ELSEIF (CMAKE_SYSTEM_NAME MATCHES "FreeBSD")
   MESSAGE(STATUS "${CMAKE_SYSTEM_NAME} supported")
ELSEIF (CMAKE_SYSTEM_NAME MATCHES "NetBSD")
   MESSAGE(STATUS "${CMAKE_SYSTEM_NAME} supported")
   IF(NOT DEFINED CMAKE_INSTALL_RPATH_USE_LINK_PATH)
      SET(CMAKE_INSTALL_RPATH_USE_LINK_PATH ON)
   ENDIF()
   # SET(CMAKE_INSTALL_RPATH "${CMAKE_INSTALL_FULL_LIBDIR}")
ELSEIF (CMAKE_SYSTEM_NAME MATCHES "OpenBSD")
   MESSAGE(STATUS "${CMAKE_SYSTEM_NAME} supported")
ELSEIF (CMAKE_SYSTEM_NAME MATCHES "SunOS")
   MESSAGE(STATUS "${CMAKE_SYSTEM_NAME} supported")
   IF (NOT DEFINED CMAKE_INSTALL_RPATH_USE_LINK_PATH)
      SET(CMAKE_INSTALL_RPATH_USE_LINK_PATH ON)
   ENDIF()
   IF (NOT DEFINED CMAKE_INSTALL_RPATH)
      SET(CMAKE_INSTALL_RPATH "${CMAKE_INSTALL_FULL_LIBDIR}")
   ENDIF()
ELSEIF (CMAKE_SYSTEM_NAME MATCHES "GNU")
   MESSAGE(STATUS "${CMAKE_SYSTEM_NAME} supported")
ELSEIF (CMAKE_SYSTEM_NAME MATCHES "Darwin")
   MESSAGE(STATUS "${CMAKE_SYSTEM_NAME} supported")
   IF (NOT DEFINED CMAKE_INSTALL_RPATH_USE_LINK_PATH)
      SET(CMAKE_INSTALL_RPATH_USE_LINK_PATH ON)
   ENDIF()
   IF (NOT DEFINED CMAKE_INSTALL_RPATH)
      SET(CMAKE_INSTALL_RPATH "${CMAKE_INSTALL_FULL_LIBDIR}")
   ENDIF()
ELSEIF (CMAKE_SYSTEM_NAME MATCHES "Windows")
   MESSAGE(STATUS "${CMAKE_SYSTEM_NAME} supported")
   IF (MSVC)
      ADD_COMPILE_OPTIONS(/utf-8)
   ENDIF()
ELSE()
   MESSAGE(FATAL_ERROR "${CMAKE_SYSTEM_NAME} not supported (yet?)")
ENDIF()


#############################################################################
#### OPTIONS                                                             ####
#############################################################################

OPTION(WITH_STATIC_LIBRARIES           "Build static libraries"              ON)
OPTION(WITH_SHARED_LIBRARIES           "Build shared libraries"              ON)
OPTION(STATIC_BUILD                    "Build statically-linked executables" OFF)

OPTION(WITH_I18N "Build with Internationalization (i18n) support"            ON)

OPTION(WITH_SYSTEM_INFO                "Include System-Info"                 ON)
OPTION(WITH_SYSTEM_INFO_DEFAULT_BANNER "Include System-Info Default Banner"  ON)
OPTION(WITH_SYSTEM_INFO_IN_PROFILES    "Include System-Info in Profiles"     ON)
OPTION(WITH_SYSTEM_INFO_EXAMPLES       "Include System-Info Examples"        ON)

OPTION(WITH_GET_SYSTEM_INFO            "Include get-system-info"             ON)
OPTION(WITH_SYSTEM_MAINTENANCE         "Include System-Maintenance"          ON)
OPTION(WITH_PRINT_UTF8                 "Include Print-UTF8"                  ON)
OPTION(WITH_TEXT_BLOCK                 "Include Text-Block"                  ON)
OPTION(WITH_FINGERPRINT_SSH_KEYS       "Include Fingerprint-SSH-Keys"        ON)
OPTION(WITH_CONFIGURE_GRUB             "Include Configure-GRUB"              ON)
OPTION(WITH_RESET_MACHINE_ID           "Include Reset-Machine-ID"            ON)
OPTION(WITH_TRY_HARD                   "Include Try-Hard"                    ON)
OPTION(WITH_RANDOM_SLEEP               "Include Random-Sleep"                ON)
OPTION(WITH_UNIX_TIMESTAMP_TOOLS       "Include Unix-Timestamp Tools"        ON)
OPTION(WITH_X509_TOOLS                 "Include X.509 Tools"                 ON)
OPTION(WITH_GIMP_SCRIPTS               "Include GIMP-Scripts"                ON)
OPTION(WITH_GIMP_SCRIPTS_EXAMPLES      "Include GIMP-Scripts Examples"       ON)

OPTION(WITH_MISCELLANEOUS_TOOLS        "Include miscellaneous tools"         OFF)

OPTION(WITH_LIBSYSTEMINFO              "Build System-Info Library (libsysteminfo)"               OFF)
OPTION(WITH_LIBDISPLAYWIDTH            "Build Display Width Library (libdisplaywidth)"           OFF)
OPTION(WITH_LIBPROPERTYFORMATTER       "Build Property Formatter Library (libpropertyformatter)" OFF)

IF (WITH_SYSTEM_INFO AND NOT WITH_PRINT_UTF8)
   MESSAGE(FATAL_ERROR "WITH_SYSTEM_INFO requires WITH_PRINT_UTF8!")
ENDIF()
IF (WITH_SYSTEM_INFO_IN_PROFILES AND NOT WITH_SYSTEM_INFO)
   MESSAGE(FATAL_ERROR "WITH_SYSTEM_INFO_IN_PROFILES requires WITH_SYSTEM_INFO!")
ENDIF()
IF (WITH_SYSTEM_INFO_DEFAULT_BANNER AND NOT WITH_SYSTEM_INFO)
   MESSAGE(FATAL_ERROR "WITH_SYSTEM_INFO_DEFAULT_BANNER requires WITH_SYSTEM_INFO!")
ENDIF()
IF (WITH_SYSTEM_INFO_EXAMPLES AND NOT WITH_SYSTEM_INFO)
   MESSAGE(FATAL_ERROR "WITH_SYSTEM_INFO_EXAMPLES requires WITH_SYSTEM_INFO!")
ENDIF()
IF (WITH_SYSTEM_INFO)
   SET(WITH_LIBSYSTEMINFO        ON)
   SET(WITH_LIBPROPERTYFORMATTER ON)
ENDIF()
IF (WITH_GET_SYSTEM_INFO)
   SET(WITH_LIBSYSTEMINFO ON)
ENDIF()
IF (WITH_LIBPROPERTYFORMATTER)
   SET(WITH_LIBDISPLAYWIDTH ON)
ENDIF()
IF (WITH_PRINT_UTF8)
   SET(WITH_LIBDISPLAYWIDTH ON)
ENDIF()
IF (WITH_X509_TOOLS)
   SET(WITH_LIBPROPERTYFORMATTER ON)
ENDIF()

IF (WITH_TRY_HARD AND NOT WITH_RANDOM_SLEEP)
   MESSAGE(FATAL_ERROR "WITH_TRY_HARD requires WITH_RANDOM_SLEEP!")
ENDIF()

IF (WITH_X509_TOOLS AND NOT (WITH_PRINT_UTF8 AND WITH_TEXT_BLOCK))
   MESSAGE(FATAL_ERROR "WITH_X509_TOOLS requires WITH_PRINT_UTF8 and WITH_TEXT_BLOCK!")
ENDIF()

IF (WITH_GIMP_SCRIPTS_EXAMPLES AND NOT WITH_GIMP_SCRIPTS)
   MESSAGE(FATAL_ERROR "WITH_GIMP_SCRIPTS_EXAMPLES requires WITH_GIMP_SCRIPTS!")
ENDIF()

IF (WITH_LIBSYSTEMINFO OR WITH_LIBDISPLAYWIDTH OR WITH_LIBPROPERTYFORMATTER)
   IF ((NOT WITH_STATIC_LIBRARIES) AND (NOT WITH_SHARED_LIBRARIES))
      MESSAGE(FATAL_ERROR "Static (WITH_STATIC_LIBRARIES) or shared (WITH_SHARED_LIBRARIES) libraries must be enabled!")
   ENDIF()
   IF (STATIC_BUILD AND NOT WITH_STATIC_LIBRARIES)
      MESSAGE(FATAL_ERROR "STATIC_BUILD requires WITH_STATIC_LIBRARIES!")
   ENDIF()
ENDIF()


#############################################################################
#### CHECKS                                                              ####
#############################################################################

CHECK_C_SOURCE_COMPILES("
#include <stddef.h>
int main(void) {
   void *ptr = nullptr;
   (void)ptr;
   return 0;
}
" HAVE_C23_NULLPTR)
IF(HAVE_C23_NULLPTR)
   ADD_DEFINITIONS(-DHAVE_C23_NULLPTR)
ENDIF()


#############################################################################
#### LIBRARIES                                                           ####
#############################################################################

# ====== Libraries on Solaris ===============================================
IF (CMAKE_SYSTEM_NAME MATCHES "SunOS")
   FIND_LIBRARY(SOCKET_LIBRARY socket REQUIRED)
   FIND_LIBRARY(NSL_LIBRARY    nsl    REQUIRED)
   FIND_LIBRARY(KSTAT_LIBRARY  kstat  REQUIRED)
ENDIF()

# ====== Linux: SystemD support =============================================
IF (CMAKE_SYSTEM_NAME MATCHES "Linux")
   FIND_LIBRARY(SYSTEMD_LIBRARY systemd)
   FIND_PATH(SYSTEMD_INCLUDE_DIR NAMES systemd/sd-login.h)
   IF (NOT SYSTEMD_LIBRARY AND NOT SYSTEMD_INCLUDE_DIR)
      MESSAGE(STATUS "No SystemD library found -> building without SystemD support!")
      SET(SYSTEMD_LIBRARY     "")
      SET(SYSTEMD_INCLUDE_DIR "")
   ELSE()
      IF (SYSTEMD_LIBRARY AND SYSTEMD_INCLUDE_DIR)
         MESSAGE(STATUS "SystemD library found:")
         MESSAGE(STATUS " SYSTEMD_LIBRARY:     ${SYSTEMD_LIBRARY}")
         MESSAGE(STATUS " SYSTEMD_INCLUDE_DIR: ${SYSTEMD_INCLUDE_DIR}")
         ADD_DEFINITIONS(-DENABLE_SYSTEMD)
      ELSE()
         MESSAGE(FATAL_ERROR
                 "Cannot find SystemD library! Try:\n"
                 " * Ubuntu/Debian: sudo apt install -y libsystemd-dev\n"
                 " * Fedora:        sudo dnf install -y systemd-devel\n"
                 " * OpenSUSE:      sudo zypper install -y systemd-devel\n")
      ENDIF()
   ENDIF()
ENDIF()

# ====== Windows: libgetopt =================================================
IF (WIN32)
   FIND_PATH(GETOPT_INCLUDE_DIR NAMES getopt.h)
   FIND_LIBRARY(GETOPT_LIBRARY NAMES getopt libgetopt)
   IF ((GETOPT_LIBRARY) AND (GETOPT_INCLUDE_DIR))
      ADD_DEFINITIONS(-DHAVE_LIBGETOPT)
      MESSAGE(STATUS "Getopt library found:")
      MESSAGE(STATUS " GETOPT_LIBRARY:     ${GETOPT_LIBRARY}")
      MESSAGE(STATUS " GETOPT_INCLUDE_DIR: ${GETOPT_INCLUDE_DIR}")
   ELSE()
      MESSAGE(FATAL_ERROR
              "Cannot find Getopt library! Try:\n"
              " * Windows: vcpkg install getopt:x64-windows")
   ENDIF()
ENDIF()

# ====== OpenSSL support for X.509 Tools ====================================
IF (WITH_X509_TOOLS)
   IF ((CMAKE_SYSTEM_NAME MATCHES "SunOS") AND (NOT OPENSSL_ROOT_DIR))
      SET(OPENSSL_ROOT_DIR "/usr/openssl/3")
   ENDIF()
   FIND_PACKAGE(OpenSSL 1.1.1)
   IF (OPENSSL_FOUND)
      MESSAGE(STATUS "OpenSSL support found:")
      MESSAGE(STATUS " OPENSSL_INCLUDE_DIR:     ${OPENSSL_INCLUDE_DIR}")
      MESSAGE(STATUS " OPENSSL_CRYPTO_LIBRARY:  ${OPENSSL_CRYPTO_LIBRARY}")
      MESSAGE(STATUS " Version:                 ${OPENSSL_VERSION}")
   ELSE()
      MESSAGE(FATAL_ERROR
              "Cannot find OpenSSL support! Try:\n"
              " * Ubuntu/Debian: sudo apt install -y libssl-dev\n"
              " * Fedora:        sudo dnf install -y openssl-devel\n"
              " * OpenSUSE:      sudo zypper install -y libopenssl-devel\n"
              " * Alpine:        sudo apk add openssl-dev\n"
              " * FreeBSD:       (included in base system)\n"
              " * NetBSD:        (included in base system)\n"
              " * OpenBSD:       (included in base system — LibreSSL)\n"
              " * Solaris:       sudo pkg install library/security/openssl-3\n"
              " * Apple:         brew install openssl@3\n"
              " * Windows:       vcpkg install openssl:x64-windows\n")
   ENDIF()
ENDIF()


#############################################################################
#### INTERNATIONALISATION (I18N)                                         ####
#############################################################################

IF (WITH_I18N)
   FIND_PACKAGE(Intl)
   IF (Intl_FOUND)
      MESSAGE(STATUS "Internationalization (i18n) support found:")
      MESSAGE(STATUS " Intl_INCLUDE_DIRS: ${Intl_INCLUDE_DIRS}")
      MESSAGE(STATUS " Intl_LIBRARIES:    ${Intl_LIBRARIES}")
      MESSAGE(STATUS " Version:           ${Intl_VERSION}")
   ELSE()
      MESSAGE(FATAL_ERROR
            "Cannot find Internationalization (i18n) support! Try:\n"
            " * Ubuntu/Debian: sudo apt install -y gettext libc6-dev\n"
            " * Fedora:        sudo dnf install -y gettext-devel\n"
            " * OpenSUSE:      sudo zypper install -y gettext-devel\n"
            " * Alpine:        sudo apk add gettext-dev\n"
            " * FreeBSD:       sudo pkg install -y gettext\n"
            " * NetBSD:        sudo pkgin -y install gettext\n"
            " * OpenBSD:       sudo pkg_add gettext-runtime gettext-tools\n"
            " * Solaris:       sudo pkg install gnu-gettext\n"
            " * Apple:         brew install gettext\n"
            " * Windows:       vcpkg install gettext[core,tools]:x64-windows\n")
   ENDIF()

   FIND_PROGRAM(XGETTEXT xgettext HINTS /usr/pkg/bin /usr/gnu/bin /opt/homebrew/opt/gettext/bin /usr/local/opt/gettext/bin)
   FIND_PROGRAM(MSGMERGE msgmerge HINTS /usr/pkg/bin /usr/gnu/bin /opt/homebrew/opt/gettext/bin /usr/local/opt/gettext/bin)
   FIND_PROGRAM(MSGFMT   msgfmt   HINTS /usr/pkg/bin /usr/gnu/bin /opt/homebrew/opt/gettext/bin /usr/local/opt/gettext/bin)

   IF (XGETTEXT AND MSGMERGE AND MSGFMT)
      MESSAGE(STATUS "GNU gettext support found:")

      EXECUTE_PROCESS(COMMAND ${XGETTEXT} --version
                      OUTPUT_VARIABLE XGETTEXT_OUTPUT
                      ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
      STRING(REGEX MATCH "([0-9]+\\.[0-9]+\\.[0-9]+|[0-9]+\\.[0-9]+)" XGETTEXT_VERSION "${XGETTEXT_OUTPUT}")

      EXECUTE_PROCESS(COMMAND ${MSGMERGE} --version
                      OUTPUT_VARIABLE MSGMERGE_OUTPUT
                      ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
      STRING(REGEX MATCH "([0-9]+\\.[0-9]+\\.[0-9]+|[0-9]+\\.[0-9]+)" MSGMERGE_VERSION "${MSGMERGE_OUTPUT}")

      EXECUTE_PROCESS(COMMAND ${MSGFMT} --version
                      OUTPUT_VARIABLE MSGFMT_OUTPUT
                      ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
      STRING(REGEX MATCH "([0-9]+\\.[0-9]+\\.[0-9]+|[0-9]+\\.[0-9]+)" MSGFMT_VERSION "${MSGFMT_OUTPUT}")

      MESSAGE(STATUS " xgettext: ${XGETTEXT} (version ${XGETTEXT_VERSION})")
      MESSAGE(STATUS " msgmerge: ${MSGMERGE} (version ${MSGMERGE_VERSION})")
      MESSAGE(STATUS " msgfmt:   ${MSGFMT} (version ${MSGFMT_VERSION})")
   ENDIF()

   SET(GETTEXT_MIN_VERSION 0.19)
   IF ((NOT XGETTEXT) OR (NOT MSGMERGE) OR (NOT MSGFMT)       OR
       (XGETTEXT_VERSION VERSION_LESS ${GETTEXT_MIN_VERSION}) OR
       (MSGMERGE_VERSION VERSION_LESS ${GETTEXT_MIN_VERSION}) OR
       (MSGFMT_VERSION   VERSION_LESS ${GETTEXT_MIN_VERSION}))
      MESSAGE(FATAL_ERROR
              "Cannot find gettext tools >= ${GETTEXT_MIN_VERSION}! Try:\n"
              " * Ubuntu/Debian: sudo apt install -y gettext libc6-dev\n"
              " * Fedora:        sudo dnf install -y gettext-devel\n"
              " * OpenSUSE:      sudo zypper install -y gettext-devel\n"
              " * Alpine:        sudo apk add gettext-dev\n"
              " * FreeBSD:       sudo pkg install -y gettext\n"
              " * NetBSD:        sudo pkgin -y install gettext\n"
              " * OpenBSD:       sudo pkg_add gettext-runtime gettext-tools\n"
              " * Solaris:       sudo pkg install gnu-gettext\n"
              " * Apple:         brew install gettext\n"
              " * Windows:       vcpkg install gettext[core,tools]:x64-windows\n")
   ENDIF()

   ADD_DEFINITIONS(-DENABLE_NLS)
ENDIF()


#############################################################################
#### SUBDIRECTORIES                                                      ####
#############################################################################

ADD_SUBDIRECTORY(src)

IF (WITH_I18N)
   ADD_SUBDIRECTORY(po)
ENDIF()
