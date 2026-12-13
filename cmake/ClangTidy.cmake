
option(TIFFCRAFT_USE_CLANG_TIDY "Enable clang-tidy" OFF)

if(TIFFCRAFT_USE_CLANG_TIDY)
  message(STATUS "clang-tidy enabled")

  find_program(CLANG_TIDY_EXE clang-tidy REQUIRED)

  set(CMAKE_CXX_CLANG_TIDY
    ${CLANG_TIDY_EXE};
    --header-filter=.*;
    --checks=-*,clang-analyzer-*;
    --warnings-as-errors=*
  )
endif()
