# Blank out "( cat <<EOF ... EOF" blocks so `xgettext -L Shell` does not
# misparse Scheme single quotes while preserving exact 1:1 line numbers.
IF(NOT DEFINED INPUT_FILE OR NOT DEFINED OUTPUT_FILE)
   MESSAGE(FATAL_ERROR "strip-scheme-heredoc.cmake requires INPUT_FILE and OUTPUT_FILE")
ENDIF()

FILE(READ "${INPUT_FILE}" content)
STRING(REPLACE "\r\n" "\n" content "${content}")
STRING(REPLACE "\n" ";" lines "${content}")

SET(in_heredoc FALSE)
SET(out_lines "")

FOREACH(line IN LISTS lines)
   STRING(STRIP "${line}" stripped)
   IF(NOT in_heredoc)
      IF(stripped MATCHES "^\\( cat <<EOF")
         SET(in_heredoc TRUE)
         LIST(APPEND out_lines "")
      ELSE()
         LIST(APPEND out_lines "${line}")
      ENDIF()
   ELSE()
      IF(line STREQUAL "EOF")
         SET(in_heredoc FALSE)
      ENDIF()
      LIST(APPEND out_lines "")
   ENDIF()
ENDFOREACH()

STRING(JOIN "\n" out_content ${out_lines})
STRING(APPEND out_content "\n")
FILE(WRITE "${OUTPUT_FILE}" "${out_content}")
