# Rush 2 Recompiled: technical notes

How the port works, how the ROM is laid out, and how to build it. For the player-facing overview, see the [README](../README.md).

## Status

- Game code recompiles (1,596 functions across 3 code segments) and is playable through menus and races.
- Uses the standard N64: Recompiled launcher and config menu ([RecompFrontend](https://github.com/N64Recomp/RecompFrontend)).
- Aspect ratio (Settings > Graphics): **Original (4:3)**, **16:9**, or **Fill** (matches the window, any width).
  The 3D view is widened by extending each player view's scissor to the full framebuffer (hook in `us.toml`),
  which also removes the original top/bottom overscan border; 2D menus stay in the centered 4:3 area. The animated
  "RUSH2" menu background is a 3D mesh that ends just past the 4:3 edges, so its outer vertex columns are moved out
  (texture coordinates included) to continue the pattern to the window edges (`src/widescreen.cpp`, hook in
  `us.toml`). Full-screen fill widgets such as the pause menu's dimming are stretched to the window (`src/hud.cpp`).
- HUD placement (Settings > Graphics): **Original (4:3)**, **16:9**, or **Edge** (window edges). Race HUD widgets in
  the left/right third of the screen get an RT64 rect alignment so they move outward, grouped with any widgets they
  touch so multi-part elements stay together; text the HUD prints itself (laps left, lap times) is anchored by
  its position. Menus are untouched (`src/hud.cpp`, hooks in `us.toml`).
- High framerate (Settings > Graphics > Framerate = Display): the game runs at 30 fps and RT64 interpolates to
  the display's refresh rate. Every 3D matrix is tagged with a stable RT64 matrix group ID (scene graph node index,
  camera per view, world-space polygon slot), so identical cars and their wheels are never mixed up; IDs change on
  teleports and camera cuts so those snap instead of sweeping (`src/interpolation.cpp`, hooks in `us.toml`).
  RT64 pairs each frame's scenes (one per split screen view) with the previous frame's by their projections' IDs
  when both are tagged, not by closest camera matrix: in the 2+ player race start flyover both cameras sweep
  together, and closest-matrix pairing swapped the views in about 16 of the flyover's 40 frames, leaving them
  uninterpolated (`matchScenes` in `src/hle/rt64_game_frame.cpp`, `lib/patches/rt64.patch`). The hitch at the start
  of every race is the game's own frame pacing, not interpolation: see `docs/race_start_hitch.md`.
  **Variable** also targets the display's refresh rate, but doesn't assume it is reached. Display and Manual count
  out a fixed number of evenly spaced frames per game frame and drop the last ones when they can't all be shown in
  time (an external frame limiter, a GPU that can't keep up), which stutters. Variable draws each interpolated frame
  once the one before it has been presented, at the point between the two game frames that the clock shows then, so
  motion stays even at whatever rate frames really reach the display. The game frames sit on a timeline that follows
  when the game submits them, smoothed so a slightly early or late frame doesn't shift the picture. It is in
  `lib/patches/rt64.patch` (`variableFrames` in `src/hle/rt64_workload_queue.cpp`, the `shown` counter set in
  `src/hle/rt64_present_queue.cpp`); the option itself is added by the ultramodern and RecompFrontend patches.
- Level of detail (Settings > Graphics): **Original** or **Off**. Off draws every model at its most detailed LOD and
  turns off the per-model cull distance from its LOD table, by zeroing the camera distance the model draw function
  computes. Models whose LOD the game selects explicitly are untouched (`src/lod.cpp`, hook in `us.toml`).
- Split screen (Settings > Graphics): **Top and Bottom** (original) or **Side by Side** for 2 player races, taking
  effect at the next race. Side by side rewrites the two race views after the game sets them up into halves that keep
  the single player view's vertical field of view and, in widescreen, are each sized to half of the widened screen;
  the black line between the views becomes a column. The 2 player HUD moves with them: each element goes from its
  place in its player's top or bottom half to the same place in their left or right half, the shared track map is
  centered on the line, and in widescreen each half's elements anchor to that half (`src/splitscreen.cpp`,
  `src/hud.cpp`, hooks in `us.toml`).
- Fonts (Settings > Graphics): **Original** or **HD** (default). HD enables a built-in RT64
  texture pack (`assets/rush2_hires_fonts.rtz`, copied into the mods folder at startup) with every font and the race
  HUD's numbers and "MPH" label redrawn as vector art; no original pixels are packed. Regular fonts use Inter with each
  font's weight, outline and layout fitted to the original sheet, the squared fonts use a hand-made squared glyph set,
  and the HUD digits are Inter with a fitted slant, gradient and drop shadow. The game's image loader is hooked to
  clamp tiles in T, since its tiles are taller than the images and RT64 would otherwise hash leftover TMEM
  (`src/fonts.cpp`). The SVGs live in `tools/font_pack/svg` and `tools/font_pack/hud_svg`; `tools/build_font_pack.py`
  regenerates them (from a font table dump, `RUSH2_DUMP_FONT_TABLES=<path>`, and RT64 texture dumps for the HUD) and
  builds the pack.
- Controller Pak saves (players and their records): controller 1 has an emulated Controller Pak stored as a standard
  32KB `.mpk` image in `%LOCALAPPDATA%\Rush2Recompiled\saves\rush2.n64.us.mpk` (same format as emulator `.mpk` files).
  Controller 2 reports a Rumble Pak. Controller 1 rumbles as well: a hook in the game's pak thread registers the
  port with the rumble code when its Controller Pak initializes (`src/pak.cpp`, `us.toml`).
  The save menu hides the pak: CREATE PLAYER skips the controller list and goes to name entry (creating the Rush 2
  note without asking), and player names and prompts drop the pak number and Controller Pak wording (`src/pak.cpp`).
  Deleting a player (Records > DELETE PLAYER, or L+R in the list the full-slots prompt opens) also drops its 2049
  car options and 2049/SF Rush records (sections of `saves/rush2.n64.us.json`, `src/data_files.cpp`).
- Players (Settings > Players, replacing the frontend's Controls tab): each of the two players gets a controller
  (**Auto**: the first unassigned controller to press a button; **None**; or a specific controller, remembered across
  launches by GUID and serial) and the keyboard goes to either player or neither. Choosing the other player's
  controller swaps the two (`src/input.cpp`, `src/players_tab.cpp`, saved to `players.json` "controllers").
- Controls (the game's Controls screen, from Setup or the pause menu): A on a row waits for the next button, trigger,
  stick direction or key on that player's controller or keyboard and binds it; an input another row used moves to this
  row's old input. Keyboard steering takes a left and a right key. SAVE / RESET / CANCEL sit under the rows (Start
  saves, B cancels, L+R resets). Rows show the bound input's PlayStation, Xbox or keyboard glyph, rendered from
  PromptFont by `tools/build_button_glyphs.py` into `assets/button_glyphs.bin` and drawn as RT64 texture rectangles.
  The game's own binding table is locked to its default N64 layout; in races each player's bindings are turned into
  that layout, and menus use a fixed layout (`src/controls.cpp`, `src/controls_menu.cpp`, saved to `players.json` "bindings").
- Rush 2049 wings (Settings > Rush 2049): select your own San Francisco Rush 2049 (USA) ROM on the tab, then turn on
  **Wings**. Hold the WINGS button (a row added to the game's Controls screen while Wings is on) while
  all four wheels are more than 5 ft off the ground to spread the wings, and steer pitch and roll with the stick. The
  physics, the three wing styles (one per player, chosen on the tab), the slide-out animation, the flames and the wind
  sound match Rush 2049's code. The wing model and sound are read from the 2049 ROM at runtime (`src/rush2049/wings*.cpp`,
  hooks in `us.toml`).
- Rush 2049 tracks (Settings > Rush 2049, **Rush 2049 Tracks**, on by default once the ROM is selected): the six race
  tracks of San Francisco Rush 2049 are added to the track select after Rush 2's own, with a generated map model and
  name logo each. They are converted from the 2049 ROM when raced (`src/rush2049/track2049_convert.cpp`; the Python
  prototype and checks are in `tools/rush2049/`) and run in a borrowed track slot whose files and per-track tables
  are swapped while the 2049 track is raced (`src/rush2049/track2049.cpp`, `src/rush2049/track2049_menu.cpp`). The game heap is moved
  to 0x80400000-0x80900000 to fit them (`src/assets.cpp`). Notes: `docs/rush2049_port_plan.md`,
  `docs/rush2049_research/`.

Threading notes: game threads are cooperative under the runtime, so the four busy-wait loops on the pending
graphics task counter yield (hooks in `us.toml`), and `osStartThread`/`osStopThread` use libultra semantics
(`src/threads.cpp`) because the game stops/starts other threads around critical sections.

## How the ROM is laid out

| Segment | ROM | RAM | Notes |
|---|---|---|---|
| boot | `0x1000` (uncompressed) | `0x80000400` | libultra, libaudio, inflate routine; text ends at `0x80018800` |
| main | `0xAFD0C0` (raw deflate) | `0x800539E0` | game code, inflated by the boot thread; text to `0x800BCBB0`, bss to `0x80125C90` |
| ovl | `0xB3D20E` (raw deflate) | `0x803AA800` | dynamically loaded/unloaded by `func_800A62C0` |

Microcode: graphics is F3DEX2 (`F3DEX.NoN fifo 2.07`, text `0x800196F0`), handled by RT64.
Audio is libultra `aspMain` (text `0x800188D0`, data `0x8001C680`), recompiled with RSPRecomp.

Because the game decompresses its own code, `tools/extract.py` builds `rush2.us.recomp.z64`: the original ROM
with the code segments appended uncompressed at fake ROM addresses (`0x01000000`, `0x01080000`). The symbol file
places the sections there, and hooks in `us.toml` call `load_overlays` with those fake addresses right after the game
inflates each segment, so function pointer lookups resolve.

## Platforms

| Platform | Built on | How | Notes |
|---|---|---|---|
| Windows | Windows PC | `python tools/build.py` (below) | the main development platform |
| Linux (AppImage) | WSL or Linux | `tools/build_linux.sh` | [docs/linux.md](linux.md) |
| macOS | Mac (GitHub Actions) | `tools/build_macos.sh` | [docs/macos.md](macos.md) |
| iOS (iPhone, iPad) | Mac | `tools/ios/build_app.sh <dump>` | [docs/ios.md](ios.md): folder map, dependencies, signing; the build makes no release and the app must not be shared |

## Building (Windows)

Requirements: Visual Studio 2022+ Build Tools (C++), LLVM/clang-cl, CMake, Ninja, Python 3 with `spimdisasm`.
Submodule versions (runtime, RT64, RecompFrontend) match BanjoRecomp's, and the recompiler must be built from
`lib/N64ModernRuntime/N64Recomp` so its output matches the runtime's `recomp.h`.

```sh
# 1. Tools
git clone --recurse-submodules https://github.com/N64Recomp/N64Recomp ref/N64Recomp
git clone https://github.com/shygoo/n64sym ref/n64sym      # signature database for libultra naming
cmake -S lib/N64ModernRuntime/N64Recomp -B build-n64recomp -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-n64recomp --target N64RecompCLI RSPRecomp   # copy the exes to .tools/

# 2. Prepare ROM images and symbols
py tools/extract.py "Rush 2 - Extreme Racing.n64"
py tools/gen_syms.py          # only needed if syms/ changes

# 3. Recompile
.tools/N64Recomp.exe us.toml
.tools/RSPRecomp.exe aspMain.us.toml

# 4. Build the executable
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl
cmake --build build
```

`tools/vsenv.bat <command>` runs a command inside the MSVC x64 developer environment.

## Running

```sh
build/Rush2Recompiled.exe [path/to/rom] [--show-console] [--debug-rumble]
```

`--debug-rumble` prints Rumble Mode > Enhanced's detected impacts and each side's thump (impact) and screech levels
(and whether they play on a DualSense's actuators, a Steam Controller's tones, an Xbox pad's triggers, a matched pair of motors or uneven grip motors) to the console (use it with `--show-console`), for tuning the thresholds in
`src/rumble.cpp`, `src/input.cpp`, `src/dualsense_haptics.cpp` and `src/steam_haptics.cpp` (`tools/steam_haptic_tone.py` plays one Steam Controller tone outside the game; every DualSense and Steam device gets its own haptics thread, a DualSense matched to its sound device by device container). The player-facing Rumble Mode, Rumble Strength, Crash Rumble and Road Rumble are per save profile in the Controls tab (`src/controls_tab.cpp`, saved to `players.json` "control_profiles" by `src/control_profiles.cpp`; the first run moves the old General tab values in).

The game starts as soon as a valid ROM is found: one stored from an earlier run, one passed on the command line, or one
next to the executable (or in its parent folder). Otherwise a launcher asks you to locate the ROM.
Settings and the ROM copy live in `%LOCALAPPDATA%\Rush2Recompiled`, or next to the executable in portable mode
(General tab > Data Location, which creates `portable.txt` and copies your data over on the next launch). Players are assigned in the config menu's Players
tab and buttons are bound in the game's own Controls screen.

## Releases

Pushing master builds the pushed commit and publishes it as a GitHub release (`tools/hooks/pre-push` runs
`tools/release.py`). The commit is exported to `.release/src` and built in `.release/build`, so uncommitted work never
ships; a failed build stops the push. Enable the hook once per clone with `git config core.hooksPath tools/hooks`, and
skip it for a push with `git push --no-verify`. Needs `gh` logged in and the ROM images from `tools/extract.py`.
The release also carries the Linux AppImage, built from the same export by `tools/build_linux.sh` in WSL (the
`Ubuntu` distro with the packages listed in that script, `docs/linux.md`); a failed Linux build stops the push too.

Once the release is up, its change list is posted to Discord by `tools/discord_release_notify.py`. The webhook URL is
read from `DISCORD_WEBHOOK_URL` or the gitignored `.discord_webhook` file in the repo root, and never committed; with
neither set the announcement is skipped, and a Discord failure never fails the push. To check the formatting or repost
a release: `py tools/discord_release_notify.py --notes notes.md --tag v1.0.17 [--repo owner/name] [--dry-run]`.
