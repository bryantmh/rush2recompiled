#!/usr/bin/env bash
# Builds the macOS tools the iOS build runs on the Mac, once (docs/ios.md):
#   tmp/n64recomp-build/{N64Recomp,RSPRecomp}  the recompilers (tools/ios/gen_sources.sh)
#   tmp/host-tools/{file_to_c,spirv_cross_msl} RT64's shader tools, looked up on PATH by the iOS build
#
#   bash tools/ios/build_host_tools.sh
set -euo pipefail
SRC="$(cd "$(dirname "$0")/../.." && pwd)"
HOST=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_SYSROOT=macosx)

if [ ! -x "$SRC/tmp/n64recomp-build/N64Recomp" ] || [ ! -x "$SRC/tmp/n64recomp-build/RSPRecomp" ]; then
    cmake -S "$SRC/lib/N64ModernRuntime/N64Recomp" -B "$SRC/tmp/n64recomp-build" "${HOST[@]}"
    cmake --build "$SRC/tmp/n64recomp-build" --target N64Recomp RSPRecomp
fi
if [ ! -x "$SRC/tmp/host-tools/file_to_c" ] || [ ! -x "$SRC/tmp/host-tools/spirv_cross_msl" ]; then
    cmake -S "$SRC/tools/ios/host_tools" -B "$SRC/tmp/host-tools-build" "${HOST[@]}"
    cmake --build "$SRC/tmp/host-tools-build" --target file_to_c spirv_cross_msl
    mkdir -p "$SRC/tmp/host-tools"
    cp "$SRC/tmp/host-tools-build/file_to_c" "$SRC/tmp/host-tools-build/spirv_cross_msl" "$SRC/tmp/host-tools/"
fi
echo "Host tools ready."
