#!/bin/bash

source "$(dirname "$0")/shared_cmake_preset.sh" "$1"

echo "Testing ${PRESET_NAME}"

BUILD_CONFIG=""
case "$PRESET_CONFIG" in
  debug)
    BUILD_CONFIG="Debug"
    ;;
  release)
    BUILD_CONFIG="Release"
    ;;
  relwithdebinfo)
    BUILD_CONFIG="RelWithDebInfo"
    ;;
  *)
    echo "Unknown configuration: $PRESET_CONFIG" >&2
    exit 1
    ;;
esac

ctest --test-dir "${PRESET_BINARY_DIR}" -C "$BUILD_CONFIG" --output-on-failure
