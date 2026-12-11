// Imports the other games' ROMs into the config folder at start (include/ios_platform.h, docs/ios.md "Other games").
//
// Rush 1 (SF Rush), Rush 2049 and California Speed are not recompiled: the game converts their data from the ROM at run
// time, reading it from the config folder under a fixed name (src/rush1/rush1_rom.cpp, src/rush2049/wings.cpp,
// src/calspeed/calspeed_rom.cpp). On desktop the player picks each one in the Games tab. On iOS there is no file browser: the
// player drops the ROMs in the app's Documents from Finder and this copies them to where those readers look, before
// they look, so their options are enabled from the next start. The Games tab's pickers are disabled on iOS.
#include "ios_platform.h"

#if RUSH2_IOS
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <filesystem>
#include <initializer_list>
#include <string>

namespace rush2::ios {

namespace {
    // The names the readers keep their ROM under in the config folder. The file in Documents has the same stem and any
    // of the three N64 extensions (tools/ios/add_game.py copies it there under that name).
    constexpr const char* rom_names[] = { "rush1.z64", "rush2049.z64", "calspeed.z64" };

    // The first file in dir with one of the extensions (tried in this order), or empty.
    std::filesystem::path find_with_extension(const std::filesystem::path& dir, std::initializer_list<const char*> exts) {
        std::error_code ec;
        for (const char* ext : exts) {
            for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
                std::string e = entry.path().extension().string();
                for (char& c : e) c = (char)std::tolower((unsigned char)c);
                if (e == ext && entry.is_regular_file(ec)) {
                    return entry.path();
                }
            }
        }
        return {};
    }

    // Points `variable` at `target` if it exists and the variable isn't set already. True if it did.
    bool point_at(const char* variable, const std::filesystem::path& target) {
        std::error_code ec;
        if (target.empty() || !std::filesystem::exists(target, ec) || std::getenv(variable) != nullptr) {
            return false;
        }
        setenv(variable, target.c_str(), 0);
        printf("[iOS] %s=%s\n", variable, target.string().c_str());
        return true;
    }
}

void import_extra_roms(const std::filesystem::path& config_dir) {
    std::error_code ec;
    std::filesystem::create_directories(config_dir, ec);
    const std::filesystem::path documents = documents_directory();
    if (documents.empty()) {
        return;
    }
    // An earlier build listed what it imported from its bundle here; nothing is bundled any more, so the list and the
    // removal it drove are gone. What it stored stays (the player's copy now).
    std::filesystem::remove(config_dir / "ios_imported.txt", ec);

    // The player drops the dumps in the app's Documents from Finder: <rush1|rush2049|calspeed>.<z64|n64|v64>. The
    // game's own loaders accept any byte order and check the SHA-1, so the file is copied as is under the stored name.
    for (const char* name : rom_names) {
        const std::filesystem::path stored = config_dir / name;
        const std::string stem = std::filesystem::path(name).stem().string();
        for (const char* ext : { ".z64", ".n64", ".v64" }) {
            const std::filesystem::path source = documents / (stem + ext);
            if (!std::filesystem::is_regular_file(source, ec)) {
                continue;
            }
            const auto size = std::filesystem::file_size(source, ec);
            if (ec) {
                continue;
            }
            if (std::filesystem::is_regular_file(stored, ec) && std::filesystem::file_size(stored, ec) == size) {
                break; // already imported
            }
            std::filesystem::copy_file(source, stored, std::filesystem::copy_options::overwrite_existing, ec);
            printf("[iOS] %s %s from %s\n", ec ? "Failed to import" : "Imported", name, source.string().c_str());
            break;
        }
    }

    // The sources the game builds mods or packs from at run time are used where they are (in Documents), not copied,
    // through the variables their readers already honor: the arcade data folders (src/arcade2049/arcade_data.cpp), the
    // PlayStation disc (src/sfrush_ps1/ps1_install.cpp) and the Dreamcast disc (src/rush2049/wings.cpp). With any of
    // them present the game installs the mods and the pack by itself at start, as if the Games tab's button had been
    // pressed: RUSH2_AUTO_INSTALL_MODS.
    bool any = false;
    any |= point_at("ARCADE2049_DATA", documents / "arcade" / "sf2049se");
    any |= point_at("SFRUSH_ARCADE_DATA", documents / "arcade" / "sfrushrk");
    any |= point_at("SFRUSH_PS1_DISC", find_with_extension(documents / "ps1", { ".cue", ".chd", ".ccd", ".img", ".bin", ".iso" }));
    any |= point_at("RUSH2049_DC_DISC", find_with_extension(documents / "dc2049", { ".gdi", ".cdi", ".chd", ".cue", ".iso" }));
    if (any) {
        setenv("RUSH2_AUTO_INSTALL_MODS", "1", 1);
    }
}

} // namespace rush2::ios
#endif
