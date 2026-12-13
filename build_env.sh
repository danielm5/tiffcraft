#!/usr/bin/env bash
#
# build_env.sh - configure a C/C++ toolchain in the current shell.
#
# Source this script, do not execute it:
#
#   source ./build_env.sh            # msvc on Windows, gcc on Linux, clang on macOS
#   source ./build_env.sh msvc       # newest Visual Studio
#   source ./build_env.sh msvc-2022  # Visual Studio 2022
#   source ./build_env.sh msvc-2026  # Visual Studio 2026
#   source ./build_env.sh gcc
#   source ./build_env.sh clang
#
# The script only changes the environment of the current shell:
#   - Windows: loads the Visual Studio environment (vcvars) and puts the
#     Visual Studio Ninja on PATH, so CMake can configure with the MSVC or
#     the Visual Studio Clang toolchain.
#   - Linux/macOS: selects the requested compiler from PATH.
#
# On success it records the environment for the build scripts:
#   BUILD_ENV_HOST       windows, linux or macos
#   BUILD_ENV_COMPILER   gcc, clang, msvc-2022 or msvc-2026
#   BUILD_ENV_NINJA      1 when Ninja is available, 0 otherwise
#   BUILD_ENV_ARCH       Windows target architecture (empty elsewhere)
#
# Re-sourcing restores the PATH that was active before the first run.
#
# Optional environment variables:
#   BUILD_ENV_ARCH   Windows target architecture: x64 (default), x86, arm64
#   VSINSTALLDIR     Visual Studio installation to use
#   VCINSTALLDIR     Visual C++ installation to use
#   CLANG_HOME       Clang installation prefix (the directory containing bin/)

_build_env_usage() {
  cat <<'EOF'
Usage: source build_env.sh [compiler]

Compilers:
  msvc         newest installed Visual Studio C/C++ compiler (default on Windows)
  msvc-2022    Visual Studio 2022 C/C++ compiler
  msvc-2026    Visual Studio 2026 C/C++ compiler
  gcc          GCC (default on Linux)
  clang        Clang (default on macOS)

Only Visual Studio 17 (2022) and 18 (2026) are supported.

Optional environment variables:
  BUILD_ENV_ARCH   Windows target architecture: x64, x86, arm64
  VSINSTALLDIR     Visual Studio installation to use
  VCINSTALLDIR     Visual C++ installation to use
  CLANG_HOME       Clang installation prefix (contains bin/)

Examples:
  source ./build_env.sh
  source ./build_env.sh clang
  source ./build_env.sh msvc-2022
EOF
}

_build_env_err() {
  printf 'build_env.sh: %s\n' "$*" >&2
}

_build_env_info() {
  printf '%s\n' "$*"
}

_build_env_host() {
  local kernel="" uname_out=""

  uname_out=$(uname -s 2>/dev/null) || uname_out=""
  if [[ -n "$uname_out" && "$uname_out" != "unknown" ]]; then
    kernel="$uname_out"
  fi

  # Fall back to shell/OS environment variables when uname is unavailable.
  if [[ -z "$kernel" ]]; then
    case "${OSTYPE:-}" in
      cygwin* | msys* | win32*) kernel=windows ;;
      linux*) kernel=linux ;;
      darwin*) kernel=macos ;;
    esac
  fi
  if [[ -z "$kernel" && -n "${MSYSTEM:-}" ]]; then
    kernel=windows
  fi
  if [[ -z "$kernel" && "${OS:-}" == "Windows_NT" ]]; then
    kernel=windows
  fi
  if [[ -z "$kernel" && -n "${WINDIR:-}" ]]; then
    kernel=windows
  fi

  case "$kernel" in
    MINGW* | MSYS* | CYGWIN* | windows) printf 'windows\n' ;;
    Linux* | linux) printf 'linux\n' ;;
    Darwin* | macos) printf 'macos\n' ;;
    *)
      _build_env_err "unsupported host: ${kernel:-unknown} (uname='${uname_out}', OSTYPE='${OSTYPE:-}', OS='${OS:-}')"
      return 1
      ;;
  esac
}

