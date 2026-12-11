// iOS settings defaults and the one-time move of an existing install onto them (include/ios_platform.h, docs/ios.md
// "Heat and battery").
//
// A first run saves every option into graphics.json, so a phone that already ran the app holds the desktop defaults
// and a new default would never reach it. This switches the values that are still the old defaults, once per round
// of changes: ios_defaults.json records the last round done ("version"). A value the player picked other than the
// old default stays. What the iOS defaults are lives next to each option in src/config.cpp (`#if RUSH2_IOS`); keep
// the two in step. A later round is a new changes_vN, never new rows in an earlier one.
#include "ios_platform.h"

#if RUSH2_IOS
#include <filesystem>
#include <fstream>
#include <iterator>

#include "json/json.hpp"

namespace rush2::ios {

namespace {
    // key goes from old_default to ios_default; with if_key set, only while if_key also holds the number if_value.
    struct Change {
        const char* key; const char* old_default; const char* ios_default;
        const char* if_key = nullptr; double if_value = 0.0;
    };

    // Values are the option's key names as graphics.json stores them (the options' enum keys in
    // lib/RecompFrontend/recompui/src/config/ui_config_tab_graphics.cpp and src/config.cpp).
    constexpr Change changes_v1[] = {
        { "msaa_option",   "MSAA2X",   "None" },          // MSAA costs the GPU its tile memory bandwidth
        { "rr_option",     "Variable", "Manual" },        // with rr_manual_value 60, which is already its default
        { "draw_distance", "Double",   "OneAndHalf" },    // fewer objects drawn
    };
    // Framerate follows the screen: 120 on ProMotion, 60 elsewhere and in Low Power Mode. Manual at another rate
    // than 60 was picked by the player and stays.
    constexpr Change changes_v2[] = {
        { "rr_option",     "Manual",   "Display", "rr_manual_value", 60.0 },
    };

    struct Round { int version; const Change* changes; size_t count; };
    constexpr Round rounds[] = {
        { 1, changes_v1, std::size(changes_v1) },
        { 2, changes_v2, std::size(changes_v2) },
    };
    constexpr int latest_version = 2;

    bool applies(const nlohmann::json& json, const Change& change) {
        auto it = json.find(change.key);
        if (it == json.end() || !it->is_string() || it->get<std::string>() != change.old_default) {
            return false;
        }
        if (change.if_key == nullptr) {
            return true;
        }
        auto cond = json.find(change.if_key);
        // Missing: the option's default, which for rr_manual_value is 60.
        return cond == json.end() || (cond->is_number() && cond->get<double>() == change.if_value);
    }
}

void migrate_graphics_defaults(const std::filesystem::path& config_dir) {
    const std::filesystem::path marker = config_dir / "ios_defaults.json";
    std::error_code ec;
    int done_version = 0;
    if (std::ifstream in{ marker }) {
        nlohmann::json m = nlohmann::json::parse(in, nullptr, false);
        done_version = m.is_object() && m.value("version", 0) > 0 ? m.value("version", 0) : 1;
    }
    if (done_version >= latest_version) {
        return;
    }

    const std::filesystem::path graphics = config_dir / "graphics.json";
    nlohmann::json json;
    bool parsed = false;
    if (std::ifstream in{ graphics }) {
        json = nlohmann::json::parse(in, nullptr, false);
        parsed = json.is_object();
    }

    if (parsed) {
        bool changed = false;
        for (const Round& round : rounds) {
            if (round.version <= done_version) {
                continue;
            }
            for (size_t i = 0; i < round.count; i++) {
                const Change& change = round.changes[i];
                if (applies(json, change)) {
                    json[change.key] = change.ios_default;
                    changed = true;
                }
            }
        }
        if (changed) {
            // Keep the settings as they were, in case the player wants the old ones back.
            std::filesystem::copy_file(graphics, config_dir / "graphics.json.before-ios-defaults",
                                       std::filesystem::copy_options::overwrite_existing, ec);
            const std::filesystem::path temp = config_dir / "graphics.json.tmp";
            bool written = false;
            {
                std::ofstream out{ temp, std::ios::binary | std::ios::trunc };
                out << json.dump(4);
                out.close();
                written = !out.fail();
            }
            // A short write (a full disk) must not replace the player's settings with a cut-off file.
            if (written) {
                std::filesystem::rename(temp, graphics, ec);
            }
            if (!written || ec) {
                std::filesystem::remove(temp, ec);
                return; // Try again at the next start rather than mark it done.
            }
        }
    }

    std::ofstream{ marker, std::ios::binary | std::ios::trunc } << "{ \"version\": " << latest_version << " }\n";
}

} // namespace rush2::ios
#endif
