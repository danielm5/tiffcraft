#!/bin/bash
# shared_cmake_preset.sh
# Usage: source shared_cmake_preset.sh [CONFIG_OR_PRESET]
#
# Resolves the configure preset and build directory used by build.sh,
# run_test.sh and install.sh.
#
#   CONFIG_OR_PRESET   debug, release or relwithdebinfo selects a preset for
#                      the active toolchain (build_env.sh environment when
#                      set, otherwise the host OS). Any other value is used
#                      as an exact preset name and the configuration is taken
#                      from its name.
#
# With the Visual Studio generators the msvc-2022/msvc-2026 toolchains select
# the Visual Studio version. When Ninja is available the compiler comes from
# the loaded environment instead, so both use the generic msvc-ninja preset.
#
# Exports PRESET_NAME, PRESET_CONFIG, PRESET_BINARY_DIR and INSTALL_DIR.

HOST_OS=$OS$OSTYPE
HOST_TYPE=$HOSTTYPE
HOST_ID="${HOST_OS}-${HOST_TYPE}"
INSTALL_DIR=`pwd`/install

# Convert HOST_ID to lowercase
if ((BASH_VERSINFO[0] < 3))
then
  HOST_ID=$(tr '[:upper:]' '[:lower:]' <<< $HOST_ID)
else
  HOST_ID=${HOST_ID,,}
fi

echo "Host OS: $HOST_OS"
echo "Host Type: $HOST_TYPE"
echo "Host Id: $HOST_ID"

ARG="${1:-}"

case "$ARG" in
  "" | debug | release | relwithdebinfo)
    if [[ -z "$ARG" ]]; then
      PRESET_CONFIG="release"
      CONFIG_DESC="config: release (default)"
    else
      PRESET_CONFIG="$ARG"
      CONFIG_DESC="config: $ARG"
    fi

    if [[ -n "${BUILD_ENV_COMPILER:-}" ]]; then
      BASE="$BUILD_ENV_COMPILER"
      SOURCE_DESC="environment: $BUILD_ENV_COMPILER"
      if [[ "${BUILD_ENV_NINJA:-0}" == "1" ]]; then
        # With the Ninja generator the compiler comes from the environment that
        # build_env.sh loaded, so the preset cannot pin a Visual Studio version.
        # The explicit msvc-2022/msvc-2026 requests already selected that
        # environment and use the generic msvc preset.
        case "$BASE" in
          msvc-2022 | msvc-2026) BASE="msvc" ;;
        esac
        BASE="${BASE}-ninja"
        SOURCE_DESC="$SOURCE_DESC, Ninja"
      fi
    else
      case "$HOST_ID" in
        "windows_"*)
          # Windows
          BASE="msvc-2026"
          SOURCE_DESC="OS default: Windows"
          ;;
        "darwin"*)
          # Mac OSX
          BASE="clang"
          SOURCE_DESC="OS default: macOS"
          ;;
        "linux-"*)
          # Linux
          BASE="gcc"
          SOURCE_DESC="OS default: Linux"
          ;;
        *)
          # Default case
          echo "Unsupported OS or architecture" >&2
          exit 1
          ;;
      esac
    fi

    PRESET_NAME="${BASE}-${PRESET_CONFIG}"
    ;;
  *)
    PRESET_NAME="$ARG"
    case "$ARG" in
      *-debug)
        PRESET_CONFIG="debug"
        ;;
      *-release)
        PRESET_CONFIG="release"
        ;;
      *-relwithdebinfo)
        PRESET_CONFIG="relwithdebinfo"
        ;;
      *)
        echo "shared_cmake_preset.sh: cannot derive a configuration from preset '$ARG'" >&2
        exit 1
        ;;
    esac

    SOURCE_DESC="explicit preset"
    if [[ -n "${BUILD_ENV_COMPILER:-}" ]]; then
      SOURCE_DESC="$SOURCE_DESC; environment ignored"
    fi
    CONFIG_DESC="config: $PRESET_CONFIG"
    ;;
esac

PRESET_BINARY_DIR=`pwd`/build/${PRESET_CONFIG}

echo "Preset: ${PRESET_NAME} (${SOURCE_DESC}; ${CONFIG_DESC})"

export PRESET_NAME
export PRESET_CONFIG
export PRESET_BINARY_DIR
export INSTALL_DIR
