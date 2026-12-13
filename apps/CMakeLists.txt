
tiffcraft_enable_warnings()

add_executable(tiff_exporter tiff_exporter.cpp)
target_link_libraries(tiff_exporter PRIVATE TiffCraft stb)

add_executable(tiff_info tiff_info.cpp)
target_link_libraries(tiff_info PRIVATE TiffCraft)

if (MSVC)
  target_compile_definitions(tiff_exporter
    PRIVATE _CRT_SECURE_NO_WARNINGS WIN32_LEAN_AND_MEAN)
endif()

if (APPLE)
  target_compile_options(tiff_exporter PRIVATE -Wno-deprecated-declarations)
endif()
