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
# Fingerprint-SSH-Keys Test Suite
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

SET(TEST_LOCALE_DIR "${CMAKE_BINARY_DIR}/po")

# Find bash interpreter for cross-platform script execution.
# On Windows, prefer MSYS2's /usr/bin/bash.exe over Git for Windows' bash.exe
# (avoiding cross-msys-2.0.dll console mode resets) and avoid the WSL launcher
# stub in C:/Windows/System32/bash.exe.
IF(WIN32)
   SET(_MSYS2_BASH_HINTS)
   IF(DEFINED ENV{MSYSTEM_PREFIX} AND NOT "$ENV{MSYSTEM_PREFIX}" STREQUAL "")
      LIST(APPEND _MSYS2_BASH_HINTS
         "$ENV{MSYSTEM_PREFIX}/bin"
         "$ENV{MSYSTEM_PREFIX}/../usr/bin"
      )
   ENDIF()
   IF(DEFINED ENV{MSYS2_ROOT} AND NOT "$ENV{MSYS2_ROOT}" STREQUAL "")
      LIST(APPEND _MSYS2_BASH_HINTS "$ENV{MSYS2_ROOT}/usr/bin")
   ENDIF()
   IF(DEFINED ENV{RUNNER_TEMP} AND NOT "$ENV{RUNNER_TEMP}" STREQUAL "")
      LIST(APPEND _MSYS2_BASH_HINTS "$ENV{RUNNER_TEMP}/msys64/usr/bin")
   ENDIF()
   LIST(APPEND _MSYS2_BASH_HINTS
      "C:/msys64/usr/bin"
      "D:/a/_temp/msys64/usr/bin"
   )
   FIND_PROGRAM(BASH_EXECUTABLE NAMES bash bash.exe
      HINTS ${_MSYS2_BASH_HINTS}
      NO_DEFAULT_PATH
   )
   UNSET(_MSYS2_BASH_HINTS)
   IF(NOT BASH_EXECUTABLE)
      SET(_GIT_BASH_HINTS)
      IF(DEFINED ENV{ProgramFiles} AND NOT "$ENV{ProgramFiles}" STREQUAL "")
         LIST(APPEND _GIT_BASH_HINTS "$ENV{ProgramFiles}/Git/usr/bin")
      ENDIF()
      IF(DEFINED ENV{ProgramW6432} AND NOT "$ENV{ProgramW6432}" STREQUAL "")
         LIST(APPEND _GIT_BASH_HINTS "$ENV{ProgramW6432}/Git/usr/bin")
      ENDIF()
      FIND_PROGRAM(BASH_EXECUTABLE NAMES bash bash.exe
         HINTS ${_GIT_BASH_HINTS}
         REQUIRED
      )
      UNSET(_GIT_BASH_HINTS)
   ENDIF()
   GET_FILENAME_COMPONENT(_BASH_BIN_DIR "${BASH_EXECUTABLE}" DIRECTORY)
   FILE(TO_NATIVE_PATH "${_BASH_BIN_DIR}" BASH_BIN_DIR_NATIVE)
   UNSET(_BASH_BIN_DIR)
ELSE()
   FIND_PROGRAM(BASH_EXECUTABLE NAMES bash bash.exe REQUIRED)
ENDIF()

