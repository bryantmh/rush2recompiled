#!/usr/bin/env bash
# Profiles a race on a Linux machine (the Steam Deck in Desktop Mode, over SSH): runs TRACK from a separate data folder
# (copies of the player's settings, their ROMs and mods linked, so saves and records aren't touched), silent, with
# RUSH2_GPU_LOG timestamped (a "[gpu]" line every 120 presented frames: frames per second = 120 / the gap between two
# lines) and a perf profile of every thread during the race (perf needs no root for a process it starts).
#
#   deck_profile.sh NAME TRACK SECONDS [graphics.json key=value ...] [-- ENV=VAL ...]
#
# Needs BIN (default /tmp/r2x/squashfs-root/usr/bin): the extracted AppImage (Rush2Recompiled-x86_64.AppImage
# --appimage-extract), its Rush2Recompiled replaced by the unstripped binary of the same build (~/rush2-linux/build in
# WSL, same BuildID) so perf has names. Output in /tmp/r2prof/NAME: game.log, perf.data. Then e.g.
#   perf report -i perf.data --sort comm -n --stdio            (samples per thread; 499 a second when busy)
#   perf report -i perf.data --comm "Gfx Thread" --sort symbol --stdio
# Example: deck_profile.sh night the_heights_night 70 rr_option=Variable -- RUSH2_TEST_RACE_DRONES=7
# docs/hitch_profiler.md#frame-rate-cap-the-render-thread-waits-on-the-gpu-every-frame has the Deck measurements.
set -u
NAME=$1; TRACK=$2; SECS=$3; shift 3
CFG=${CFG:-/home/deck/.config/Rush2Recompiled}
BIN=${BIN:-/tmp/r2x/squashfs-root/usr/bin}
DATA=/tmp/r2prof/data
OUT=/tmp/r2prof/$NAME
rm -rf "$DATA" "$OUT"; mkdir -p "$DATA" "$OUT"
for f in graphics general cheats games circuit npc_cars mods control_profile; do
    [ -f "$CFG/$f.json" ] && cp "$CFG/$f.json" "$DATA/$f.json"
done
for r in rush2.n64.us.z64 rush2049.z64 rush1.z64; do [ -f "$CFG/$r" ] && ln -s "$CFG/$r" "$DATA/$r"; done
ln -s "$CFG/mods" "$DATA/mods"
ENVS=()
while [ $# -gt 0 ]; do
    if [ "$1" = "--" ]; then shift; ENVS=("$@"); break; fi
    python3 - "$DATA/graphics.json" "${1%%=*}" "${1#*=}" <<'EOF'
import json, sys
p, k, v = sys.argv[1:]
c = json.load(open(p))
c[k] = v
json.dump(c, open(p, 'w'), indent=4)
EOF
    shift
done
# The desktop session's display (Desktop Mode).
P=$(pgrep -u "$(id -u)" plasmashell | head -1)
XA=$(tr '\0' '\n' < /proc/$P/environ | grep '^XAUTHORITY=' | cut -d= -f2)
# The screen stays on for the run (kde-inhibit): a dimmed or blanked screen makes the desktop show the window at
# 20 frames a second, which reads as a drop.
BUS=$(tr '\0' '\n' < /proc/$P/environ | grep '^DBUS_SESSION_BUS_ADDRESS=' | cut -d= -f2-)
cd "$BIN"
env DISPLAY=:0 WAYLAND_DISPLAY=wayland-0 XAUTHORITY="$XA" DBUS_SESSION_BUS_ADDRESS="$BUS" SDL_AUDIODRIVER=dummy \
    RUSH2_SIM=1 RUSH2_SIM_TURBO=0 RUSH2_SIM_SHOW=1 RUSH2_DATA_DIR="$DATA" RUSH2_TEST_RACE="$TRACK" RUSH2_TEST_RACE_CARS=0 \
    RUSH2_GPU_LOG=1 "${ENVS[@]}" \
    kde-inhibit --screenSaver --power perf record -q -F 499 -D 20000 -o "$OUT/perf.data" -- stdbuf -oL -eL ./Rush2Recompiled --input-script "1:A:$((SECS - 2))" 2>&1 \
    | python3 -u -c "import sys,time
t0=time.time()
for l in sys.stdin: sys.stdout.write('%7.2f %s' % (time.time()-t0, l))" > "$OUT/game.log" &
sleep "$SECS"
# Only the game (perf's own command line holds the same words, and it must stop on its own to save its data).
pkill -INT -f "^./Rush2Recompiled --input-script" 2>/dev/null
sleep 3
pkill -KILL -f "^./Rush2Recompiled --input-script" 2>/dev/null
wait
# The race's seconds (the "[fps]" lines once the cars light up or the race runs: skip the first 20 s of menus and load).
echo "fps each second (from 20 s):"
awk '$1 >= 20 && /\[fps\]/ {printf "%.0f ", $3; n++; s += $3; if (min == "" || $3 < min) min = $3; g = $NF; sub(/ms/, "", g)} END {printf "\nmean %.1f, worst second %.1f over %d s\n", s / n, min, n}' "$OUT/game.log"
echo "GPU per 120 frames (mean / worst ms, cube map redraw ms):"
grep -a "\[gpu\]" "$OUT/game.log" | awk '$1 >= 20' | sed -E 's/.*workload ([0-9.]+) ms \(worst ([0-9.]+)\).*cube maps ([0-9.]+) ms a redraw \(([0-9]+).*/\1\/\2 \3x\4/' | tr '\n' ' '; echo