_build_env_arch() {
  local arch="${BUILD_ENV_ARCH:-}"
  if [[ -z "$arch" ]]; then
    case "$(uname -m 2>/dev/null)" in
      x86_64 | amd64 | AMD64) arch=x64 ;;
      aarch64 | arm64 | ARM64) arch=arm64 ;;
      i386 | i486 | i586 | i686 | x86) arch=x86 ;;
      *) arch=x64 ;;
    esac
  fi
  case "$arch" in
    x64 | amd64 | AMD64) printf 'x64\n' ;;
    arm64 | aarch64 | ARM64) printf 'arm64\n' ;;
    x86 | i386 | i486 | i586 | i686) printf 'x86\n' ;;
    *)
      _build_env_err "unsupported architecture: $arch (use x64, x86 or arm64)"
      return 1
      ;;
  esac
}

# Convert a Windows path (C:\...) or an MSYS path (/c/...) to an MSYS path.
_build_env_win_to_unix() {
  local path="$1"
  if command -v cygpath >/dev/null 2>&1; then
    cygpath -u "$path" 2>/dev/null || printf '%s\n' "$path"
  else
    printf '%s\n' "$path"
  fi
}

_build_env_prepend_path() {
  local dir="${1%/}"
  [[ -n "$dir" && -d "$dir" ]] || return 0
  case ":$PATH:" in
    *":$dir:"*) ;;
    *) PATH="$dir:$PATH" ;;
  esac
  export PATH
}

# A shell started by an IDE or another program may not have the MSYS/Git
# directories on PATH. Put the directory containing bash (and the sibling
# usr/bin) back in front so the standard tools are usable.
_build_env_bootstrap_path() {
  local bash_dir root dir
  local -a candidates=()

  if [[ -n "${BASH:-}" ]]; then
    bash_dir="${BASH%/*}"
    if [[ "$bash_dir" != "$BASH" && -n "$bash_dir" ]]; then
      candidates+=("$bash_dir")
      case "$bash_dir" in
        */bin | *\\bin)
          root="${bash_dir%bin}"
          candidates+=("${root}usr/bin")
          ;;
      esac
    fi
  fi
  candidates+=(/usr/bin /bin)

  for dir in "${candidates[@]}"; do
    _build_env_prepend_path "$dir"
  done
}

# Read a Windows environment variable. The MSYS/Git shell does not always
# export the complete Windows environment, so cmd is used as a fallback.
_build_env_win_env() {
  local name="$1" value=""
  value=$(printenv "$name" 2>/dev/null) || value=""
  if [[ -n "$value" ]]; then
    printf '%s\n' "$value"
    return 0
  fi
  if command -v cmd >/dev/null 2>&1; then
    value=$(cmd //c "echo %$name%" 2>/dev/null | tr -d '\r')
    if [[ -n "$value" && "$value" != "%$name%" ]]; then
      printf '%s\n' "$value"
      return 0
    fi
  fi
  return 1
}

_build_env_require() {
  local cmd="$1"
  local hint="$2"
  if ! command -v "$cmd" >/dev/null 2>&1; then
    _build_env_err "'$cmd' not found on PATH${hint:+ ($hint)}"
    return 1
  fi
}

_build_env_version_line() {
  local cmd="$1"
  if [[ "$cmd" == cl || "$cmd" == cl.exe ]]; then
    cl 2>&1 | head -n 1
  else
    "$cmd" --version 2>&1 | head -n 1
  fi
}

_build_env_get_vswhere() {
  local root candidate
  if command -v vswhere.exe >/dev/null 2>&1; then
    command -v vswhere.exe
    return 0
  fi
  for root in \
    "$(_build_env_win_env 'ProgramFiles(x86)')" \
    "$(_build_env_win_env ProgramFiles)" \
    '/c/Program Files (x86)' \
    '/c/Program Files'; do
    [[ -n "$root" ]] || continue
    root=$(_build_env_win_to_unix "$root")
    candidate="${root%/}/Microsoft Visual Studio/Installer/vswhere.exe"
    if [[ -f "$candidate" ]]; then
      printf '%s\n' "$candidate"
      return 0
    fi
  done
  return 1
}

# Find a Visual Studio installation. When requested_version is 2022 or 2026,
# only that Visual Studio major version is considered.
_build_env_find_vs() {
  local requested_version="${1:-}" vs install vswhere
  local -a version_args=()

  case "$requested_version" in
    2022) version_args=(-version "[17.0,18.0)") ;;
    2026) version_args=(-version "[18.0,19.0)") ;;
  esac

  if [[ -n "${VSINSTALLDIR:-}" ]]; then
    vs=$(_build_env_win_to_unix "${VSINSTALLDIR}")
    vs="${vs%/}"
    if [[ -d "$vs" ]]; then
      printf '%s\n' "$vs"
      return 0
    fi
    _build_env_err "VSINSTALLDIR does not exist: $VSINSTALLDIR"
    return 1
  fi

  if [[ -n "${VCINSTALLDIR:-}" ]]; then
    vs=$(_build_env_win_to_unix "${VCINSTALLDIR}")
    vs="${vs%/}"
    vs="${vs%/VC}"
    if [[ -d "$vs" ]]; then
      printf '%s\n' "$vs"
      return 0
    fi
  fi

  vswhere=$(_build_env_get_vswhere) || return 1
  install=$("$vswhere" -latest -products '*' "${version_args[@]}" \
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 \
    -property installationPath 2>/dev/null | tr -d '\r')
  [[ -n "$install" ]] || return 1
  vs=$(_build_env_win_to_unix "$install")
  printf '%s\n' "${vs%/}"
}