# Resolve path to configured Fingerprint-SSH-Keys script
IF(NOT FINGERPRINT_SSH_KEYS_EXECUTABLE)
   IF(EXISTS "${CMAKE_CURRENT_BINARY_DIR}/../Fingerprint-SSH-Keys.versioned")
      SET(FINGERPRINT_SSH_KEYS_EXECUTABLE "${CMAKE_CURRENT_BINARY_DIR}/../Fingerprint-SSH-Keys.versioned")
   ELSEIF(EXISTS "${CMAKE_CURRENT_BINARY_DIR}/Fingerprint-SSH-Keys.versioned")
      SET(FINGERPRINT_SSH_KEYS_EXECUTABLE "${CMAKE_CURRENT_BINARY_DIR}/Fingerprint-SSH-Keys.versioned")
   ELSEIF(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../Fingerprint-SSH-Keys")
      SET(FINGERPRINT_SSH_KEYS_EXECUTABLE "${CMAKE_CURRENT_SOURCE_DIR}/../Fingerprint-SSH-Keys")
   ELSE()
      SET(FINGERPRINT_SSH_KEYS_EXECUTABLE "Fingerprint-SSH-Keys")
   ENDIF()
ENDIF()


#############################################################################
#### Deterministic Mock SSH Host Public Keys                             ####
#############################################################################

SET(MOCK_SSH_DIR "${CMAKE_CURRENT_BINARY_DIR}/mock-ssh-keys")
FILE(MAKE_DIRECTORY "${MOCK_SSH_DIR}")

# Deterministic RFC 4253 / OpenSSH public key files (enforcing Unix LF endings):
# RFC 8032 Section 7.1 Test Vector 1 (valid Curve25519 point):
FILE(CONFIGURE
   OUTPUT "${MOCK_SSH_DIR}/ssh_host_ed25519_key.pub"
   CONTENT "ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAINdamAGCsQq31Uv+08lkBzoO4XLz2qYjJa8CGmj3B1Ea root@nordmarka\n"
   @ONLY
   NEWLINE_STYLE LF
)
# Valid NIST P-256 base generator point G
FILE(CONFIGURE
   OUTPUT "${MOCK_SSH_DIR}/ssh_host_ecdsa_key.pub"
   CONTENT "ecdsa-sha2-nistp256 AAAAE2VjZHNhLXNoYTItbmlzdHAyNTYAAAAIbmlzdHAyNTYAAABBBGsX0fLhLEJH+Lzm5WOkQPJ3A32BLeszoPShOUXYmMKWT+NC4v4af5uO5+tKfA+eFivOM1drMV7Oy7ZAaDe/UfU= root@nordmarka\n"
   @ONLY
   NEWLINE_STYLE LF
)


#############################################################################
#### Helper Functions                                                    ####
#############################################################################

# Ensure Windows tests resolve POSIX tools (uname, getopt, gettext, ssh-keygen)
# from the same runtime directory as BASH_EXECUTABLE
FUNCTION(APPLY_FPSSHKEYS_TEST_PATH TEST_NAME)
   IF(WIN32 AND CMAKE_VERSION VERSION_GREATER_EQUAL "3.22")
      SET_TESTS_PROPERTIES(${TEST_NAME} PROPERTIES
         ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${BASH_BIN_DIR_NATIVE}"
      )
   ENDIF()
ENDFUNCTION()

# Helper for deterministic commands (expected return code: 0)
FUNCTION(ADD_FINGERPRINT_SSH_KEYS_TEST TEST_NAME)
   ADD_TEST(
      NAME ${TEST_NAME}
      COMMAND ${BASH_EXECUTABLE} "${FINGERPRINT_SSH_KEYS_EXECUTABLE}" ${ARGN}
   )
   SET(TEST_LABELS "fingerprint-ssh-keys;cli")
   SET_TESTS_PROPERTIES(${TEST_NAME} PROPERTIES
      ENVIRONMENT "LC_ALL=C.UTF-8;TEXTDOMAINDIR=${TEST_LOCALE_DIR}"
      FAIL_REGULAR_EXPRESSION "INTERNAL ERROR;ERROR:"
      LABELS "${TEST_LABELS}"
   )
   APPLY_FPSSHKEYS_TEST_PATH(${TEST_NAME})
ENDFUNCTION()

# Helper for expected failures (expected return code: non-zero)
FUNCTION(ADD_FINGERPRINT_SSH_KEYS_FAIL_TEST TEST_NAME)
   ADD_TEST(
      NAME ${TEST_NAME}
      COMMAND ${BASH_EXECUTABLE} "${FINGERPRINT_SSH_KEYS_EXECUTABLE}" ${ARGN}
   )
   SET(TEST_LABELS "fingerprint-ssh-keys;negative;error")
   SET_TESTS_PROPERTIES(${TEST_NAME} PROPERTIES
      WILL_FAIL TRUE
      ENVIRONMENT "LC_ALL=C.UTF-8;TEXTDOMAINDIR=${TEST_LOCALE_DIR}"
      FAIL_REGULAR_EXPRESSION "INTERNAL ERROR"
      LABELS "${TEST_LABELS}"
   )
   APPLY_FPSSHKEYS_TEST_PATH(${TEST_NAME})
ENDFUNCTION()


#############################################################################
#### 1. Basic CLI Options                                                ####
#############################################################################

# Test version flag (short option -v)
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_cli_version_short -v)

