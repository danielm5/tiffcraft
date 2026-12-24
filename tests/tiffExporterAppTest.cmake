# BSD 2-Clause License
# Copyright (c) 2026 Daniel Moreno
#
# Application-level regression checks for apps/tiff_exporter.cpp.
#
# Expected:
#   * the usage text advertises the only supported output format (PNG);
#   * a rejected output extension and a failed write are reported through the
#     normal "Error: ..." path with exit status 1 instead of escaping the
#     try block and terminating the process.
#

if(NOT DEFINED EXPORTER)
  message(FATAL_ERROR "tiffExporterAppTest: EXPORTER was not provided")
endif()
if(NOT DEFINED INPUT)
  message(FATAL_ERROR "tiffExporterAppTest: INPUT was not provided")
endif()
if(NOT DEFINED OUTPUT)
  message(FATAL_ERROR "tiffExporterAppTest: OUTPUT was not provided")
endif()

get_filename_component(output_dir "${OUTPUT}" DIRECTORY)
file(MAKE_DIRECTORY "${output_dir}")

# 1. Usage text --------------------------------------------------------------
execute_process(
  COMMAND "${EXPORTER}"
  RESULT_VARIABLE usage_result
  OUTPUT_VARIABLE usage_out
  ERROR_VARIABLE usage_err
)

if(NOT usage_result EQUAL 1)
  message(FATAL_ERROR
    "running without arguments returned ${usage_result}, expected 1")
endif()
if(NOT usage_err MATCHES "output\\.png")
  message(FATAL_ERROR
    "usage text does not mention output.png:\n${usage_err}")
endif()

# 2. Unsupported output extension -------------------------------------------
execute_process(
  COMMAND "${EXPORTER}" "${INPUT}" "${OUTPUT}.jpg"
  RESULT_VARIABLE extension_result
  OUTPUT_VARIABLE extension_out
  ERROR_VARIABLE extension_err
)

if(extension_result EQUAL 0)
  message(FATAL_ERROR
    "an unsupported output extension was accepted")
endif()
if(NOT extension_err MATCHES "Error:")
  message(FATAL_ERROR
    "unsupported extension was not reported through the error path:\n"
    "${extension_err}")
endif()
if(extension_err MATCHES "terminate called")
  message(FATAL_ERROR
    "unsupported extension escaped the try block:\n${extension_err}")
endif()

# 3. Failed write ------------------------------------------------------------
execute_process(
  COMMAND "${EXPORTER}" "${INPUT}"
          "${output_dir}/missing-subdirectory/tiffExporterAppTest.png"
  RESULT_VARIABLE write_result
  OUTPUT_VARIABLE write_out
  ERROR_VARIABLE write_err
)

if(write_result EQUAL 0)
  message(FATAL_ERROR "a failed write was reported as success")
endif()
if(NOT write_err MATCHES "Error:")
  message(FATAL_ERROR
    "failed write was not reported through the error path:\n${write_err}")
endif()
if(write_err MATCHES "terminate called")
  message(FATAL_ERROR
    "failed write escaped the try block:\n${write_err}")
endif()

message(STATUS "Application checks passed")
