#pragma once
// iOS (iPhone and iPad) platform layer. Every iOS-only source lives in src/ios/; notes in docs/ios.md.
//
// RUSH2_IOS is 1 when building for iOS (device or simulator) and 0 everywhere else, so shared code tests one macro
// (`#if RUSH2_IOS`) instead of including TargetConditionals.h itself.

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

#if defined(TARGET_OS_IOS) && TARGET_OS_IOS
#define RUSH2_IOS 1
#else
#define RUSH2_IOS 0
#endif

#if RUSH2_IOS
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace rush2::ios {

// The app's Documents folder (NSDocumentDirectory): the folder Finder's file sharing shows for the app, where the
// player drops the ROM. Empty if the system doesn't give one. Implemented in src/ios/ios_platform.mm.
std::filesystem::path documents_directory();

// The app bundle's folder (NSBundle.mainBundle.bundlePath), where the build puts the ROM it was made from
// (cmake/ios/Rush2iOS.cmake). Implemented in src/ios/ios_platform.mm.
std::filesystem::path bundle_directory();

// Runs once at start, before the settings load: an install that ran before the iOS defaults existed (src/config.cpp,
// `#if RUSH2_IOS`) saved the desktop ones into graphics.json, so each value still at its old default is switched to
// the iOS one. Values the player changed stay. Implemented in src/ios/ios_defaults.cpp.
void migrate_graphics_defaults(const std::filesystem::path& config_dir);

// Runs at start, before the Games tab's ROMs are read (rush2::wings::load_config): copies the other games' ROMs the
// player dropped in Documents from Finder (rush1, rush2049, calspeed .z64/.n64/.v64) into the config folder under the
// names the game keeps them by, and points the variables of the sources the game builds from at run time (arcade/,
// ps1/, dc2049/ in Documents) at them, with RUSH2_AUTO_INSTALL_MODS (docs/ios.md, "Other games"). The Games tab's file
// pickers are disabled on iOS. Implemented in src/ios/ios_roms.cpp.
void import_extra_roms(const std::filesystem::path& config_dir);

// The addresses of the LAN own_address is on, at most its /24, without own_address itself: in network byte order, for
// ENetAddress::host. iOS blocks broadcast for an app without Apple's multicast entitlement, so the online lobby's
// beacon goes to each of these instead (src/online/online_discovery.cpp, docs/ios.md "Online play on iOS"). Empty when
// own_address isn't an IPv4 address. Implemented in src/ios/ios_net.cpp.
std::vector<uint32_t> lan_unicast_hosts(const std::string& own_address);

} // namespace rush2::ios
#endif
