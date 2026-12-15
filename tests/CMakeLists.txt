
option(BUILD_MAKE_REFERENCE_IMG "Build the makeReferenceImg utility" OFF)

if (BUILD_MAKE_REFERENCE_IMG)

Include(FetchContent)
  # Configure and build libtiff
  FetchContent_Declare(
    TIFF
    GIT_REPOSITORY https://gitlab.com/libtiff/libtiff.git
    GIT_TAG        v4.7.1rc1
    OVERRIDE_FIND_PACKAGE
  )
  set(BUILD_SHARED_LIBS OFF)
  set(tiff-static ON CACHE INTERNAL "Build TIFF static libraries")
  set(tiff-tools OFF CACHE INTERNAL "Build TIFF tools")
  set(tiff-tests OFF CACHE INTERNAL "Build TIFF tests")
  set(tiff-contrib OFF CACHE INTERNAL "Build TIFF contrib")
  set(tiff-docs OFF CACHE INTERNAL "Build TIFF documentation")
  set(tiff-deprecated OFF CACHE INTERNAL "build TIFF deprecated features")
  set(tiff-opengl OFF CACHE INTERNAL "OpenGL support")
  FetchContent_MakeAvailable(TIFF)
  find_package(TIFF REQUIRED)

  # Build the makeReferenceImg utility
  add_executable(makeReferenceImg makeReferenceImg.cpp netpbm.hpp)
  target_link_libraries(makeReferenceImg PRIVATE TIFF::tiff)

endif(BUILD_MAKE_REFERENCE_IMG)

enable_testing()
tiffcraft_enable_warnings()

add_executable(tiffImageTest tiffImageTest.cpp)
target_link_libraries(tiffImageTest PRIVATE TiffCraft doctest)
add_test(NAME tiffImageTest COMMAND tiffImageTest)

add_executable(tiffExporterTest tiffExporterTest.cpp netpbm.hpp)
target_link_libraries(tiffExporterTest PRIVATE TiffCraft doctest)
add_test(NAME tiffExporterTest COMMAND tiffExporterTest)

add_executable(tiffCompressionTest tiffCompressionTest.cpp)
target_link_libraries(tiffCompressionTest PRIVATE TiffCraft doctest)
add_test(NAME tiffCompressionTest COMMAND tiffCompressionTest)

add_executable(twoTuLinkTest twoTuLinkTestA.cpp twoTuLinkTestB.cpp)
target_link_libraries(twoTuLinkTest PRIVATE TiffCraft)
add_test(NAME twoTuLinkTest COMMAND twoTuLinkTest)

add_executable(readmeUsageTest readmeUsageTest.cpp)
target_link_libraries(readmeUsageTest PRIVATE TiffCraft)
add_test(NAME readmeUsageTest COMMAND readmeUsageTest ${CMAKE_CURRENT_SOURCE_DIR}/libtiff-pics/pc260001.tif)

add_executable(tiffVersionTest tiffVersionTest.cpp)
target_link_libraries(tiffVersionTest PRIVATE TiffCraft doctest)
target_compile_definitions(tiffVersionTest PRIVATE TICFCRAFT_EXPECTED_VERSION="${PROJECT_VERSION}")
add_test(NAME tiffVersionTest COMMAND tiffVersionTest)

add_executable(tiffStdOutTest tiffStdOutTest.cpp)
target_link_libraries(tiffStdOutTest PRIVATE TiffCraft doctest)
add_test(NAME tiffStdOutTest COMMAND tiffStdOutTest)

add_executable(tiffSafetyTest tiffSafetyTest.cpp)
target_link_libraries(tiffSafetyTest PRIVATE TiffCraft doctest)
add_test(NAME tiffSafetyTest COMMAND tiffSafetyTest)

# Defect regression tests (see CODE_REVIEW.md).
#
# The main suite contains tests that fail because of the defects but do not
# crash.  Crash-only cases are built as one executable per case so that a
# single crash does not stop the rest of the test run.
add_executable(defectRegressionTest defectRegressionTest.cpp)
target_link_libraries(defectRegressionTest PRIVATE TiffCraft doctest)
add_test(NAME defectRegressionTest COMMAND defectRegressionTest)

foreach(defect_case IN ITEMS
    entry_overflow
    copy_rectangle
    zero_width
    tagvalue_empty
    unbounded_allocation)
  add_executable(defectCrash_${defect_case} defectCrashCases.cpp)
  target_link_libraries(defectCrash_${defect_case} PRIVATE TiffCraft)
  target_compile_definitions(defectCrash_${defect_case} PRIVATE
    DEFECT_CRASH_CASE_${defect_case}=1)
  add_test(NAME defectCrash_${defect_case} COMMAND defectCrash_${defect_case})
endforeach()

# Application-level defect (TC-21): usage text and error reporting.
# The script is portable CMake so the check runs on every platform.
add_test(NAME defectAppTest
  COMMAND ${CMAKE_COMMAND}
    -DEXPORTER=$<TARGET_FILE:tiff_exporter>
    -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/libtiff-pics/pc260001.tif
    -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/defect-tc21-output
    -P ${CMAKE_CURRENT_SOURCE_DIR}/defectAppTest.cmake)
