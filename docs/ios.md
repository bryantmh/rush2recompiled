# iOS port (iPhone and iPad)

Rush 2 Recompiled built as a native iOS app. It's the same game code as the desktop versions, compiled for arm64 and
drawn by RT64's Metal backend. There is no download: you build the app on your own Mac from your own Rush 2 ROM, and
install it on your own iPhone or iPad. The build puts that ROM inside the app, so the app never asks for it.

> **A built app holds the game.** The translated game code and your ROM are inside it. Install it only on your own
> devices; never share the `.app`, upload it or attach it to a release (see "Game files and copyright").

| | State |
|---|---|
| Device build (iPhone, iPad) | Builds, installs, boots to the launcher with the ROM built in |
| Rendering, memory, frame rate on a device | Not measured yet |
| Other games (SF Rush, Rush 2049, California Speed, arcade, PlayStation, Dreamcast) | Copied into Documents and imported at start: the SF Rush ROM was on a device; the arcade, PlayStation and Dreamcast paths were checked with stand-in files only |
| Heat and battery defaults | Done, not yet measured on a device (see "Heat and battery") |
| Simulator | Builds and boots, but RT64 can't draw there (see "Simulator") |
| Touch controls on iOS, App Store packaging | Not checked / not planned (see "Still to do") |

## Install from a Mac

What you need:
- A Mac that runs a current Xcode (Xcode 26 or newer; tested with Xcode 27.2 on macOS 27.2), Apple Silicon or Intel.
  About 1 GB of free space for the build, plus Xcode itself.
- A free Apple Account. A paid developer membership isn't needed.
- An iPhone or iPad on iOS 17 or newer, and a cable to connect it to the Mac the first time.
- Your own dump of **Rush 2: Extreme Racing USA** (`.z64`, `.n64` or `.v64`). Only the USA release works: its SHA-1
  as `.z64` is `01b0a31b1accc18061e8c85f6c5edf0dbd79f097`.