# Sets _build_env_vcvars and _build_env_vcvars_arch.
_build_env_find_vcvars() {
  local vs="$1" arch="$2" builddir
  _build_env_vcvars=""
  _build_env_vcvars_arch=""
  builddir="$vs/VC/Auxiliary/Build"
  [[ -d "$builddir" ]] || return 1

  case "$arch" in
    x64)
      if [[ -f "$builddir/vcvars64.bat" ]]; then
        _build_env_vcvars="$builddir/vcvars64.bat"
        return 0
      fi
      ;;
    x86)
      if [[ -f "$builddir/vcvars32.bat" ]]; then
        _build_env_vcvars="$builddir/vcvars32.bat"
        return 0
      fi
      ;;
    arm64)
      if [[ -f "$builddir/vcvarsarm64.bat" ]]; then
        _build_env_vcvars="$builddir/vcvarsarm64.bat"
        return 0
      fi
      ;;
  esac

  if [[ -f "$builddir/vcvarsall.bat" ]]; then
    _build_env_vcvars="$builddir/vcvarsall.bat"
    _build_env_vcvars_arch="$arch"
    return 0
  fi
  return 1
}

_build_env_unset_msvc_env() {
  local name
  for name in INCLUDE LIB LIBPATH VCINSTALLDIR VCToolsInstallDir \
    VCToolsVersion VSINSTALLDIR WindowsSdkDir WindowsSDKVersion \
    UCRTVersion VSCMD_ARG_TGT_ARCH VSCMD_ARG_HOST_ARCH \
    VisualStudioVersion; do
    unset "$name"
  done
}

