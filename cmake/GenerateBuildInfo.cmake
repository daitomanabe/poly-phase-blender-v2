if (NOT DEFINED OUTPUT_FILE)
  message(FATAL_ERROR "OUTPUT_FILE is required")
endif()

if (NOT DEFINED VERSION)
  set(VERSION "0.0.0")
endif()

set(GIT_HASH "")
if (DEFINED SOURCE_DIR AND EXISTS "${SOURCE_DIR}/.git")
  execute_process(
    COMMAND git rev-parse --short HEAD
    WORKING_DIRECTORY "${SOURCE_DIR}"
    OUTPUT_VARIABLE GIT_HASH
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
  )
endif()

if (GIT_HASH STREQUAL "")
  set(GIT_HASH "nogit")
endif()

string(TIMESTAMP BUILD_TIMESTAMP "%Y-%m-%d %H:%M:%S")

set(ACCENT_PALETTE
  "0xff62d2a2" # teal (default PPB)
  "0xff4dd6ff" # cyan
  "0xffb38bff" # purple
  "0xfff6c453" # amber
  "0xffff6b6b" # red
  "0xff6c8ebf" # steel blue
  "0xfff59cff" # pink
  "0xffb0bec5" # blue grey
)

string(MD5 BUILD_HASH "${BUILD_TIMESTAMP}${VERSION}")
string(SUBSTRING "${BUILD_HASH}" 0 2 BYTE_HEX)
math(EXPR BYTE_DEC "0x${BYTE_HEX}")
list(LENGTH ACCENT_PALETTE PALETTE_LEN)
math(EXPR PALETTE_INDEX "${BYTE_DEC} % ${PALETTE_LEN}")
list(GET ACCENT_PALETTE ${PALETTE_INDEX} THEME_ACCENT_ARGB)

get_filename_component(OUT_DIR "${OUTPUT_FILE}" DIRECTORY)
file(MAKE_DIRECTORY "${OUT_DIR}")

file(WRITE "${OUTPUT_FILE}" "#pragma once\n\n")
file(APPEND "${OUTPUT_FILE}" "#include <cstdint>\n\n")
file(APPEND "${OUTPUT_FILE}" "namespace ppb::BuildInfo\n{\n")
file(APPEND "${OUTPUT_FILE}" "inline constexpr const char* version = \"${VERSION}\";\n")
file(APPEND "${OUTPUT_FILE}" "inline constexpr const char* gitHash = \"${GIT_HASH}\";\n")
file(APPEND "${OUTPUT_FILE}" "inline constexpr const char* buildTimestamp = \"${BUILD_TIMESTAMP}\";\n")
file(APPEND "${OUTPUT_FILE}" "inline constexpr std::uint32_t themeAccentArgb = ${THEME_ACCENT_ARGB}u;\n")
file(APPEND "${OUTPUT_FILE}" "}\n")
