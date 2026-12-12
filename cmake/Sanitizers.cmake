# Sanitizer support for the TiffCraft test suite.
#
# Every sanitizer is opt-in except AddressSanitizer, which stays enabled by
# default for single-config Debug builds (the historical behaviour).
#
# Sanitizers can be combined where the toolchain supports it: ASan+UBSan and
# UBSan+TSan. ASan cannot be combined with TSan or MSan, and MSan cannot be
# combined with ASan or TSan.

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
  set(TIFFCRAFT_USE_ASAN_DEFAULT ON)
else()
  set(TIFFCRAFT_USE_ASAN_DEFAULT OFF)
endif()

option(TIFFCRAFT_USE_ASAN
  "Use AddressSanitizer (ASan)" ${TIFFCRAFT_USE_ASAN_DEFAULT})
option(TIFFCRAFT_USE_UBSAN
  "Use UndefinedBehaviorSanitizer (UBSan)" OFF)
option(TIFFCRAFT_USE_TSAN
  "Use ThreadSanitizer (TSan)" OFF)
option(TIFFCRAFT_USE_MSAN
  "Use MemorySanitizer (MSan); requires Clang and an instrumented C++ standard library" OFF)

if(TIFFCRAFT_USE_ASAN AND (TIFFCRAFT_USE_TSAN OR TIFFCRAFT_USE_MSAN))
  message(FATAL_ERROR
    "AddressSanitizer cannot be combined with ThreadSanitizer or MemorySanitizer")
endif()
if(TIFFCRAFT_USE_MSAN AND TIFFCRAFT_USE_TSAN)
  message(FATAL_ERROR
    "MemorySanitizer cannot be combined with ThreadSanitizer")
endif()

if(TIFFCRAFT_USE_MSAN AND
    NOT (CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND CMAKE_SYSTEM_NAME STREQUAL "Linux"))
  message(FATAL_ERROR
    "MemorySanitizer is only supported by Clang on Linux")
endif()

set(TIFFCRAFT_ENABLED_SANITIZERS "")
if(TIFFCRAFT_USE_ASAN)
  list(APPEND TIFFCRAFT_ENABLED_SANITIZERS address)
  message(STATUS "AddressSanitizer (ASan) enabled")
endif()
if(TIFFCRAFT_USE_UBSAN)
  list(APPEND TIFFCRAFT_ENABLED_SANITIZERS undefined)
  message(STATUS "UndefinedBehaviorSanitizer (UBSan) enabled")
endif()
if(TIFFCRAFT_USE_TSAN)
  list(APPEND TIFFCRAFT_ENABLED_SANITIZERS thread)
  message(STATUS "ThreadSanitizer (TSan) enabled")
endif()
if(TIFFCRAFT_USE_MSAN)
  list(APPEND TIFFCRAFT_ENABLED_SANITIZERS memory)
  message(STATUS "MemorySanitizer (MSan) enabled")
endif()

if(NOT TIFFCRAFT_ENABLED_SANITIZERS)
  return()
endif()

list(JOIN TIFFCRAFT_ENABLED_SANITIZERS "," TIFFCRAFT_SANITIZER_LIST)

# cl.exe only supports AddressSanitizer; use clang-cl or another Clang driver
# for the remaining sanitizers.
if(MSVC AND NOT CMAKE_CXX_COMPILER_ID MATCHES "^(Clang|AppleClang)$")
  if(NOT TIFFCRAFT_ENABLED_SANITIZERS STREQUAL "address")
    message(FATAL_ERROR
      "MSVC only supports AddressSanitizer; use clang-cl or Clang for other sanitizers")
  endif()
  add_compile_options(/fsanitize=address)
  add_link_options(/INCREMENTAL:NO)
else()
  add_compile_options(
    -fsanitize=${TIFFCRAFT_SANITIZER_LIST}
    -fno-omit-frame-pointer
    -fno-sanitize-recover=all)
  add_link_options(-fsanitize=${TIFFCRAFT_SANITIZER_LIST})
endif()

# On Windows the ASan runtime DLL has to sit next to the test binaries,
# otherwise they fail to start. This applies to cl.exe and to clang++ targeting
# the MSVC ABI.
if(WIN32 AND TIFFCRAFT_USE_ASAN)
  get_filename_component(TIFFCRAFT_ASAN_RUNTIME_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
  set(TIFFCRAFT_ASAN_RUNTIME_DLL
    "${TIFFCRAFT_ASAN_RUNTIME_DIR}/clang_rt.asan_dynamic-x86_64.dll")
  if(EXISTS "${TIFFCRAFT_ASAN_RUNTIME_DLL}")
    file(COPY "${TIFFCRAFT_ASAN_RUNTIME_DLL}"
      DESTINATION "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
  endif()
endif()