# Import the environment produced by vcvars into this shell.
_build_env_import_msvc_env() {
  local vs="$1" arch="$2" bat raw key val path_entry new_path found_path
  local IFS=';'

  if ! command -v cygpath >/dev/null 2>&1; then
    _build_env_err "cygpath is required to load the Visual Studio environment"
    return 1
  fi
  if ! _build_env_find_vcvars "$vs" "$arch"; then
    _build_env_err "vcvars script not found under $vs"
    return 1
  fi

  bat=$(mktemp "${TMPDIR:-/tmp}/build_env.XXXXXX.bat") || {
    _build_env_err "could not create a temporary file"
    return 1
  }
  {
    printf '@echo off\r\n'
    if [[ -n "$_build_env_vcvars_arch" ]]; then
      printf 'call "%s" %s >nul\r\n' \
        "$(cygpath -w "$_build_env_vcvars")" "$_build_env_vcvars_arch"
    else
      printf 'call "%s" >nul\r\n' "$(cygpath -w "$_build_env_vcvars")"
    fi
    printf 'if errorlevel 1 exit /b 1\r\n'
    printf 'set\r\n'
  } > "$bat"

  if ! raw=$(cmd //c call "$(cygpath -w "$bat")" 2>/dev/null); then
    rm -f "$bat"
    _build_env_err "failed to run $_build_env_vcvars"
    return 1
  fi
  rm -f "$bat"
  raw=${raw//$'\r'/}

  found_path=0
  while IFS='=' read -r key val; do
    [[ -z "$key" ]] && continue
    case "$key" in
      PATH | Path | path)
        new_path=""
        for path_entry in $val; do
          [[ -z "$path_entry" ]] && continue
          path_entry=$(cygpath -u "$path_entry" 2>/dev/null || printf '%s' "$path_entry")
          case ":$new_path:" in
            *":$path_entry:"*) ;;
            *) new_path="${new_path:+$new_path:}$path_entry" ;;
          esac
        done
        if [[ -n "$new_path" ]]; then
          PATH="$new_path"
          export PATH
          found_path=1
        fi
        ;;
      INCLUDE | LIB | LIBPATH | VCINSTALLDIR | VCToolsInstallDir | \
        VCToolsVersion | VSINSTALLDIR | WindowsSdkDir | WindowsSDKVersion | \
        UCRTVersion | VSCMD_ARG_TGT_ARCH | VSCMD_ARG_HOST_ARCH | \
        VisualStudioVersion)
        export "$key=$val"
        ;;
    esac
  done <<< "$raw"

  if [[ "$found_path" -ne 1 ]]; then
    _build_env_err "vcvars did not provide a PATH"
    return 1
  fi
  return 0
}

# Make the Ninja bundled with Visual Studio available when present. Ninja is
# only recorded as a fact elsewhere; a missing Ninja is not a hard error.
_build_env_setup_ninja() {
  local vs="$1" ninja_dir
  [[ -n "$vs" ]] || return 0
  ninja_dir="$vs/Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja"
  _build_env_prepend_path "$ninja_dir"
  return 0
}

_build_env_find_clang_bin() {
  local vs="$1" arch="$2" candidate dir
  local -a candidates=()

  if [[ -n "${CLANG_HOME:-}" ]]; then
    dir=$(_build_env_win_to_unix "${CLANG_HOME}")
    candidates+=("${dir%/}/bin")
  fi
  if [[ -n "$vs" ]]; then
    case "$arch" in
      x64) candidates+=("$vs/VC/Tools/Llvm/x64/bin") ;;
      arm64) candidates+=("$vs/VC/Tools/Llvm/ARM64/bin" "$vs/VC/Tools/Llvm/arm64/bin") ;;
      x86) candidates+=("$vs/VC/Tools/Llvm/x86/bin") ;;
    esac
  fi
  for candidate in \
    "$(printenv ProgramFiles 2>/dev/null)/LLVM/bin" \
    "$(printenv ProgramW6432 2>/dev/null)/LLVM/bin"; do
    [[ -n "${candidate%/LLVM/bin}" ]] && candidates+=("$(_build_env_win_to_unix "$candidate")")
  done

  for dir in "${candidates[@]}"; do
    if [[ -f "$dir/clang.exe" && -f "$dir/clang++.exe" ]]; then
      printf '%s\n' "${dir%/}"
      return 0
    fi
  done

  dir=$(command -v clang.exe 2>/dev/null) || return 1
  printf '%s\n' "$(dirname "$dir")"
}

_build_env_macos_clang() {
  local cc="" cxx=""
  if command -v xcrun >/dev/null 2>&1; then
    cc=$(xcrun --find clang 2>/dev/null) || cc=""
    cxx=$(xcrun --find clang++ 2>/dev/null) || cxx=""
  fi
  [[ -n "$cc" ]] || cc=$(command -v clang 2>/dev/null) || return 1
  [[ -n "$cxx" ]] || cxx=$(command -v clang++ 2>/dev/null) || return 1
  printf '%s\n%s\n' "$cc" "$cxx"
}

