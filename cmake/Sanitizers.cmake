# Sanitizer support for the TiffCraft test suite.
#
# Sanitizers can be combined where the toolchain supports it: ASan+UBSan and
# UBSan+TSan. ASan cannot be combined with TSan or MSan, and MSan cannot be
# combined with ASan or TSan.

option(TIFFCRAFT_USE_ASAN
  "Use AddressSanitizer (ASan)" OFF)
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

# The ASan runtime that ships with Clang on Windows does not support the debug
# CRT (/MDd); clang-cl rejects it outright, but the clang++ driver used by CMake
# links it anyway. The resulting binaries abort with "attempting free on
# address which was not malloc()-ed" because ASan allocates from its own heap
# while MSVCP140D/ucrtbased frees through the debug CRT. Use the release CRT for
# ASan builds with Clang, even in Debug configurations.
if(WIN32 AND TIFFCRAFT_USE_ASAN AND
    CMAKE_CXX_COMPILER_ID MATCHES "^(Clang|AppleClang)$")
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
  message(STATUS
    "Using the release CRT (MultiThreadedDLL) because Clang ASan does not "
    "support the debug CRT")
endif()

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
  set(TIFFCRAFT_ASAN_ARCH "")

  if(CMAKE_CXX_COMPILER_ARCHITECTURE_ID MATCHES "(x64|AMD64|x86_64)")
    set(TIFFCRAFT_ASAN_ARCH "x86_64")
  elseif(CMAKE_CXX_COMPILER_ARCHITECTURE_ID MATCHES "(x86|i[3-6]86)")
    set(TIFFCRAFT_ASAN_ARCH "i386")
  elseif(CMAKE_CXX_COMPILER_ARCHITECTURE_ID MATCHES "(ARM64|aarch64)")
    set(TIFFCRAFT_ASAN_ARCH "arm64")
  elseif(CMAKE_SIZEOF_DATA_PTR EQUAL 8)
    set(TIFFCRAFT_ASAN_ARCH "x86_64")
  elseif(CMAKE_SIZEOF_DATA_PTR EQUAL 4)
    set(TIFFCRAFT_ASAN_ARCH "i386")
  endif()

  if(NOT TIFFCRAFT_ASAN_ARCH)
    message(FATAL_ERROR
      "ASan runtime DLL lookup could not determine the target architecture")
  endif()

  set(TIFFCRAFT_ASAN_RUNTIME_DLL_NAME
    "clang_rt.asan_dynamic-${TIFFCRAFT_ASAN_ARCH}.dll")

  execute_process(
    COMMAND "${CMAKE_CXX_COMPILER}"
      "-print-file-name=${TIFFCRAFT_ASAN_RUNTIME_DLL_NAME}"
    RESULT_VARIABLE TIFFCRAFT_ASAN_QUERY_RESULT
    OUTPUT_VARIABLE TIFFCRAFT_ASAN_RUNTIME_DLL
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
  )

  if(TIFFCRAFT_ASAN_QUERY_RESULT
     OR NOT TIFFCRAFT_ASAN_RUNTIME_DLL
     OR TIFFCRAFT_ASAN_RUNTIME_DLL STREQUAL TIFFCRAFT_ASAN_RUNTIME_DLL_NAME
     OR NOT EXISTS "${TIFFCRAFT_ASAN_RUNTIME_DLL}")
    set(TIFFCRAFT_ASAN_RUNTIME_DLL "")

    get_filename_component(TIFFCRAFT_COMPILER_DIR
      "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set(TIFFCRAFT_ASAN_SEARCH_DIRS
      "${TIFFCRAFT_COMPILER_DIR}"
      "$ENV{VCToolsInstallDir}"
    )

    foreach(TIFFCRAFT_ASAN_SEARCH_DIR IN LISTS TIFFCRAFT_ASAN_SEARCH_DIRS)
      if(NOT TIFFCRAFT_ASAN_SEARCH_DIR)
        continue()
      endif()
      file(GLOB_RECURSE TIFFCRAFT_ASAN_DLL_MATCHES
        "${TIFFCRAFT_ASAN_SEARCH_DIR}/${TIFFCRAFT_ASAN_RUNTIME_DLL_NAME}")
      if(TIFFCRAFT_ASAN_DLL_MATCHES)
        list(GET TIFFCRAFT_ASAN_DLL_MATCHES 0 TIFFCRAFT_ASAN_RUNTIME_DLL)
        break()
      endif()
    endforeach()
  endif()

  if(NOT TIFFCRAFT_ASAN_RUNTIME_DLL OR
     NOT EXISTS "${TIFFCRAFT_ASAN_RUNTIME_DLL}")
    message(FATAL_ERROR
      "ASan is enabled, but ${TIFFCRAFT_ASAN_RUNTIME_DLL_NAME} "
      "could not be found for CMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}")
  endif()

  file(COPY "${TIFFCRAFT_ASAN_RUNTIME_DLL}"
    DESTINATION "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
  message(STATUS
    "Copied ASan runtime DLL: ${TIFFCRAFT_ASAN_RUNTIME_DLL}")
endif()
