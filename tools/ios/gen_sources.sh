#!/usr/bin/env bash
# Generates the ROM-derived sources the build compiles, RecompiledFuncs/ (N64Recomp) and rsp/aspMain.cpp (RSPRecomp),
# from ROMs kept OUTSIDE the repository, so no game file sits in the project tree. Both outputs are gitignored: never
# commit them, and never share a build made from them (docs/ios.md, "Game files and copyright").
#
#   RUSH2_ROM_DIR=~/Rush2ROM bash tools/ios/gen_sources.sh
#   bash tools/ios/gen_sources.sh --inputs-hash      prints the hash of the inputs, nothing else
#
# RUSH2_ROM_DIR (default ~/Rush2ROM) holds rush2.us.z64 and rush2.us.recomp.z64, made from your own cartridge dump by
# `python3 tools/extract.py <dump> ~/Rush2ROM`. The recompilers are macOS builds of lib/N64ModernRuntime/N64Recomp in
# tmp/n64recomp-build (tools/ios/build_host_tools.sh, run from here when missing). tools/ios/build_app.sh runs all this.
# After generating, the hash of the inputs (the two configs, the symbols, the N64Recomp commit) goes to
# tmp/ios-gen/inputs.sha1; build_app.sh regenerates when it differs, as tools/build.py does on desktop.
set -euo pipefail
SRC="$(cd "$(dirname "$0")/../.." && pwd)"
inputs_hash() {
    { cat "$SRC/us.toml" "$SRC/aspMain.us.toml" "$SRC/syms/rush2.us.syms.toml"
      git -C "$SRC/lib/N64ModernRuntime/N64Recomp" rev-parse HEAD 2>/dev/null || true; } | shasum | cut -d' ' -f1
}
if [ "${1:-}" = --inputs-hash ]; then inputs_hash; exit 0; fi
ROM_DIR="${RUSH2_ROM_DIR:-$HOME/Rush2ROM}"
TOOLS="$SRC/tmp/n64recomp-build"
GEN="$SRC/tmp/ios-gen"

for rom in rush2.us.z64 rush2.us.recomp.z64; do
    [ -f "$ROM_DIR/$rom" ] || { echo "$ROM_DIR/$rom not found (set RUSH2_ROM_DIR, see docs/ios.md)." >&2; exit 1; }
done
bash "$SRC/tools/ios/build_host_tools.sh"

# Copies of the configs with absolute paths: the recompilers resolve relative paths against the config's folder, and
# the ROMs aren't next to us.toml any more.
mkdir -p "$GEN"
# The recompilers write into tmp/ios-gen; only the files whose text changed are copied over, so an unchanged function
# keeps its time stamp and isn't compiled again.
rm -rf "$GEN/RecompiledFuncs"
mkdir -p "$GEN/RecompiledFuncs" "$SRC/RecompiledFuncs" "$SRC/rsp"
sed -e "s|^output_func_path = .*|output_func_path = \"$GEN/RecompiledFuncs\"|" \
    -e "s|^symbols_file_path = .*|symbols_file_path = \"$SRC/syms/rush2.us.syms.toml\"|" \
    -e "s|^rom_file_path = .*|rom_file_path = \"$ROM_DIR/rush2.us.recomp.z64\"|" \
    "$SRC/us.toml" > "$GEN/us.toml"
sed -e "s|^rom_file_path = .*|rom_file_path = \"$ROM_DIR/rush2.us.z64\"|" \
    -e "s|^output_file_path = .*|output_file_path = \"$GEN/aspMain.cpp\"|" \
    "$SRC/aspMain.us.toml" > "$GEN/aspMain.us.toml"

"$TOOLS/N64Recomp" "$GEN/us.toml"
"$TOOLS/RSPRecomp" "$GEN/aspMain.us.toml"
rsync -r --checksum --delete "$GEN/RecompiledFuncs/" "$SRC/RecompiledFuncs/"
cmp -s "$GEN/aspMain.cpp" "$SRC/rsp/aspMain.cpp" || cp "$GEN/aspMain.cpp" "$SRC/rsp/aspMain.cpp"
inputs_hash > "$GEN/inputs.sha1"
echo "Generated RecompiledFuncs/ and rsp/aspMain.cpp (gitignored)."