_build_env_macos_gcc() {
  local version cc cxx
  if command -v gcc >/dev/null 2>&1 &&
    ! gcc --version 2>/dev/null | head -n 1 | grep -qi 'clang'; then
    cc=$(command -v gcc)
    cxx=$(command -v g++ 2>/dev/null) || return 1
    printf '%s\n%s\n' "$cc" "$cxx"
    return 0
  fi
  for version in 20 19 18 17 16 15 14 13 12 11 10; do
    cc=$(command -v "gcc-$version" 2>/dev/null) || continue
    cxx=$(command -v "g++-$version" 2>/dev/null) || continue
    printf '%s\n%s\n' "$cc" "$cxx"
    return 0
  done
  return 1
}

_build_env_print_summary() {
  local host="$1" compiler="$2" cc="$3" cxx="$4"
  local cc_path cxx_path cc_version cxx_version ninja_path ninja_version cmake_path

  cc_path=$(command -v "$cc" 2>/dev/null) || cc_path="$cc"
  cxx_path=$(command -v "$cxx" 2>/dev/null) || cxx_path="$cxx"
  cc_version=$(_build_env_version_line "$cc")
  cxx_version=$(_build_env_version_line "$cxx")

  printf '\n'
  _build_env_info "build_env: $host / $compiler${BUILD_ENV_ARCH:+/$BUILD_ENV_ARCH}"
  _build_env_info "  CC:    $cc_path"
  _build_env_info "         $cc_version"
  _build_env_info "  CXX:   $cxx_path"
  _build_env_info "         $cxx_version"

  cmake_path=$(command -v cmake 2>/dev/null) || cmake_path=""
  if [[ -z "$cmake_path" ]]; then
    _build_env_err "warning: cmake not found on PATH"
  fi

  ninja_path=$(command -v ninja 2>/dev/null) || ninja_path=""
  if [[ -n "$ninja_path" ]]; then
    ninja_version=$(ninja --version 2>/dev/null)
    _build_env_info "  ninja: $ninja_path ($ninja_version)"
  else
    _build_env_info "  ninja: not found"
  fi

}

