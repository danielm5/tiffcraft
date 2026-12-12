
add_library(doctest src/doctest.cpp)
target_include_directories(doctest SYSTEM PUBLIC include)
target_compile_definitions(doctest PUBLIC DOCTEST_CONFIG_DOUBLE_STRINGIFY)
