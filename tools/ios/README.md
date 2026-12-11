# tools/ios

Scripts that build the iOS app and put it on a device. The full guide (installing the Mac's tools, building, signing,
adding the other games, troubleshooting) is [docs/ios.md](../../docs/ios.md).

| Script | Run | Does |
|---|---|---|
| `build_app.sh <dump> [iphoneos\|iphonesimulator]` | first, after a fresh clone, and after each `git pull` | checks the Mac's tools, runs the next four in order (skipping what's done and up to date), then builds the `.app` |
| `build_host_tools.sh` | from `build_app.sh` | Mac tools: N64Recomp, RSPRecomp (`tmp/n64recomp-build`), file_to_c, spirv_cross_msl (`tmp/host-tools`, from `host_tools/`) |
| `gen_sources.sh` | from `build_app.sh`, which reruns it when `us.toml`, `aspMain.us.toml` or the symbols change | ROMs in `RUSH2_ROM_DIR` -> `RecompiledFuncs/`, `rsp/aspMain.cpp` (only changed files are rewritten) |
| `build_deps.sh [sdk]` | from `build_app.sh` | SDL3, sdl2-compat (patched by `sdl2_compat/`), FreeType for iOS at the tested tags (override: `SDL3_TAG`, `SDL2_COMPAT_TAG`, `FREETYPE_TAG`); configures `tmp/ios-sim[-dev]` |
| `signing_info.py` | before `make_profile.sh` and `device_run.sh` | prints your team id, device UDID and signing identity, and the two commands with them filled in |
| `make_profile.sh <team> <UDID>` | once per team and device, and when the profile expires (7 days on a free team) | provisioning profile through a stub Xcode project (`tmp/profile-stub`) |
| `device_run.sh <UDID> <identity> [s]` | to install or update the app on a device | build (which puts the ROM from `RUSH2_ROM_DIR` in the app), sign, install, launch; log in `tmp/ios-dev-run.log` |
| `add_game.py <UDID> <game> <path>` | once per other game, with the app installed | checks and copies another game's ROM, arcade folder or disc into the app's Documents (`list` shows what's there) |

All output goes to `tmp/`, `RecompiledFuncs/`, `rsp/` (gitignored) and `RUSH2_ROM_DIR` (outside the repository).