# Test version flag (long option --version)
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_cli_version_long  --version)
SET_TESTS_PROPERTIES(fpsshkeys_cli_version_short fpsshkeys_cli_version_long PROPERTIES
   PASS_REGULAR_EXPRESSION "Fingerprint-SSH-Keys [0-9]+\\.[0-9]+"
)

# Test help flag (short option -h)
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_cli_help_short -h)

# Test help flag (long option --help)
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_cli_help_long  --help)
SET_TESTS_PROPERTIES(fpsshkeys_cli_help_short fpsshkeys_cli_help_long PROPERTIES
   PASS_REGULAR_EXPRESSION "Usage:"
)


#############################################################################
#### 2. CLI Help Internationalization                                    ####
#############################################################################

# Test localized help in German (de)
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_cli_help_i18n_de -h)
SET_TESTS_PROPERTIES(fpsshkeys_cli_help_i18n_de PROPERTIES
   ENVIRONMENT "LC_ALL=en_US.UTF-8;LANGUAGE=de;TEXTDOMAINDIR=${TEST_LOCALE_DIR}"
   PASS_REGULAR_EXPRESSION "Aufruf:"
   LABELS "fingerprint-ssh-keys;cli;i18n;locale_de"
)

# Test localized help in Norwegian Bokmål (nb)
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_cli_help_i18n_nb -h)
SET_TESTS_PROPERTIES(fpsshkeys_cli_help_i18n_nb PROPERTIES
   ENVIRONMENT "LC_ALL=en_US.UTF-8;LANGUAGE=nb;TEXTDOMAINDIR=${TEST_LOCALE_DIR}"
   PASS_REGULAR_EXPRESSION "Bruk:"
   LABELS "fingerprint-ssh-keys;cli;i18n;locale_nb"
)


#############################################################################
#### 3. Deterministic Output Tests: Raw Public Keys (-R)                 ####
#############################################################################

# Test outputting raw keys in plain text format (-F text)
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_mock_raw_text
   -a -R -K "${MOCK_SSH_DIR}" -F text
)
SET_TESTS_PROPERTIES(fpsshkeys_mock_raw_text PROPERTIES
   PASS_REGULAR_EXPRESSION "Fingerprints of .* in raw format:.*#1: ecdsa-sha2-nistp256 AAAAE2.*#2: ssh-ed25519 AAAAC3"
   LABELS "fingerprint-ssh-keys;mock;raw;text"
)

# Test outputting raw keys in CSV format (-F csv)
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_mock_raw_csv
   -a -R -K "${MOCK_SSH_DIR}" -F csv
)
SET_TESTS_PROPERTIES(fpsshkeys_mock_raw_csv PROPERTIES
   PASS_REGULAR_EXPRESSION "ecdsa-sha2-nistp256,AAAAE2.*ssh-ed25519,AAAAC3"
   LABELS "fingerprint-ssh-keys;mock;raw;csv"
)

# Test outputting raw keys in Python dictionary format (-F python)
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_mock_raw_python
   -a -R -K "${MOCK_SSH_DIR}" -F python
)
SET_TESTS_PROPERTIES(fpsshkeys_mock_raw_python PROPERTIES
   PASS_REGULAR_EXPRESSION "'public-keys':.*'ecdsa-sha2-nistp256':.*'AAAAE2.*'ssh-ed25519':.*'AAAAC3"
   LABELS "fingerprint-ssh-keys;mock;raw;python"
)


