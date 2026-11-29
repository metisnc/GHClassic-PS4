#!/usr/bin/env bash
# Builds GH Classic for a jailbroken PS4 and packs it (PS4.md has the whole
# procedure). The PC build must have run first (scripts/play.sh or
# scripts/play.cmd with your disc): it makes the recompiled code
# (build/recomp/output), the compiled shaders (build/game/shaders), the clang
# and ld.lld (build/toolchain) and the Python with Pillow (build/venv) used here.
#
#   tools/ps4_build.sh <OpenOrbis' PS4Toolchain> <SMW's PS4 SDK> <ps4-kit> [build dir]
#
# Any folder of clang and ld.lld can stand in for llvm-mingw's with
# GHC_PS4_LLVM=<folder>. Ends with the .pkg in the build folder.
set -euo pipefail

OO="$(cd "$1" && pwd)"
SDK="$(cd "$2" && pwd)"
KIT="$(cd "$3" && pwd)"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="${4:-$ROOT/build/ps4}"

if [ -z "${GHC_PS4_LLVM:-}" ]; then
    GHC_PS4_LLVM="$(ls -d "$ROOT"/build/toolchain/llvm-mingw-*/bin 2>/dev/null | head -1)"
fi
if [ -z "$GHC_PS4_LLVM" ] || [ ! -d "$GHC_PS4_LLVM" ]; then
    echo "No clang and ld.lld: run the PC build first, or set GHC_PS4_LLVM" >&2
    exit 1
fi
# The PC build's venv has cmake's Ninja.
export PATH="$ROOT/build/venv/Scripts:$ROOT/build/venv/bin:$PATH"
PYTHON="$ROOT/build/venv/Scripts/python.exe"
[ -x "$PYTHON" ] || PYTHON="$ROOT/build/venv/bin/python"
[ -x "$PYTHON" ] || PYTHON=python3

# Windows' 260-character paths: the fetched dependencies' deep folders need
# Git's long paths (and a build folder close to the drive's root).
export GIT_CONFIG_COUNT=1 GIT_CONFIG_KEY_0=core.longpaths GIT_CONFIG_VALUE_0=true

if [ ! -f "$BUILD/build.ninja" ]; then
    cmake -S "$ROOT" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/ps4.toolchain.cmake" \
        -DOPENORBIS="$OO" -DGHC_PS4_SDK="$SDK" -DGHC_PS4_KIT="$KIT" -DGHC_PS4_LLVM="$GHC_PS4_LLVM" \
        -DGHC_GENERATED_DIR="$ROOT/build/recomp/output" -DGHC_ENABLE_LTO=OFF -DGHC_DEV_TOOLS=OFF \
        -DPython3_EXECUTABLE="$PYTHON"
fi
cmake --build "$BUILD"
"$ROOT/tools/ps4_pkg.sh" "$BUILD" "$OO" "$PYTHON"
