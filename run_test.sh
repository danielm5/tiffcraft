#!/bin/bash

source "$(dirname "$0")/shared_cmake_preset.sh" "$1"

echo "Testing ${PRESET_NAME}"

ctest --test-dir "${PRESET_BINARY_DIR}" --output-on-failure