#############################################################################
#### 4. Deterministic Output Tests: SSH Fingerprint Records (-S)         ####
#############################################################################

# Test outputting standard SSH fingerprints in text format
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_mock_ssh_text
   -a -S -K "${MOCK_SSH_DIR}" -F text
)
SET_TESTS_PROPERTIES(fpsshkeys_mock_ssh_text PROPERTIES
   PASS_REGULAR_EXPRESSION "Fingerprints of .* in SSH format:.*#1: SHA256:.*\\(ECDSA 256\\).*#2: SHA256:.*\\(ED25519 256\\)"
   LABELS "fingerprint-ssh-keys;mock;ssh;text"
)

# Test outputting standard SSH fingerprints in CSV format
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_mock_ssh_csv
   -a -S -K "${MOCK_SSH_DIR}" -F csv
)
SET_TESTS_PROPERTIES(fpsshkeys_mock_ssh_csv PROPERTIES
   PASS_REGULAR_EXPRESSION "ECDSA,256,SHA256:.*ED25519,256,SHA256:"
   LABELS "fingerprint-ssh-keys;mock;ssh;csv"
)

# Test outputting standard SSH fingerprints in Python dictionary format
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_mock_ssh_python
   -a -S -K "${MOCK_SSH_DIR}" -F python
)
SET_TESTS_PROPERTIES(fpsshkeys_mock_ssh_python PROPERTIES
   PASS_REGULAR_EXPRESSION "'ssh-fingerprints':.*'ECDSA':.*'bits':[ ]*256.*'fingerprint':[ ]*'SHA256:.*'ED25519':.*'bits':[ ]*256.*'fingerprint':[ ]*'SHA256:"
   LABELS "fingerprint-ssh-keys;mock;ssh;python"
)


#############################################################################
#### 5. Deterministic Output Tests: DNS SSHFP Records (-D)               ####
#############################################################################

# Test outputting DNS SSHFP resource records in text format
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_mock_dns_text
   -a -D -K "${MOCK_SSH_DIR}" -F text
)
SET_TESTS_PROPERTIES(fpsshkeys_mock_dns_text PROPERTIES
   PASS_REGULAR_EXPRESSION "Fingerprints of .* in DNS RR format:.*IN[ \t]+SSHFP[ \t]+[0-9]+[ \t]+[0-9]+[ \t]+[a-f0-9]+"
   LABELS "fingerprint-ssh-keys;mock;dns;text"
)

# Test outputting DNS SSHFP resource records in CSV format
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_mock_dns_csv
   -a -D -K "${MOCK_SSH_DIR}" -F csv
)
SET_TESTS_PROPERTIES(fpsshkeys_mock_dns_csv PROPERTIES
   PASS_REGULAR_EXPRESSION ".*,IN,SSHFP,[0-9]+,[0-9]+,[a-f0-9]+"
   LABELS "fingerprint-ssh-keys;mock;dns;csv"
)

# Test outputting DNS SSHFP resource records in Python format
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_mock_dns_python
   -a -D -K "${MOCK_SSH_DIR}" -F python
)
SET_TESTS_PROPERTIES(fpsshkeys_mock_dns_python PROPERTIES
   PASS_REGULAR_EXPRESSION "'dns-records':.*'rr':[ ]*'SSHFP'.*'algorithm':[ ]*[0-9]+.*'hash_type':[ ]*[0-9]+.*'fingerprint':[ ]*'[a-f0-9]+'"
   LABELS "fingerprint-ssh-keys;mock;dns;python"
)


#############################################################################
#### 6. Combined & All Flag Tests (-A, -a)                               ####
#############################################################################