- A game controller is recommended (touch controls haven't been tuned for iOS yet).

Steps 1 to 3 are done once. After that, updating is step 4 and 5 again (see "Updating").

### 1. Prepare the Mac

1. **Xcode.** Install it from the Mac App Store, then open it once: it asks to install its components and to accept
   the license. Then, in Terminal:
   ```sh
   sudo xcode-select -s /Applications/Xcode.app/Contents/Developer   # use the full Xcode, not the Command Line Tools
   xcodebuild -downloadPlatform iOS                                    # the iOS SDK, if Xcode didn't install it
   xcodebuild -downloadComponent MetalToolchain                        # the shader compiler, a separate download
   ```
2. **Your Apple Account in Xcode.** Xcode > Settings > Accounts > **+** > Apple Account, and sign in. This creates
   your "Personal Team", which is what signs the app.
3. **Homebrew and the build tools.** If you don't have [Homebrew](https://brew.sh) yet, install it with the command on
   its home page. Then:
   ```sh
   brew install cmake ninja python git
   ```

You don't have to check all this by hand: `build_app.sh` (step 4) checks every tool first and prints the command that
fixes whatever is missing.

### 2. Get the source code

```sh
git clone --recursive https://github.com/bryantmh/rush2recompiled.git
cd rush2recompiled
```
`--recursive` matters: the renderer and the runtime are submodules. In a clone made without it, run
`git submodule update --init --recursive`. Every command below runs from the `rush2recompiled` folder.

### 3. Prepare the iPhone or iPad

1. Connect it to the Mac with the cable, unlock it, tap **Trust** and enter its passcode.
2. Turn on **Developer Mode**: Settings > Privacy & Security > Developer Mode (at the bottom), turn it on and let the
   device restart, then tap **Turn On** when it asks. The switch only appears once the device has been connected to a
   Mac with Xcode; if it isn't there, open Xcode > Window > Devices and Simulators with the device connected and
   unlocked, then look again.
3. Check that the Mac sees it:
   ```sh
   python3 tools/ios/signing_info.py
   ```
   Your device should be listed with "Developer Mode: enabled".

### 4. Build the app

```sh
bash tools/ios/build_app.sh "/path/to/Rush 2 - Extreme Racing USA.z64"
```

This checks the tools, checks your ROM, translates the game's code, downloads and builds the libraries the app needs
(SDL, FreeType), and builds `tmp/ios-sim-dev/Rush2Recompiled.app`. The first run takes a while (most of it is
compiling the game's 1,596 functions); later runs only redo what changed. Its log is `tmp/ios-build.log`.

The ROM files it derives go to `~/Rush2ROM`, outside the project (set `RUSH2_ROM_DIR` to use another folder). The
original dump isn't needed after this step.

### 5. Sign and install

```sh
python3 tools/ios/signing_info.py                          # prints your team id, device UDID and signing identity
bash tools/ios/make_profile.sh <team id> <device UDID>     # the signing profile (once, and every 7 days, see below)
python3 tools/ios/signing_info.py                          # again: the signing identity exists now
bash tools/ios/device_run.sh <device UDID> <identity SHA-1>
```

`signing_info.py` prints the two commands with your values filled in, so you can copy them as they are.
`make_profile.sh` needs the device connected and unlocked; it registers the device with your team and creates your
signing certificate if you have none. `device_run.sh` builds what changed, signs the app, installs it, launches it
shows the first 40 seconds of the game's output (the full log is `tmp/ios-dev-run.log`), then reopens the app so it
stays running (ending the log's console session closes it).

The first time, iOS may refuse to open an app from a new developer ("Untrusted Developer"). Open Settings > General >
VPN & Device Management, tap your Apple Account under Developer App and tap **Trust**, then open the app from the home
screen.

The app then starts at the launcher, with the ROM already in place. Your settings and saves are kept in the app's own
data: reinstalling or updating keeps them, deleting the app deletes them.

### Updating

```sh
git pull
git submodule update --init --recursive
bash tools/ios/build_app.sh "/path/to/Rush 2 - Extreme Racing USA.z64"
bash tools/ios/device_run.sh <device UDID> <identity SHA-1>
```
`build_app.sh` regenerates the translated code when the update changed it, and rebuilds only what changed.

### Every 7 days (free Personal Team)

A profile from a free account lasts 7 days; after that the installed app stops opening. Renew it and reinstall
(your saves stay):
```sh
bash tools/ios/make_profile.sh <team id> <device UDID>
bash tools/ios/device_run.sh <device UDID> <identity SHA-1>
```
A free account can also have at most 3 of its own apps installed on a device at once. A paid membership makes the
profile last a year.

## Adding the other games

Only Rush 2 is built into the app. The other games of the series (see "Four games in one" in the
[README](../README.md#four-games-in-one)) are optional, and each needs its own files from you. On iOS there's no
file picker, so they are copied into the app's **Documents** folder, under the names below, and the app picks them up
the next time it starts. The Games tab's Select ROM, Select Folder, Select Disc and Build and Install buttons are
grayed out on iOS for that reason.

| Game | What you need | `<game>` | Lands in Documents as |
|---|---|---|---|
| San Francisco Rush 2049 | the USA N64 ROM | `rush2049` | `rush2049.z64` (or `.n64`, `.v64`) |
| San Francisco Rush: Extreme Racing | the USA N64 ROM | `rush1` | `rush1.z64` |
| California Speed (experimental) | the USA N64 ROM | `calspeed` | `calspeed.z64` |
| Rush 2049 arcade mods | ProjectR's `Data/sf2049se` folder (with `TRACKS/` and `CARS/`) | `rush2049-arcade` | `arcade/sf2049se/` |
| SF Rush arcade tracks | ProjectR's `Data/sfrushrk` folder (with `TRACKS/`) | `sfrush-arcade` | `arcade/sfrushrk/` |
| SF Rush PlayStation | the USA disc image (`.cue`, `.chd`, `.ccd`, or the `.bin`, `.img`, `.iso` of its first track) | `sfrush-ps1` | `ps1/` |
| Rush 2049 Dreamcast | the disc image (`.gdi`, `.cdi`, `.chd`, `.cue`, `.iso`) | `rush2049-dc` | `dc2049/` |

The N64 ROMs must be the exact USA releases; their SHA-1 hashes are in the README's
["What you need"](../README.md#what-you-need). The arcade folders are the ones [ProjectR](https://t3hd0gg.com/project-r/)
unpacks from your own copy of the arcade game (`ProjectR/Data/` in its data folder).

### Copy them with add_game.py (recommended)

With the app installed and the device connected and unlocked:
```sh
python3 tools/ios/add_game.py <device UDID> rush2049 "/path/to/San Francisco Rush 2049 (USA).z64"
python3 tools/ios/add_game.py <device UDID> sfrush-ps1 "/path/to/San Francisco Rush (USA).cue"
python3 tools/ios/add_game.py <device UDID> rush2049-arcade "/path/to/ProjectR/Data/sf2049se"
python3 tools/ios/add_game.py <device UDID> list          # what the app's Documents holds now
```
It checks an N64 ROM's SHA-1 before copying (the app would silently ignore a wrong one), gives each file the name the
app looks for, and copies the track files a `.cue` or `.gdi` names along with it.

### Or copy them by hand

- **Finder:** select the device in Finder's sidebar, open the **Files** tab, and drag the file onto
  **Rush 2 Recompiled**. Rename it first to the name in the table (`rush2049.z64` and so on).
- **The Files app** on the device: On My iPhone (or iPad) > Rush 2 Recompiled. Use it for the folders (`arcade/...`,
  `ps1/`, `dc2049/`), creating them with the names in the table, for example after sending the files with AirDrop or
  iCloud Drive.

### Then restart the app

Quit the app (swipe it away in the app switcher) and open it again. At start it:
- copies the N64 ROMs into its own data, so the Games tab shows them as found and their options are on;
- builds and turns on the arcade and PlayStation mods in the background, once, as Build and Install does on desktop;
- reads a Dreamcast disc into its own pack in the background, once.

To take a game out again, turn its options off on the Games tab: the app keeps its own copy of a ROM it imported, so
deleting the file from Documents doesn't remove the game. A mod deleted in the Mods menu comes back at the next start
as long as its data is in Documents.

## Troubleshooting

| Symptom | Cause | Fix |
|---|---|---|
| `build_app.sh` prints `Missing: ...` | a tool from step 1 isn't installed | run the `fix:` command it prints under it |
| `Unexpected ROM (sha1 ...)` | not the Rush 2 USA dump | use the USA release (SHA-1 under "Install from a Mac") |
| `metal: error: ... toolchain` / `cannot execute tool 'metal'` | Metal toolchain missing | `xcodebuild -downloadComponent MetalToolchain` |
| `signing_info.py` lists no team | Xcode isn't signed in | Xcode > Settings > Accounts > **+** |
| The Developer Mode switch isn't in Settings | the device was never connected to Xcode | connect and unlock it, open Xcode > Window > Devices and Simulators, then look again |
| `devicectl`: Developer Mode disabled | | Settings > Privacy & Security > Developer Mode on the device |
| `make_profile.sh`: "No Account for Team" or "No profiles" | Xcode isn't signed in to that team, or the device isn't connected | sign in under Xcode > Settings > Accounts, connect and unlock the device, run it again |
| `device_run.sh`: "No provisioning profile" or "No device build tree" | a step was skipped | `make_profile.sh`, or `build_app.sh <dump>` |
| "Untrusted Developer", or the launch fails with a profile or trust error | first app from this account on the device | Settings > General > VPN & Device Management > your account > Trust |
| The app won't open after a week | free Personal Team profiles last 7 days | `make_profile.sh`, then `device_run.sh` (see "Every 7 days") |
| The launcher asks for the ROM | the app was built without a ROM (CMake warned `rush2.us.z64 not found`) | run `build_app.sh <dump>` (makes `~/Rush2ROM`), then `device_run.sh`; or copy the ROM into Documents from Finder |
| Another game doesn't show up | wrong release (SHA-1), wrong name or folder, or the app wasn't restarted | `add_game.py` checks and names it; `add_game.py <UDID> list` shows what's there; quit and reopen the app |
| The home screen shows iOS's blank icon | the phone caches the old icon | give it a moment or restart the device; see "App icon" if it stays |
| `RecompiledFuncs/ or rsp/aspMain.cpp missing` | sources not generated | `bash tools/ios/build_app.sh <dump>` |
| `libSDL2-2.0.0.dylib and libSDL3.0.dylib not found` at configure | dependencies not built for that SDK | `bash tools/ios/build_deps.sh iphoneos` |
| `file_to_c` or `spirv_cross_msl`: command not found, or "bad CPU type" | the host tools aren't on PATH | `bash tools/ios/build_host_tools.sh`, and build with `PATH=$PWD/tmp/host-tools:$PATH` |
| "Application didn't initialize properly", no audio | `main` doesn't go through SDL3's UIKit start | check that `src/ios/ios_main.cpp` is built and `SDL_MAIN_HANDLED` isn't defined on iOS |
| A `build/` folder appears in the repo root, or every build redoes ~400 steps | `rt64.patch` not applied: RT64's `spirv_cross_msl` CMake then writes into `<source>/build` | `python3 tools/lib_patch.py status`, then reconfigure; delete the stray `build/` |

## Working on the iOS port

### Rules (people and AI agents)

- **No game files in the tree.** ROMs live outside the repository (`RUSH2_ROM_DIR`, default `~/Rush2ROM`). The
  generated sources are gitignored and never committed. The build copies the ROM of the person building into the .app
  (`<target>_rom` in `Rush2iOS.cmake`), only there. A built app holds the game's translated code and must never be
  shared (see "Game files and copyright").
- **iOS code goes in the iOS places** listed under "Folder map". Shared code tests `#if RUSH2_IOS` (from
  `include/ios_platform.h`), never `TARGET_OS_IOS`, and keeps each iOS block to a few lines. Anything longer goes into
  `src/ios/` behind a function declared in `ios_platform.h`.
- **Desktop behavior doesn't change.** iOS changes sit behind `RUSH2_IOS` (`TARGET_OS_IOS` inside `lib/` patches) or
  the `CMAKE_SYSTEM_NAME STREQUAL "iOS"` branch of CMake, including options and settings: an iOS-only option is
  registered under `#if RUSH2_IOS`, so desktop never shows or saves it.
- **The iOS build doesn't use `tools/build.py`** (that script drives the desktop `build/` tree). iOS builds go through
  `tools/ios/*`: `build_app.sh` for everything, or `device_run.sh`, which rebuilds what changed before installing.
- **Edits inside `lib/` submodules** are saved as patches with `python3 tools/lib_patch.py save <name>` (see
  "Submodule patches"). Otherwise they're lost on a fresh clone.
- **Generated output only goes to `tmp/`**, `RecompiledFuncs/`, `rsp/` and `RUSH2_ROM_DIR`. Deleting those gives a
  fresh clone again (see "Starting over").
- **Keep this file current.** Update it when the iOS layout, the dependencies or the build steps change.

### Folder map

Everything specific to iOS, and the few shared files that have an iOS branch:

```
rush2recompiled/
├── include/ios_platform.h          RUSH2_IOS macro + declarations of the iOS helpers
├── src/
│   ├── ios/
│   │   ├── ios_main.cpp            UIKit entry point: main() hands over to SDL3 (SDL_UIKitRunApp)
│   │   ├── ios_roms.cpp            start-up import of the other games from Documents (see "Other games")
│   │   ├── ios_defaults.cpp        one-time move of a saved graphics.json onto the iOS defaults (see "Heat and battery")
│   │   ├── ios_net.cpp             the LAN addresses the online lobby's beacon goes to (see "Online play on iOS")
│   │   ├── ios_upnp.cpp            online play's router port functions without UPnP, in place of online/online_upnp.cpp
│   │   └── ios_platform.mm         iOS helpers (Documents and bundle folders through Foundation)
│   ├── main.cpp                    shared; iOS branches: window flags, Metal layer handle, ROM search, exit
│   ├── config.cpp                  shared; iOS defaults, the Auto Resolution Limit option, hidden options, calls into src/ios/
│   ├── texture_upscale.cpp         shared; no Custom upscaling, dump buttons grayed out, upscales from Documents
│   │                               (see "Graphics options on iOS")
│   ├── online_tab.cpp, online/     shared; beacon by unicast (see "Online play on iOS")
│   └── rush1/, rush2049/, calspeed/, arcade2049/, sfrush_ps1/   shared; the Games tab's pickers disabled on iOS
├── icons/ios/Assets.xcassets/      the app icon (AppIcon.appiconset, 1024 px, drawn by tools/build_icons.py)
├── cmake/ios/
│   ├── Rush2iOS.cmake              rush2_configure_ios(): bundle, Info.plist values, sources, SDL, icon, ROM, frameworks
│   └── Info.plist.in               Info.plist template (file sharing, landscape, full screen, Metal required)
├── CMakeLists.txt                  shared; calls rush2_configure_ios() when CMAKE_SYSTEM_NAME is iOS, no miniupnpc on iOS
├── tools/
│   ├── extract.py                  shared; dump -> rush2.us.z64 + rush2.us.recomp.z64 (checks the SHA-1)
│   └── ios/
│       ├── README.md               one-line summary of each script, pointing here
│       ├── build_app.sh            one command: checks the Mac, dump -> Rush2Recompiled.app (runs the four below)
│       ├── build_host_tools.sh     Mac tools: N64Recomp, RSPRecomp, file_to_c, spirv_cross_msl
│       ├── host_tools/CMakeLists.txt   builds RT64's two shader tools for the Mac
│       ├── gen_sources.sh          ROMs -> RecompiledFuncs/ + rsp/aspMain.cpp, stamped with its inputs' hash
│       ├── build_deps.sh           SDL3, sdl2-compat, FreeType for iOS (pinned tags), then configures the game
│       ├── sdl2_compat/            patch.py + sdl2_compat_objc_ios.m: make sdl2-compat build for iOS
│       ├── signing_info.py         prints the team id, device UDID and signing identity, and the commands
│       ├── make_profile.sh         provisioning profile through a stub Xcode project
│       ├── device_run.sh           build, sign, install, launch, log
│       └── add_game.py             copies another game's files into the app's Documents on the device
├── lib/patches/                    submodule patches; the iOS parts are listed under "Submodule patches"
├── docs/ios.md                     this file (linked from README.md, docs/BUILDING.md and CLAUDE.md)
└── .gitignore                      ignores the ROMs, RecompiledFuncs/, rsp/*.cpp and tmp/
```

### Dependencies

| Dependency | Version | Where it comes from | Built by, into | Why |
|---|---|---|---|---|
| Xcode, iOS SDK, Metal toolchain | Xcode 26+ (tested 27.2) | Mac App Store | installed on the Mac | compilers, iOS SDK, `metal`, `actool`, `codesign`, `devicectl` |
| CMake (3.20+), Ninja, Python 3, git | current Homebrew | Homebrew | installed on the Mac | build system, scripts |
| N64Recomp, RSPRecomp | submodule `lib/N64ModernRuntime/N64Recomp` | the clone | `build_host_tools.sh`, `tmp/n64recomp-build/` (Mac) | turn the ROM's code into C/C++ |
| file_to_c, spirv_cross_msl | submodule `lib/rt64` | the clone | `build_host_tools.sh`, `tmp/host-tools/` (Mac) | RT64's shader build steps run them on the Mac |
| SDL3 | tag `release-3.4.22` (`SDL3_TAG`) | github.com/libsdl-org/SDL | `build_deps.sh`, `tmp/ios-deps3[-dev]/` (dynamic) | window, input, audio; UIScene life cycle needed by the iOS 26+ SDK |
| sdl2-compat | tag `release-2.32.74` (`SDL2_COMPAT_TAG`) | github.com/libsdl-org/sdl2-compat | `build_deps.sh`, `tmp/ios-deps3[-dev]/` (dynamic) | the game and RecompFrontend use the SDL2 API |
| FreeType | tag `VER-2-13-3` (`FREETYPE_TAG`) | github.com/freetype/freetype | `build_deps.sh`, `tmp/ios-deps[-dev]/` (static) | RmlUi fonts (launcher and menus) |
| RT64, N64ModernRuntime, RecompFrontend and the other `lib/` submodules | pinned by the repository | the clone, plus `lib/patches/` | the game build | renderer, runtime, UI |
| System frameworks | iOS SDK | Xcode | linked (`Rush2iOS.cmake`) | UIKit, Metal, QuartzCore, GameController, CoreHaptics, audio |

SDL3 and sdl2-compat are copied into the app's `Frameworks/` folder after linking.

**Versions.** The tags in the table are the last ones tested together, on 2026-12-05. They're the defaults at the top
of `tools/ios/build_deps.sh`, so a clone builds the same way months later. To try newer ones (a tag or a branch such as
`main`), set them for one run:
```sh
SDL3_TAG=main SDL2_COMPAT_TAG=main bash tools/ios/build_app.sh "<dump>"
```
A `tmp/*-src` clone of another version is replaced (`tmp/*-src.version` records which version is there), and the
dependencies and the game are rebuilt. If the app builds and runs on a device, put the new tags and the date in
`build_deps.sh` and this table. If `tools/ios/sdl2_compat/patch.py` prints a warning, one of its fixes no longer
matches the new sdl2-compat and has to be updated. A branch isn't updated by itself on later runs, so delete its
`tmp/*-src` folder to fetch it again.

### What the build makes, and where

`build_app.sh` runs these steps in order. It skips a step when that step's output already exists and is up to date,
and each script can also be run on its own:

```
your dump ──extract.py──> ~/Rush2ROM/rush2.us.z64, rush2.us.recomp.z64
                build_host_tools.sh ──> tmp/n64recomp-build/, tmp/host-tools/
~/Rush2ROM ──gen_sources.sh──> RecompiledFuncs/, rsp/aspMain.cpp     (tmp/ios-gen/: configs, raw output, inputs.sha1)
                build_deps.sh ──> tmp/ios-deps*[-dev]/  and configures tmp/ios-sim[-dev]/
                cmake --build ──> tmp/ios-sim[-dev]/Rush2Recompiled.app   (log: tmp/ios-build.log)
make_profile.sh ──> tmp/profile-stub/       device_run.sh ──> tmp/ios-dev-build.log, tmp/ios-dev-run.log
```

| Path | What | Made by |
|---|---|---|
| `~/Rush2ROM/` (`RUSH2_ROM_DIR`) | the ROM as `.z64` and the recompiler's ROM with its code segments unpacked | `tools/extract.py` |
| `RecompiledFuncs/`, `rsp/aspMain.cpp` | the game's code translated to C/C++ | `gen_sources.sh` |
| `tmp/ios-gen/` | the recompilers' configs with absolute paths, their raw output, and `inputs.sha1` | `gen_sources.sh` |
| `tmp/n64recomp-build/`, `tmp/host-tools/`, `tmp/host-tools-build/` | Mac tools | `build_host_tools.sh` |
| `tmp/SDL3-src`, `tmp/sdl2-compat-src`, `tmp/freetype-src` | dependency sources (pinned tags) | `build_deps.sh` |
| `tmp/SDL3-ios*`, `tmp/sdl2compat-ios*`, `tmp/freetype-ios*` | dependency build trees | `build_deps.sh` |
| `tmp/ios-deps*` | installed iOS dependencies | `build_deps.sh` |
| `tmp/ios-sim-dev/` (device), `tmp/ios-sim/` (simulator) | game build tree and `Rush2Recompiled.app` | `build_deps.sh`, `cmake --build` |
| `tmp/profile-stub/` | stub Xcode project, its provisioning profile and entitlements | `make_profile.sh` |

Folders with the `-dev` suffix are for the device (`iphoneos`), and those without it are for the simulator
(`iphonesimulator`).

**Regenerating the translated code.** `gen_sources.sh` writes into `tmp/ios-gen/` and copies over only the files whose
text changed, so an unchanged function isn't compiled again, and records the hash of its inputs (`us.toml`,
`aspMain.us.toml`, `syms/rush2.us.syms.toml`, the N64Recomp commit) in `tmp/ios-gen/inputs.sha1`. `build_app.sh`
reruns it when that hash differs, as `tools/build.py` does on desktop. `device_run.sh` doesn't check it: after a
change to those files, run `build_app.sh`.

#### Starting over
`rm -rf tmp RecompiledFuncs rsp ~/Rush2ROM` puts the clone back in its freshly cloned state (`git status --ignored`
then lists nothing ignored). The installed app on a device isn't affected.

#### Settings
- `RUSH2_ROM_DIR` (environment variable): where the derived ROMs go. Default `~/Rush2ROM`.
- `RUSH2_IOS_BUNDLE_ID` (CMake cache variable, and environment variable of `make_profile.sh` and `add_game.py`): the
  bundle id. Default `com.rush2recompiled.Rush2Recompiled`. The profile and the app must use the same one.
- `SDL3_TAG`, `SDL2_COMPAT_TAG`, `FREETYPE_TAG` (environment variables): dependency versions to try instead of the
  tested ones (see "Dependencies").
- `RUSH2_IOS_PROFILE_DIR` (`device_run.sh`): the stub project to take the profile from. Default `tmp/profile-stub`.
- The app version is the `VERSION` file. The minimum iOS version is `CMAKE_OSX_DEPLOYMENT_TARGET` (17.0, set in
  `build_deps.sh`).

#### Xcode project (optional)
For debugging in Xcode, generate a project next to the Ninja tree:
```sh
cmake -S . -B tmp/ios-xcode -G Xcode -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=17.0 -DCMAKE_HAVE_LIBC_PTHREAD=TRUE \
  -DCMAKE_PREFIX_PATH="$PWD/tmp/ios-deps3-dev;$PWD/tmp/ios-deps-dev" \
  -DCMAKE_FIND_ROOT_PATH="$PWD/tmp/ios-deps3-dev;$PWD/tmp/ios-deps-dev"
PATH=$PWD/tmp/host-tools:$PATH open tmp/ios-xcode/*.xcodeproj   # the shader steps need the host tools on PATH
```
The Ninja tree is the one that has been tested.

### Game files and copyright

- **ROMs stay outside the project folder**, in `RUSH2_ROM_DIR`. `tools/extract.py <dump> <folder>` writes them there.
- **The generated sources** (`RecompiledFuncs/`, `rsp/aspMain.cpp`) are the game's code translated to C. They're
  gitignored and must never be committed. iOS can't recompile at run time (no JIT), so the build compiles them into
  the executable.
- **So a built app (`.app` or `.ipa`) holds the game's code.** Install it only on your own devices. Never share it,
  attach it to a release or upload it. Only the source code is distributed.
- **The ROM is in the app.** The person who builds it has the ROM on their Mac, so the build copies
  `RUSH2_ROM_DIR/rush2.us.z64` into the bundle root (`<target>_rom`, `copy_if_different`, after the link and before
  `device_run.sh` signs). `auto_import_rom()` (`src/main.cpp`) looks in `rush2::ios::documents_directory()` and then
  `rush2::ios::bundle_directory()` at start, and the game keeps its own copy under `Library/Application Support`, as
  on desktop (so a second 12 MB copy lives in the app's data). The app asks for nothing. If `rush2.us.z64` isn't in
  `RUSH2_ROM_DIR` when CMake configures, it warns and builds without it; the app then asks, and a ROM copied into
  Documents from Finder or the Files app still works (`UIFileSharingEnabled` and `LSSupportsOpeningDocumentsInPlace`
  are set in the Info.plist).
- **The other games' files are never in the build.** The player copies them into the app's Documents on their own
  device (see "Adding the other games").

## How it works

### Run on a device
- `make_profile.sh <team id> <UDID>`: Xcode only makes provisioning profiles for its own projects. So this script
  generates an empty app with the same bundle id (`tmp/profile-stub`) and builds it with
  `xcodebuild -allowProvisioningUpdates`, which registers the device, creates an Apple Development certificate if the
  account has none, and creates the profile. Run it again for another device or team, or when the profile expires.
  With a free Personal Team that's after 7 days, and the installed app stops opening at the same time.
- `device_run.sh <UDID> <identity> [seconds]`: reconfigures (to pick up a ROM added since), builds `tmp/ios-sim-dev`
  and copies the stub's `embedded.mobileprovision`. It signs the embedded dylibs and then the app with the stub's
  entitlements, installs with `xcrun devicectl`, launches, and writes `[seconds]` (default 40; 0 installs without
  launching) of the game's output to `tmp/ios-dev-run.log`. Stopping that console session ends the app, so it then
  launches it again without one. It also deletes game files an older build put in the .app
  (the build never removes files from the bundle).
- `signing_info.py` only reads: Xcode's teams (`defaults export com.apple.dt.Xcode`, `IDEProvisioningTeamByIdentifier`),
  the paired devices (`devicectl list devices --json-output`) and the keychain's Apple Development identities
  (`security find-identity`).

On a device RT64's data goes to `Library/Application Support` (`~/.rt64` isn't writable).

### Other games
`rush2::ios::import_extra_roms()` (`src/ios/ios_roms.cpp`, called in `init_config()` before
`rush2::wings::load_config()`) looks in Documents for:
- `rush1`, `rush2049`, `calspeed` with `.z64`, `.n64` or `.v64` (any byte order): copied into the config folder under
  the name each reader looks for (`rush1.z64` and so on), so the Games tab's options are on from that start. A stored
  file is replaced only when its size differs. The games' own loaders verify the SHA-1 and ignore a bad file.
- `arcade/sf2049se/` and `arcade/sfrushrk/` (ProjectR's unpacked folders, `TRACKS/` and `CARS/` inside), `ps1/` (the
  PlayStation disc's files) and `dc2049/` (the Dreamcast disc's files): used where they are, through the variables the
  readers already honor (`ARCADE2049_DATA`, `SFRUSH_ARCADE_DATA`, `SFRUSH_PS1_DISC`, `RUSH2049_DC_DISC`), plus
  `RUSH2_AUTO_INSTALL_MODS=1`. Then:
  - arcade (`a49::refresh_now`) and PlayStation (`ps1::refresh_now`), on the prewarm thread: a game whose data is found
    and whose mod isn't installed is built and enabled once, like the Build and Install button. After that the usual
    launch refresh rebuilds a mod only when its key changes.
  - Dreamcast (`rush2::wings::load_config`): with no `rush2049_dc.pak` stored, the disc is read into it on a worker
    thread. It doesn't take over from an N64 ROM already stored: with both, the Enabled and Primary Source options
    decide.

The file pickers (Select ROM of the three N64 games, Select Disc, Select Folder) and the arcade and PlayStation Build
and Install buttons are disabled on iOS (`#if RUSH2_IOS ... set_enabled(false)`): there is no file browser, and the
mods are built at start. Nothing is imported while the app is running.

Earlier builds put these files in the .app (`RUSH2_EXTRA_DUMPS`, `tools/ios/import_roms.py`). That is gone; the copies
such a build stored in the config folder stay and are used as the player's own (`ios_imported.txt`, its list, is
deleted at start).

### SDL on iOS
- SDL2 can't run on the iOS 26+ SDK, because the UIScene life cycle is required. SDL3 can, so iOS uses sdl2-compat (the
  SDL2 API) over SDL3. Both are dynamic libraries embedded in `Rush2Recompiled.app/Frameworks` by the
  `Rush2Recompiled_embed_sdl` target (runs on every build) in `Rush2iOS.cmake`. sdl2-compat dlopens `libSDL3.dylib`
  from beside itself, so SDL3 is copied under that name too.
- sdl2-compat has no working iOS build. `tools/ios/sdl2_compat/patch.py` fixes the temporary clone: it replaces the
  Cocoa-only helper with `sdl2_compat_objc_ios.m`, fixes the iPhoneSet* prototypes, swaps the desktop OpenGL headers
  for OpenGL ES types and drops the AppKit link. These edits stay local to the build and aren't for upstream (SDL's
  repositories don't accept AI-generated contributions).
- SDL3 has to start the app itself. `src/ios/ios_main.cpp` defines `main` as `SDL_UIKitRunApp(argc, argv, SDL_main)`,
  and `main.cpp` doesn't define `SDL_MAIN_HANDLED` on iOS, so `SDL_main.h` renames the game's `main` to `SDL_main`.

### Window
The window is always full screen, borderless, high DPI and Metal (`create_window()` in `main.cpp`). sdl2-compat leaves
`SDL_SysWMinfo.uikit.window` empty, and the SDL Metal view pointer isn't safe to keep, so the window handle given to
RT64 is the CAMetalLayer. Its delegate is the view. RT64's iOS window code (`plume_ios.mm`) gets the size and the refresh
rate (`maximumFramesPerSecond`) from it. The size is the layer's `drawableSize`, which SDL's Metal view keeps at its
bounds times its scale: the view's bounds, read through a block queued to the main thread, stayed one window change
behind, so on a foldable the swap chain and the UI kept the folded size when opened and the open size when closed. And
`MetalSwapChain::resize()` (`plume_metal.cpp`) updated its drawables' sizes only when it changed the layer's drawable
size itself; SDL usually has by then, so the UI (sized from those) stayed at the old size. It now always updates them.

### UI scale
RecompFrontend scales the menus to the framebuffer's height (1080 units tall), so a screen narrower than 16:9 got a layout
under 1920 units wide: on a 1.42 screen (an iPad, an unfolded phone) the tab row and the Games tab's headings ran into
each other. On iOS the scale is `min(height / 1080, width / 1920)` (`draw_hook` in `ui_state.cpp`, saved in
`lib/patches/RecompFrontend.patch`), so the layout is never narrower than the 16:9 one and the text is a little smaller
on those screens. 16:9 and wider are unchanged, and so is every desktop build. The touch overlay and the menu taps
(`src/touch_controls.cpp`) use the same formula for the screen's height in dp (`update_screen_dp`): change the 1920
in both places together.

### Quitting
SDL3's UIKit start doesn't exit the process when the game's `main` returns (it keeps the app for programs that set up in
`main`), so after Quit the game had shut down but the app sat frozen on a dead window. `main()` in `src/main.cpp` ends
with `fflush` and `_exit` on iOS (the static destructors are skipped on purpose: they wait on threads that are gone).

There is no Quit button on iOS: an iOS app doesn't quit itself (Apple's Human Interface Guidelines; Technical Q&A
QA1561: an app that calls `exit()` looks to the player like it crashed). The player leaves it from the app switcher.
The settings' Quit icon (`ui_config.cpp`, `RecompFrontend.patch`) and the launcher's Exit option (`src/main.cpp`) are
left out under `TARGET_OS_IOS` / `RUSH2_IOS`. Nothing is lost that Quit would have kept: the Controller Pak is written
to disk on every write the game makes (`save()` in `src/pak.cpp`), the save thread writes the rest within about 10 ms
(`saving_thread_func`, librecomp `pi.cpp`), and settings are saved when they change. The `_exit` above stays for the
system's own `SDL_QUIT`.

### Shaders
RT64 compiles its shaders on the Mac: HLSL goes to SPIR-V (dxc), then to Metal source (`spirv_cross_msl`), then to a
`.metallib` (`xcrun -sdk iphoneos metal -std=metal3.0 -target air64-apple-ios17.0`), and finally to a C array
(`file_to_c`). `METAL_SDK` and `METAL_TARGET_FLAGS` (`lib/patches/rt64.patch`) choose the iOS device or simulator SDK.
`spirv_cross_msl` and `file_to_c` run on the Mac and are found on PATH, which is why `tmp/host-tools` has to be on PATH
during the build.

### App icon
`icons/ios/Assets.xcassets/AppIcon.appiconset/icon-1024.png` is the only image: opaque (iOS rejects transparency and
rounds the corners itself), the round Rush 2 Recompiled artwork on a dark blue gradient. `python tools/build_icons.py`
redraws it from `icons/logo.png` (`ios_app_icon()`), together with the desktop icons. The `<target>_app_icon` target in
`Rush2iOS.cmake` runs `xcrun actool` on every build, after the link: it writes `Assets.car` and the
`AppIcon60x60@2x.png` / `AppIcon76x76@2x~ipad.png` files into the .app, and `Info.plist.in` names them in
`CFBundleIcons` and `CFBundleIcons~ipad`. Without the plist keys and the catalog iOS shows its blank default icon (what
the first device build had). If the blank icon stays after a reinstall, check that `<target>_app_icon` ran
(`tmp/ios-build.log`) and that `CFBundleIcons` is in the app's Info.plist.

### Heat and battery
A phone throttles long before it runs out of speed, so the iOS defaults trade pixels and frames nobody sees for a cooler
device. Every one is an option in the Graphics tab, so it can be set back; desktop defaults are unchanged.

| Option | iOS default | Desktop default | Why |
|---|---|---|---|
| Framerate | Display (the screen's rate) | Variable (the screen's rate) | RT64 asks the screen for its rate (`maximumFramesPerSecond` in `plume_ios.mm`): 120 on a ProMotion iPhone or iPad, 60 on the others and in Low Power Mode, so a phone that gets low on battery drops to 60 by itself. Display holds that rate steady rather than following what the GPU reaches. An iPhone app is held to 60 unless the Info.plist sets `CADisableMinimumFrameDurationOnPhone`, which `cmake/ios/Info.plist.in` does. |
| Auto Resolution Limit (iOS only) | 720p (3x the game's 240 lines) | not offered (no limit) | Resolution Auto draws the window's whole height (about 1200 lines on a phone). The limit is RT64's `AutoResolutionMaxMultiplier` (`rt64_workload_queue.cpp`, compiled for iOS only); the picture is scaled up to the screen. Hot-swappable. The option is registered under `#if RUSH2_IOS` in `config.cpp`, so desktop builds neither show nor save it. |
| MSAA | None | 2X | Costs a tiled mobile GPU memory bandwidth. |
| Draw Distance | 1.5x | 2x | Fewer objects drawn. |

Not changed on purpose: three swap chain buffers (a missed deadline would stutter, and the memory is small), Level of
Detail Off (cheap next to fill rate), anisotropy (RT64 caps it at 4x for generated mipmaps already, so 16x costs no more
than 4x).

**Existing installs.** A first run saved every option into `graphics.json`, so a phone that already ran the app holds
the desktop defaults and would never see the new ones. `rush2::ios::migrate_graphics_defaults()`
(`src/ios/ios_defaults.cpp`, called first thing in `rush2::init_config()`) runs once, recorded by `ios_defaults.json` in
the config folder. Each round of changes runs once, and `ios_defaults.json` keeps the last one done (`"version"`):
- version 1: `msaa_option` MSAA2X to None, `rr_option` Variable to Manual (60), `draw_distance` Double to OneAndHalf;
- version 2: `rr_option` Manual to Display, only while `rr_manual_value` is 60 (the version 1 default).

A value changes only where the file still holds exactly the old default, so a value the player picked stays. An install
that never ran version 1 gets both in turn. The old file is kept as `graphics.json.before-ios-defaults`; a failed write
leaves `graphics.json` as it was and retries at the next start. To add a later round of changes, add a `changes_vN`
and a version, not new rows in an earlier round (installs that ran it won't run it again).

Not measured yet. To compare on a device, run `tools/ios/device_run.sh` and watch the phone's temperature and battery
over ten minutes of racing with these defaults and then with Framerate Manual 60, Auto Resolution Limit None and
MSAA 2X.

### Graphics options on iOS
Options that can't change anything on iOS are left out of the Graphics tab:
- **Window Mode** is hidden: the window is always full screen (`create_window()` in `main.cpp`).
- **Graphics API** is hidden: on Apple the frontend only offers Auto and Metal, and Auto picks Metal.
- **Texture Upscaling** has no **Custom** mode, so its **Custom Upscaler Command** never shows: Custom starts the
  player's own program (`posix_spawnp` in `texture_upscale_images.cpp`), which the iOS sandbox doesn't allow. A
  `graphics.json` holding `"Custom"` (copied from a desktop install) loads as Off. HQ2x and HQ4x run in the app and stay.
- **Dump Textures**, **Dump Models** and **Open Dump Folder** (Your Own Upscales) are grayed out
  (`add_buttons()` in `texture_upscale.cpp`): there is no folder to open on iOS, and making upscales is done on a
  computer. **Install Upscaled Textures** stays, and reads the upscales from the app's Documents (see "Your own
  upscaled textures").

Both hidden options keep their saved values, which do nothing on iOS.

#### Your own upscaled textures
Upscales are made on a computer and installed on the device:
1. On a computer with the game, Settings > Graphics: **Dump Textures**, then upscale the dumped images into
   `user_texture_pack` as usual (`asset_dump/user_texture_pack/rush2/cars/...`, file names kept).
2. Copy the whole `user_texture_pack` folder into the app's Documents: Finder (the device's Files tab, drag it onto
   Rush 2 Recompiled) or the Files app (On My iPhone > Rush 2 Recompiled). It must sit at
   `Documents/user_texture_pack`.
3. On the device, Settings > Graphics > **Install Upscaled Textures**.

On iOS `upscaled_dir()` is `Documents/user_texture_pack` instead of `asset_dump/user_texture_pack`. Install matches each
upscale against the game's own textures through the dump (its `names.txt` and the original images), which on iOS lives
in the app's private `asset_dump/textures`: the first Install makes it, which takes a while, and later ones reuse it
(`start_install()`, `README.txt` marks a finished dump). The installed pack is `mods/rush2_custom_textures.rtz`, as on a
computer.

### Online play on iOS
iOS blocks broadcast and multicast for an app without Apple's multicast entitlement
(`com.apple.developer.networking.multicast`). Apple grants it on request to paid memberships only, so a free signing
team can't get it. Unicast UDP to and from the LAN only needs the Local Network permission, which iOS asks for once,
with `NSLocalNetworkUsageDescription` from `cmake/ios/Info.plist.in` (Settings > Privacy & Security > Local Network
turns it back on). What that changes:
- **LAN lobby list, device hosting.** The beacon goes to every address of the device's subnet, one unicast packet each
  (`rush2::ios::lan_unicast_hosts()` in `src/ios/ios_net.cpp`, used by `send_beacon()` in `online_discovery.cpp`; at
  most a /24: 253 packets a second), instead of the broadcast
  address. The other machines hear it as they hear a broadcast, so the lobby shows in their lists.
- **LAN lobby list, device joining.** The beacons other machines broadcast never reach the device, so its list stays
  empty: type the host's address instead.
- **UPnP.** Finding the router is a multicast request (SSDP), so the iOS build has none: miniupnpc isn't built
  (`CMakeLists.txt`) and `src/ios/ios_upnp.cpp` stands in for `src/online/online_upnp.cpp` (`Rush2iOS.cmake`). The
  Online tab says "Forward the port by hand" (not a warning: players on the same network don't need it), and how to
  do it.
- The races themselves are unicast UDP (ENet) and need nothing more. The app has to stay in the foreground.

Not yet tried with two devices.

### Submodule patches
These are saved with `python3 tools/lib_patch.py save <name>` and applied when CMake configures. The iOS parts:
- `rt64.patch`: `AutoResolutionMaxMultiplier` (the Auto Resolution Limit option; read under `TARGET_OS_IOS` only, 0 is no limit), Metal
  compiler SDK and target for iOS, UIKit instead of IOKit, no AppKit in `rt64_apple.mm`, data
  path under `Library/Application Support` (`rt64_user_paths.cpp`). On iOS, `spirv_cross_msl`'s CMake keeps its
  outputs in the build tree. Otherwise it writes into `<source>/build`, the repository root's `build/`.
- `rt64--src--contrib--plume.patch`: `plume_ios.mm`, the UIKit variant of `plume_apple.mm`. `MTLDevice location` and
  `registryID` don't exist on iOS. It reports the screen's `maximumFramesPerSecond`, 120 on ProMotion (see "Heat and
  battery"). On iOS only, `MetalSwapChain::resize()` also updates its drawables' sizes when the layer already has the
  new size (see "Window"); macOS keeps the original code.
- `rt64--src--contrib--nativefiledialog-extended.patch`: the `nfd_ios.c` stub, where every dialog reports an error.
  The ROM is built into the app, so no picker is needed. A real one would use
  `UIDocumentPickerViewController`.
- `rt64--src--contrib--hlslpp.patch`: `<stdlib.h>` for `labs`, on iOS only.
- `N64ModernRuntime--N64Recomp--lib--sljit.patch`: lets sljit compile. Code mods can't run on iOS (no JIT without an
  entitlement), but the game itself is statically recompiled.
- `RecompFrontend.patch`: `open_folder()` does nothing on iOS (no `system()`; Documents is reached from Finder), the
  UI scale (see "UI scale"), and no Quit icon in the settings' header (see "Quitting").

### Simulator

`bash tools/ios/build_app.sh <dump> iphonesimulator` builds `tmp/ios-sim/Rush2Recompiled.app`. It boots (SDL video
driver `uikit`, mods and fonts loaded, Metal device found), and then RT64 fails. `newRenderPipelineState` reports "only
31 buffers are supported in the simulator but 52 were used" (and 16 samplers against 18), and
`plume::MetalQueryPool::queryResults` crashes. The simulator lacks argument buffers tier 2, which the shaders rely on,
so rendering can only be tested on a device.

To run it anyway:
1. `codesign -s -` the .app and its Frameworks dylibs.
2. `xcrun simctl install`.
3. Copy the ROM into the data container's Documents.
4. `xcrun simctl launch --stdout=<file> --stderr=<file>`.

`SIMCTL_CHILD_SDL_AUDIO_DRIVER=dummy` mutes it.

## Still to do
- Measure rendering, memory (the N64 runtime's address space reservation against the iOS limit) and frame rate on
  iPhone and iPad.
- Touch controls and a touch-friendly settings UI on iOS. `src/touch_controls.cpp` exists, built on SDL finger events;
  menu taps now map in pixels, not points (they landed at a third of their place on a 3x screen), still to confirm on
  a phone. On iOS a window size change, such as a foldable opening or closing, lets go of the fingers down
  (`#if RUSH2_IOS` in `rush2::touch::update`); the overlay's controls are edge-anchored and follow the swap chain's
  size.
- Pause and background handling (audio, the game thread), and safe areas.
- App Store packaging (not planned: the app is built and sideloaded by each player). The SDL libraries are loose
  `.dylib` files in `Frameworks/`. That's fine for development installs, but App Store validation wants `.framework`
  bundles (or SDL linked statically).
- `support_apple.mm` swizzles `SDL_cocoametalview` (macOS only; harmless on iOS but untested).
