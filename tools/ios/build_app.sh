#!/usr/bin/env bash
# From a fresh clone and your own Rush 2 (USA) cartridge dump to Rush2Recompiled.app, in one command (docs/ios.md).
#
#   bash tools/ios/build_app.sh <Rush 2 USA dump (.z64/.n64/.v64)> [iphoneos|iphonesimulator]   (default iphoneos)
#
# Steps, each skipped when its output is already there and up to date:
#   0. check the Mac's tools (Xcode, iOS SDK, Metal toolchain, CMake, Ninja, Python 3, submodules), with the fix for
#      each one missing
#   1. tools/extract.py: the dump -> rush2.us.z64 and rush2.us.recomp.z64 in RUSH2_ROM_DIR (default ~/Rush2ROM,
#      outside the repository)
#   2. tools/ios/build_host_tools.sh: the macOS tools (recompilers, shader tools)
#   3. tools/ios/gen_sources.sh: RecompiledFuncs/ and rsp/aspMain.cpp (gitignored), again whenever us.toml,
#      aspMain.us.toml or the symbols changed (after a git pull)
#   4. tools/ios/build_deps.sh: SDL3, sdl2-compat and FreeType for iOS, then configure tmp/ios-sim[-dev]
#   5. build: tmp/ios-sim-dev/Rush2Recompiled.app (device) or tmp/ios-sim/Rush2Recompiled.app (simulator)
# Then, for a device: tools/ios/make_profile.sh once, and tools/ios/device_run.sh to sign, install and launch.
# The build puts rush2.us.z64 from RUSH2_ROM_DIR in the app, so the app never asks for it. The other games are not part
# of the build: tools/ios/add_game.sh copies them into the app's Documents (docs/ios.md, "Adding the other games").
# A built app holds the game: install it on your own devices only, never share it.
set -euo pipefail
[ $# -ge 1 ] || { sed -n 4p "$0" >&2; exit 2; }
SRC="$(cd "$(dirname "$0")/../.." && pwd)"
DUMP="$1"; SDK="${2:-iphoneos}"
case "$SDK" in iphoneos|iphonesimulator) ;; *) sed -n 4p "$0" >&2; exit 2 ;; esac
export RUSH2_ROM_DIR="${RUSH2_ROM_DIR:-$HOME/Rush2ROM}"
TREE="$SRC/tmp/ios-sim"; [ "$SDK" = iphoneos ] && TREE="$SRC/tmp/ios-sim-dev"
[ -f "$DUMP" ] || { echo "$DUMP not found." >&2; exit 1; }

# 0. Prerequisites (docs/ios.md, "1. Prepare the Mac"). Every problem is listed with its fix before stopping.
missing=0
need() { echo "Missing: $1" >&2; echo "    fix: $2" >&2; missing=1; }
if ! xcrun --sdk iphoneos --show-sdk-path > /dev/null 2>&1; then
    need "Xcode with the iOS SDK (the Command Line Tools alone are not enough)" \
         "install Xcode from the App Store, open it once, then: sudo xcode-select -s /Applications/Xcode.app && xcodebuild -downloadPlatform iOS"
elif ! xcrun -sdk iphoneos metal --version > /dev/null 2>&1; then
    need "the Metal toolchain" "xcodebuild -downloadComponent MetalToolchain"
fi
for tool in cmake ninja python3 git; do
    command -v "$tool" > /dev/null || need "$tool" "brew install cmake ninja python git   (Homebrew: https://brew.sh)"
done
if command -v cmake > /dev/null; then
    ver="$(cmake --version | sed -n 's/^cmake version \([0-9]*\)\.\([0-9]*\).*/\1 \2/p')"
    set -- $ver
    { [ "${1:-0}" -gt 3 ] || { [ "${1:-0}" -eq 3 ] && [ "${2:-0}" -ge 20 ]; }; } || need "CMake 3.20 or newer" "brew upgrade cmake"
fi
[ -f "$SRC/lib/rt64/CMakeLists.txt" ] && [ -f "$SRC/lib/N64ModernRuntime/N64Recomp/CMakeLists.txt" ] \
    || need "the submodules" "git -C \"$SRC\" submodule update --init --recursive"
[ "$missing" = 0 ] || exit 1

# 1. The ROMs, outside the repository.
if [ ! -f "$RUSH2_ROM_DIR/rush2.us.z64" ] || [ ! -f "$RUSH2_ROM_DIR/rush2.us.recomp.z64" ]; then
    python3 "$SRC/tools/extract.py" "$DUMP" "$RUSH2_ROM_DIR"
fi
# 2. Mac tools.
bash "$SRC/tools/ios/build_host_tools.sh"
# 3. Generated sources: gen_sources.sh records the hash of its inputs, so a pull that changed them regenerates.
if [ ! -d "$SRC/RecompiledFuncs" ] || [ ! -f "$SRC/rsp/aspMain.cpp" ] \
    || [ "$(bash "$SRC/tools/ios/gen_sources.sh" --inputs-hash)" != "$(cat "$SRC/tmp/ios-gen/inputs.sha1" 2>/dev/null)" ]; then
    bash "$SRC/tools/ios/gen_sources.sh"
fi
# 4. Dependencies: built once, or again when a version is overridden (SDL3_TAG, SDL2_COMPAT_TAG, FREETYPE_TAG).
if [ ! -f "$TREE/build.ninja" ] || [ -n "${SDL3_TAG:-}${SDL2_COMPAT_TAG:-}${FREETYPE_TAG:-}" ]; then
    bash "$SRC/tools/ios/build_deps.sh" "$SDK"
fi
# 5. Configure again (CMake looks for the ROM in RUSH2_ROM_DIR then, and picks up a changed RecompiledFuncs/), build.
mkdir -p "$SRC/tmp"
PATH="$SRC/tmp/host-tools:$PATH" cmake "$TREE" > "$SRC/tmp/ios-configure.log" 2>&1 \
    || { tail -30 "$SRC/tmp/ios-configure.log"; echo "Configure failed: tmp/ios-configure.log" >&2; exit 1; }
echo "Building $TREE (the first build takes a while; log: tmp/ios-build.log)"
PATH="$SRC/tmp/host-tools:$PATH" cmake --build "$TREE" > "$SRC/tmp/ios-build.log" 2>&1 \
    || { tail -30 "$SRC/tmp/ios-build.log"; echo "Build failed: tmp/ios-build.log" >&2; exit 1; }
echo "Built $TREE/Rush2Recompiled.app"