# Test outputting all representation formats simultaneously (-A)
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_mock_all_csv
   -A -K "${MOCK_SSH_DIR}" -F csv
)
SET_TESTS_PROPERTIES(fpsshkeys_mock_all_csv PROPERTIES
   PASS_REGULAR_EXPRESSION "ecdsa-sha2-nistp256,AAAAE2.*ECDSA,256,SHA256:.*IN,SSHFP"
   LABELS "fingerprint-ssh-keys;mock;all;csv"
)

# Test none flag (-a / --none) produces completely empty output
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_mock_none_empty
   -a -K "${MOCK_SSH_DIR}"
)
SET_TESTS_PROPERTIES(fpsshkeys_mock_none_empty PROPERTIES
   FAIL_REGULAR_EXPRESSION "Fingerprints of|ssh-|SHA256:|SSHFP"
   LABELS "fingerprint-ssh-keys;mock;none"
)


#############################################################################
#### 7. CLI Flag Variants & Case-Insensitivity                           ####
#############################################################################

# Test case-insensitivity of format option argument (CsV)
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_format_case_insensitive_csv
   -a -R -K "${MOCK_SSH_DIR}" --format CsV
)
SET_TESTS_PROPERTIES(fpsshkeys_format_case_insensitive_csv PROPERTIES
   PASS_REGULAR_EXPRESSION "ssh-ed25519,AAAAC3"
)

# Test case-insensitivity of format option argument (PyThOn)
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_format_case_insensitive_python
   -a -R -K "${MOCK_SSH_DIR}" -F PyThOn
)
SET_TESTS_PROPERTIES(fpsshkeys_format_case_insensitive_python PROPERTIES
   PASS_REGULAR_EXPRESSION "'public-keys':"
)

# Test legacy --raw-format flag
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_legacy_raw_format
   -a -R -K "${MOCK_SSH_DIR}" --raw-format text
)
# Test legacy --include-raw flag
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_legacy_include_raw
   -a -K "${MOCK_SSH_DIR}" --include-raw
)
SET_TESTS_PROPERTIES(fpsshkeys_legacy_raw_format fpsshkeys_legacy_include_raw PROPERTIES
   PASS_REGULAR_EXPRESSION "Fingerprints of .* in raw format:"
)

# Test legacy --include-raw-python flag
ADD_FINGERPRINT_SSH_KEYS_TEST(fpsshkeys_legacy_include_raw_python
   -a -K "${MOCK_SSH_DIR}" --include-raw-python
)
SET_TESTS_PROPERTIES(fpsshkeys_legacy_include_raw_python PROPERTIES
   PASS_REGULAR_EXPRESSION "'public-keys':"
)


#############################################################################
#### 8. Error Handling & Validation                                      ####
#############################################################################

# Test error on unsupported output format XML
ADD_FINGERPRINT_SSH_KEYS_FAIL_TEST(fpsshkeys_fail_invalid_format_xml   -F xml)

# Test error on unsupported output format JSON
ADD_FINGERPRINT_SSH_KEYS_FAIL_TEST(fpsshkeys_fail_invalid_format_json  --format json)

# Test error on non-existent public key directory
ADD_FINGERPRINT_SSH_KEYS_FAIL_TEST(fpsshkeys_fail_nonexistent_key_dir  -K /nonexistent/ssh/directory)

# Test error on extraneous positional arguments
ADD_FINGERPRINT_SSH_KEYS_FAIL_TEST(fpsshkeys_fail_extra_argument       extra_argument)

# Test error on unknown command-line option flag
ADD_FINGERPRINT_SSH_KEYS_FAIL_TEST(fpsshkeys_fail_unknown_flag         --invalid-option)

# Test error when -F is provided without format argument
ADD_FINGERPRINT_SSH_KEYS_FAIL_TEST(fpsshkeys_fail_missing_format_arg   -F)

# Test error when -K is provided without directory argument
ADD_FINGERPRINT_SSH_KEYS_FAIL_TEST(fpsshkeys_fail_missing_dir_arg      -K)
