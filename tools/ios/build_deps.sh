#!/usr/bin/env bash
# Builds the libraries the iOS port needs that Homebrew can't give (it only has macOS builds) and configures the game
# for iOS. Everything lands in tmp/ (gitignored). Notes: docs/ios.md.
#
#   bash tools/ios/build_deps.sh [iphonesimulator|iphoneos]      (default iphonesimulator)
#
#   SDL3 + sdl2-compat (dynamic, embedded in the app)  -> tmp/ios-deps3[-dev]
#   FreeType (static)                                  -> tmp/ios-deps[-dev]
#   the game, configured with Ninja                    -> tmp/ios-sim[-dev]
#
# The ROM-derived sources (RecompiledFuncs/, rsp/aspMain.cpp) must exist first: tools/ios/gen_sources.sh.
set -euo pipefail
# Versions: the tags last tested together (2026-12-05, docs/ios.md, "Dependencies"). To try others, set the variable,
# a tag or a branch: `SDL3_TAG=main SDL2_COMPAT_TAG=main bash tools/ios/build_app.sh <dump>`. A clone whose version
# differs is replaced. If it works, put the new tags here and in docs/ios.md; if tools/ios/sdl2_compat/patch.py
# warns, a fix no longer matches the new sdl2-compat.
SDL3_TAG="${SDL3_TAG:-release-3.4.22}"
SDL2_COMPAT_TAG="${SDL2_COMPAT_TAG:-release-2.32.74}"
FREETYPE_TAG="${FREETYPE_TAG:-VER-2-13-3}"
SRC="$(cd "$(dirname "$0")/../.." && pwd)"
SDK="${1:-iphonesimulator}"
case "$SDK" in
    iphonesimulator) TAG="" ;;
    iphoneos) TAG="-dev" ;; # Device builds keep their own folders.
    *) echo "usage: $0 [iphonesimulator|iphoneos]" >&2; exit 2 ;;
esac
DEPS="$SRC/tmp/ios-deps$TAG"
DEPS3="$SRC/tmp/ios-deps3$TAG"
COMMON=(-G Ninja -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT="$SDK" -DCMAKE_OSX_ARCHITECTURES=arm64
        -DCMAKE_OSX_DEPLOYMENT_TARGET=17.0 -DCMAKE_BUILD_TYPE=Release)

if [ ! -d "$SRC/RecompiledFuncs" ] || [ ! -f "$SRC/rsp/aspMain.cpp" ]; then
    echo "RecompiledFuncs/ or rsp/aspMain.cpp missing: run tools/ios/gen_sources.sh first (docs/ios.md)." >&2
    exit 1
fi

mkdir -p "$SRC/tmp"
# clone <url> <dir> <tag or branch>: a shallow clone, replaced when it holds another version (<dir>.version says which).
clone() {
    if [ -d "$2" ] && [ "$(cat "$2.version" 2>/dev/null)" != "$3" ]; then rm -rf "$2"; fi
    if [ ! -d "$2" ]; then
        git -c advice.detachedHead=false clone -q --depth 1 --branch "$3" "$1" "$2"
        echo "$3" > "$2.version"
    fi
}
echo "SDL3 $SDL3_TAG, sdl2-compat $SDL2_COMPAT_TAG, FreeType $FREETYPE_TAG"
clone https://github.com/libsdl-org/SDL.git "$SRC/tmp/SDL3-src" "$SDL3_TAG"
clone https://github.com/libsdl-org/sdl2-compat.git "$SRC/tmp/sdl2-compat-src" "$SDL2_COMPAT_TAG"
clone https://github.com/freetype/freetype.git "$SRC/tmp/freetype-src" "$FREETYPE_TAG"

# SDL3 (UIScene life cycle, required by the iOS 26+ SDK) and sdl2-compat on top, both dynamic (sdl2-compat has no
# static iOS build).
cmake -S "$SRC/tmp/SDL3-src" -B "$SRC/tmp/SDL3-ios$TAG" "${COMMON[@]}" -DCMAKE_INSTALL_PREFIX="$DEPS3" \
    -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF
cmake --build "$SRC/tmp/SDL3-ios$TAG" && cmake --install "$SRC/tmp/SDL3-ios$TAG"

python3 "$SRC/tools/ios/sdl2_compat/patch.py" "$SRC/tmp/sdl2-compat-src"
cmake -S "$SRC/tmp/sdl2-compat-src" -B "$SRC/tmp/sdl2compat-ios$TAG" "${COMMON[@]}" -DCMAKE_INSTALL_PREFIX="$DEPS3" \
    -DCMAKE_PREFIX_PATH="$DEPS3" -DSDL3_DIR="$DEPS3/lib/cmake/SDL3" -DSDL2COMPAT_TESTS=OFF
cmake --build "$SRC/tmp/sdl2compat-ios$TAG" && cmake --install "$SRC/tmp/sdl2compat-ios$TAG"

cmake -S "$SRC/tmp/freetype-src" -B "$SRC/tmp/freetype-ios$TAG" "${COMMON[@]}" -DCMAKE_INSTALL_PREFIX="$DEPS" \
    -DFT_DISABLE_BZIP2=ON -DFT_DISABLE_PNG=ON -DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_BROTLI=ON
cmake --build "$SRC/tmp/freetype-ios$TAG" && cmake --install "$SRC/tmp/freetype-ios$TAG"

cmake -S "$SRC" -B "$SRC/tmp/ios-sim$TAG" "${COMMON[@]}" -DCMAKE_PREFIX_PATH="$DEPS3;$DEPS" \
    -DCMAKE_FIND_ROOT_PATH="$DEPS3;$DEPS"
echo "Configured tmp/ios-sim$TAG. Device: bash tools/ios/device_run.sh <UDID> <identity> (docs/ios.md)."