_build_env_main() {
  local requested="${1:-}"
  local host cc cxx vs clang_bin arch msvc_version ninja_found resolved_compiler

  if [[ $# -gt 1 ]]; then
    _build_env_usage
    return 1
  fi
  case "$requested" in
    -h | --help | help)
      _build_env_usage
      return 0
      ;;
    "" | msvc | msvc-2022 | msvc-2026 | gcc | clang) ;;
    *)
      _build_env_err "unknown compiler: $requested"
      _build_env_usage
      return 1
      ;;
  esac

  host=$(_build_env_host) || return 1
  if [[ -z "$requested" ]]; then
    case "$host" in
      windows) requested=msvc ;;
      linux) requested=gcc ;;
      macos) requested=clang ;;
    esac
  fi

  msvc_version=""
  case "$requested" in
    msvc-2022) msvc_version=2022 ;;
    msvc-2026) msvc_version=2026 ;;
  esac
  resolved_compiler="$requested"

  # Restore the PATH that existed before the first run, so re-sourcing does
  # not keep appending entries.
  if [[ -n "${_BUILD_ENV_BASE_PATH:-}" ]]; then
    PATH="$_BUILD_ENV_BASE_PATH"
  else
    _BUILD_ENV_BASE_PATH="$PATH"
  fi
  export PATH

  vs=""
  arch=""

  case "$host:$requested" in
    windows:msvc | windows:msvc-2022 | windows:msvc-2026)
      arch=$(_build_env_arch) || return 1
      vs=$(_build_env_find_vs "$msvc_version") || {
        if [[ -n "$msvc_version" ]]; then
          _build_env_err "Visual Studio $msvc_version with the C++ workload was not found"
        else
          _build_env_err "Visual Studio with the C++ workload was not found"
        fi
        _build_env_err "install Visual Studio or Build Tools with 'Desktop development with C++'"
        return 1
      }
      _build_env_unset_msvc_env
      _build_env_import_msvc_env "$vs" "$arch" || return 1
      if ! command -v cl >/dev/null 2>&1; then
        _build_env_err "cl.exe not found after loading the Visual Studio environment"
        return 1
      fi
      cc=cl.exe
      cxx=cl.exe
      _build_env_setup_ninja "$vs"
      case "${VisualStudioVersion:-}" in
        17.*) resolved_compiler="msvc-2022" ;;
        18.*) resolved_compiler="msvc-2026" ;;
        *)
          _build_env_err "unsupported Visual Studio version: '${VisualStudioVersion:-unknown}' (only 17.x and 18.x are supported)"
          return 1
          ;;
      esac
      if [[ -n "$msvc_version" && "$resolved_compiler" != "msvc-$msvc_version" ]]; then
        _build_env_err "requested msvc-$msvc_version but loaded Visual Studio ${VisualStudioVersion:-unknown}"
        return 1
      fi
      ;;

    windows:clang)
      arch=$(_build_env_arch) || return 1
      vs=$(_build_env_find_vs) || vs=""
      _build_env_unset_msvc_env
      if [[ -n "$vs" ]]; then
        _build_env_import_msvc_env "$vs" "$arch" || return 1
      else
        _build_env_err "warning: Visual Studio not found; Clang will have no MSVC environment"
      fi
      clang_bin=$(_build_env_find_clang_bin "$vs" "$arch" 2>/dev/null) || {
        _build_env_err "clang not found; install LLVM or use CLANG_HOME to point at it"
        return 1
      }
      _build_env_prepend_path "$clang_bin"
      if ! command -v clang >/dev/null 2>&1 ||
        ! command -v clang++ >/dev/null 2>&1; then
        _build_env_err "clang/clang++ not found after adding $clang_bin"
        return 1
      fi
      if ! clang --version 2>/dev/null | grep -qi 'windows-msvc'; then
        _build_env_err "warning: clang does not target windows-msvc; the MSVC environment may not apply"
      fi
      cc=clang
      cxx=clang++
      _build_env_setup_ninja "$vs"
      ;;

    windows:gcc)
      _build_env_unset_msvc_env
      _build_env_require gcc "install MSYS2/MinGW and run from the MinGW shell" || return 1
      _build_env_require g++ "install MSYS2/MinGW and run from the MinGW shell" || return 1
      cc=gcc
      cxx=g++
      vs=$(_build_env_find_vs) || vs=""
      _build_env_setup_ninja "$vs"
      ;;

    linux:gcc)
      _build_env_require gcc "install GCC, e.g. build-essential on Debian/Ubuntu" || return 1
      _build_env_require g++ "install GCC, e.g. build-essential on Debian/Ubuntu" || return 1
      cc=gcc
      cxx=g++
      ;;

    linux:clang)
      _build_env_require clang "install Clang, e.g. the clang package" || return 1
      _build_env_require clang++ "install Clang, e.g. the clang package" || return 1
      cc=clang
      cxx=clang++
      ;;

    macos:clang)
      local mac_compilers
      mac_compilers=$(_build_env_macos_clang) || {
        _build_env_err "clang not found; install the Xcode command line tools"
        return 1
      }
      cc=$(printf '%s\n' "$mac_compilers" | sed -n '1p')
      cxx=$(printf '%s\n' "$mac_compilers" | sed -n '2p')
      ;;

    macos:gcc)
      local mac_gcc
      mac_gcc=$(_build_env_macos_gcc) || {
        _build_env_err "GCC not found; install it with 'brew install gcc'"
        return 1
      }
      cc=$(printf '%s\n' "$mac_gcc" | sed -n '1p')
      cxx=$(printf '%s\n' "$mac_gcc" | sed -n '2p')
      ;;

    *)
      _build_env_err "unsupported host/compiler combination: $host/$requested"
      return 1
      ;;
  esac

  ninja_found=0
  if command -v ninja >/dev/null 2>&1; then
    ninja_found=1
  fi

  export CC="$cc"
  export CXX="$cxx"
  export BUILD_ENV_HOST="$host"
  export BUILD_ENV_COMPILER="$resolved_compiler"
  export BUILD_ENV_NINJA="$ninja_found"
  export BUILD_ENV_ARCH="$arch"

  _build_env_print_summary "$host" "$resolved_compiler" "$cc" "$cxx"
  return 0
}

if [[ "${BASH_SOURCE[0]}" == "$0" ]]; then
  printf 'build_env.sh: this script must be sourced, e.g.:\n' >&2
  printf '  source %s msvc\n' "${BASH_SOURCE[0]}" >&2
  exit 1
fi

_build_env_main "$@"
return $?
