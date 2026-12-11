// SF Rush's keys and Rush 2049's coins on the added tracks (docs/unlocks_plan.md).
//
// Both are picked up the way Rush 2's keys are. The converters place them as Rush 2 KEY records (the KEY class,
// behaviour 8; src/rush1/track1_convert.cpp, src/rush2049/track2049_convert.cpp), so Rush 2's key code runs them: func_800BC3F8
// creates a key, func_8005F118 updates it, func_8005F508 is its pickup. Rush 2 numbers its keys in creation order
// (keys 0-11, Dew cans 12-15) and keeps one u16 mask per track in each player record (+0x18 + track * 2), or for
// players without a profile in the session table 0x800C1DBC. The added tracks race in borrowed slots (HAWAII for the
// race tracks, STUNT1 for the stunt arenas), so while one of them is hosted:
// - Creation (func_800BC3F8 at 0x800BC490): the key's bit comes from its record name instead: KEY1-8 = SF Rush key n,
//   bit n - 1; KEYP1-4 = the PS1 SF Rush's key n (docs/sfrush_ps1.md#keys), bit 8 + n - 1; KEYS0-7 / KEYG0-7 = Rush
//   2049 silver / gold coin, bit 0-7 / 8-15.
// - func_8005F00C (has every racer taken the key? Taken keys aren't shown) and func_8005F418 (take it) use this
//   file's masks, so nothing reaches the host's masks or the Controller Pak.
// - Coins are drawn with Rush 2049's coin models (merged into the converted geometry with behaviour 8): the placement
//   walker's model lookup is redirected to them, and the per-frame breakable update, which sets a breakable's model
//   from its class (KEYO1), keeps a coin's own model. SF Rush keys get the same from src/rush1/track1.cpp's record models
//   (Rush 1's KEYL1).
// - Coins are taken as in Rush 2049, by a car within 9 units of the coin (func_8008B0CC), not by Rush 2's key test,
//   which wants a key in the car's footprint and within about 2 units of its height. SF Rush keys get Rush 1's
//   breakable test from src/rush1/track1.cpp.
// - A coin plays Rush 2049's coin sound (0x06) when it is first taken.
// - Coins shine as in Rush 2049: its coin type (update func_8010E0FC) spawns the spinning GOLDCOING_COIN /
//   SILVERCOINS_COI model as a separate object and gives the coin's own placed node the model COIN_GLOWG1 (file 62)
//   with color +0x3C 0xFFC800FF (gold, 0x80118E14) or 0xC8E6FFFF (silver, 0x80118E18): a disc in its model's xy
//   plane, white in the middle fading to black at the rim (radius 9). Here it is drawn through src/rush2049/
//   battle_render.cpp (slots 160-175) at each coin not yet taken by every racer, facing the camera, placed every
//   frame from the coin's breakable (position +0x2C) by the main loop hook: the breakable update hook doesn't run
//   every frame, and a race's setup clears battle_render's slots after the coins are made.
// Rush 2's own keys and Dew cans aren't touched: once per frame (rush2_collect_frame) their masks are copied from the
// Controller Pak image's profiles, the race players' records and the no-profile table, for the Progress tab. The one
// exception is HAWAII's fifth Dew can (docs/unlocks_plan.md#fifth-dew-can-on-hawaii-v): its bit, 16, is past Rush 2's
// u16 mask, so Rush 2 could never take it. This file keeps it, per profile, in the masks' "rush2_extra" section.
// Masks are kept per profile name in the save file's "collectibles" section (include/data_files.h). Players
// without a profile share one
// session-only set, like Rush 2's no-profile keys. As in Rush 2, keys are only placed with one player (the placement
// walker skips class records when racing with more).
// What they buy (src/unlocks.cpp) is kept with them: each profile's purchases, by item id, in the same file.
// The arcade versions of the SF Rush and Rush 2049 courses (custom tracks in the host slot) carry some of their
// course's keys or coins with the same record names (src/arcade2049/arcade_collectibles.cpp): they count as that
// course's, so a key or coin taken on either version is taken on both. The sfrush_ps1 mod's tracks (the PS1 SF Rush's
// snow, night and stunt versions of SF Rush tracks 1-3, and its own course Chinatown in three versions) carry keys the
// same way.

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "json/json.hpp"

#include "recomp.h"
#include "librecomp/addresses.hpp"
#include "util/file.h"

#include "arcade2049.h"
#include "arcade_checkpoints.h"
#include "data_files.h"
#include "rush2_hooks.h"
#include "rush2.h"
#include "audio2049.h"
#include "battle_render.h"
#include "calspeed.h"
#include "collectibles.h"
#include "online.h"
#include "track1.h"
#include "track2049.h"
#include "track_mod_runtime.h"

namespace {
    using namespace rush2::collectibles;

    constexpr uint32_t track_id = 0x8010C3F0;
    constexpr uint32_t race_players = 0x8010C3E2;   // s16: players in the race.
    constexpr uint32_t game_mode = 0x8010C3E8;      // Rush 2 takes no key in mode 3.
    constexpr uint32_t attract_demo = 0x800FAE6C;   // u8: nonzero while the attract demo runs (every key counts as taken).
    constexpr uint32_t player_slots = 0x800C2140;   // Per player, 0x28 bytes: +1 profile slot, +0x24 record pointer.
    constexpr uint32_t player_slot_size = 0x28;
    constexpr uint32_t profile_of_slot = 0x801174F0;    // s16 per profile slot: -1 = no profile.
    constexpr uint32_t current_record = 0x800D5790;     // The placement record being instantiated.
    constexpr uint32_t pak_records = 0x8004B220;        // 4 paks of 0x2200 bytes: 5 player records of 0x6C0 each.
    constexpr uint32_t pak_stride = 0x2200;
    constexpr uint32_t record_size = 0x6C0;
    constexpr int records_per_pak = 5;
    constexpr int profiles = 4 * records_per_pak;
    constexpr uint32_t rec_flags = 0x01;            // Bit 0: the record is in use.
    constexpr uint32_t rec_name = 0x02;
    constexpr uint32_t rec_keys = 0x18;             // Rush 2's key masks, u16 per track.
    constexpr uint32_t no_profile_keys = 0x800C1DBC;    // Rush 2's key masks of players without a profile (session).
    constexpr int local_players = 2;
    constexpr int name_size = 13;
    constexpr int coin_sound = 0x06;    // Rush 2049's coin pickup.
    // Rush 2049 takes a coin when the car is within its type's radius (type table 0x80117530 + 0x18: 9.0 for both
    // coins). Rush 2's key test wants the key in the car's footprint and within about 2 units of its height, which
    // would make 2049's coins, many of them floating over jumps, very hard to take.
    constexpr float coin_radius = 9.0f;
    constexpr uint32_t cars = 0x801124A0;           // Car state, 0x354 each: position first.
    constexpr uint32_t car_size = 0x354;

    // Courses: SF Rush tracks, then 2049 race tracks, then stunt arenas, then the PS1's Chinatown.
    constexpr int first_rush2049 = sfrush_courses;
    constexpr int first_stunt = first_rush2049 + rush2049_courses;
    constexpr int first_ps1 = first_stunt + stunt2049_courses;
    constexpr int courses = first_ps1 + sfrush_ps1_courses;
    static_assert(first_ps1 == sfrush_ps1_course);
    // After the courses: per Rush 2 track, the bits of its keys and cans past Rush 2's u16 mask (bit 0 = bit 16).
    constexpr int first_rush2_extra = courses;
    using Masks = std::array<uint16_t, courses + rush2_courses>;
    // Whether course c has coins (Rush 2049's tracks and arenas), not keys.
    bool coin_course(int c) { return c >= first_rush2049 && c < first_ps1; }

    std::mutex collect_mutex;
    std::map<std::string, Masks> store;     // By profile name, as in the save file.
    Masks guest{};                          // Players without a profile, this session.
    std::map<std::string, std::set<std::string>> bought;   // Unlock system purchases by profile name.
    std::set<std::string> guest_bought;
    bool store_loaded = false;

    // Coin models in RDRAM for the placement walker's lookup: gold, then silver.
    const char* const coin_models[2] = { "GOLDCOING_COIN", "SILVERCOINS_COI" };
    uint32_t coin_names = 0;
    // Coins of the race being set up or raced (breakable address -> the model it was created with), for the per-frame
    // breakable update. Filled at creation, completed by the first update.
    struct Coin {
        bool seen = false;
        uint32_t node = 0;
        int16_t id = 0;
        uint16_t model = 0;
        int glow = -1;      // battle_render slot of its glow, or -1.
        bool gold = false;
        int bit = -1;
        bool taken = false; // By every racer (before the race too): no glow.
    };
    std::map<uint32_t, Coin> coins;
    constexpr uint32_t race_state = 0x8010C0D0;  // u32, func_800AE670 state: 3 racing, 4-5 race over, 0xA also a race
    constexpr int glow_slot_first = 160;
    constexpr int glow_slots = 16;
    constexpr uint32_t glow_gold = 0xFFC800FF, glow_silver = 0xC8E6FFFF;   // 0x80118E14 / 0x80118E18
    // The glow is additive with no depth writes: centered on the coin, the spinning coin's plane cuts the disc and its
    // near half washes over the coin. Pushed past the coin's 2.5-unit radius, away from the camera, it stays behind.
    constexpr float glow_push = 3.0f;
    bool glows_shown = false;

    void hide_glows() {
        for (int i = 0; i < glow_slots; i++) {
            rush2::battle_render::hide(glow_slot_first + i);
        }
        glows_shown = false;
    }

    // Rush 2's key masks, copied once per frame.
    using Rush2Masks = std::array<uint16_t, rush2_courses>;
    struct Rush2Snapshot {
        std::vector<std::pair<std::string, Rush2Masks>> profiles;   // In-use pak profiles, in pak order.
        Rush2Masks guest{};
    };
    Rush2Snapshot rush2_snapshot;

    // The course an arcade version raced is a version of (rush2::collectibles::raced_arcade_course), set at each race's
    // object setup, or -1; and the bits of the keys and coins that setup placed.
    int race_arcade = -1;
    uint16_t race_bits = 0;

    // The course of the added track being raced, or -1.
    int hosted_course(uint8_t* rdram) {
        int t = MEM_BU(0, (int32_t)track_id);
        if (t == rush2::track2049::host_slot) {
            int k = rush2::track1::race_track();
            if (k >= 1 && k <= sfrush_courses) {
                return k - 1;
            }
            k = rush2::track2049::race_track();
            if (k >= 1 && k <= rush2049_courses) {
                return first_rush2049 + k - 1;
            }
            // An arcade version's coins and keys are its course's (src/arcade2049/arcade_collectibles.cpp).
            if (race_arcade >= 0 && rush2::track_mod::race_track() >= 0) {
                return race_arcade;
            }
        }
        else if (t == rush2::track2049::stunt_host_slot) {
            int n = rush2::track2049::stunt_arena();
            if (n >= 1 && n <= stunt2049_courses) {
                return first_stunt + n - 1;
            }
        }
        return -1;
    }

    // Whether key bit `bit` is HAWAII's fifth Dew can in a race of Rush 2's own HAWAII (no added or custom track in its
    // slot). Rush 2 numbers cans 12 + n as func_800BC3F8 creates them, so the fifth is bit 16, past its u16 mask:
    // func_8005F418 dropped it and func_8005F00C never found it taken, so the can stayed out and played its pickup
    // sound on every pass (GitHub issue #74).
    bool extra_can(uint8_t* rdram, uint32_t bit) {
        return bit == (uint32_t)rush2_extra_can_bit && MEM_BU(0, (int32_t)track_id) == rush2_extra_can_track &&
               rush2::track2049::race_track() == 0 && rush2::track1::race_track() == 0 &&
               rush2::track_mod::race_track() < 0 && rush2::calspeed::race_track() == 0;
    }

    std::string read_name(uint8_t* rdram, uint32_t addr, int size) {
        std::string s;
        for (int i = 0; i < size; i++) {
            uint8_t c = MEM_BU(0, (int32_t)(addr + i));
            if (c == 0) {
                break;
            }
            s.push_back((char)c);
        }
        return s;
    }

    // The bit of a key record on course c: KEY1-8 on an SF Rush track, KEYP1-4 (the PS1's keys) on one or Chinatown,
    // KEYS0-7 / KEYG0-7 on a 2049 one; else -1.
    int bit_of(const std::string& name, int c) {
        if (name.size() < 4 || name.compare(0, 3, "KEY") != 0) {
            return -1;
        }
        if (key_course(c)) {
            if (name.size() == 5 && name[3] == 'P' && name[4] >= '1' && name[4] < '1' + ps1_keys) {
                return ps1_key_bit + name[4] - '1';
            }
            return c < sfrush_courses && name.size() == 4 && name[3] >= '1' && name[3] <= '8' ? name[3] - '1' : -1;
        }
        if (name.size() == 5 && (name[3] == 'S' || name[3] == 'G') && name[4] >= '0' && name[4] < '0' + coins_per_kind) {
            return (name[3] == 'G' ? coins_per_kind : 0) + name[4] - '0';
        }
        return -1;
    }

    // Save file section (include/data_files.h)

    const std::string store_section = "collectibles";

    std::string to_hex(const std::string& s) {
        static const char digits[] = "0123456789abcdef";
        std::string out;
        for (unsigned char c : s) {
            out.push_back(digits[c >> 4]);
            out.push_back(digits[c & 15]);
        }
        return out;
    }

    bool from_hex(const std::string& s, std::string& out) {
        auto digit = [](char c) {
            return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        };
        if (s.size() % 2 != 0) {
            return false;
        }
        out.clear();
        for (size_t i = 0; i < s.size(); i += 2) {
            int hi = digit(s[i]), lo = digit(s[i + 1]);
            if (hi < 0 || lo < 0) {
                return false;
            }
            out.push_back((char)(hi << 4 | lo));
        }
        return true;
    }

    std::string printable(const std::string& name) {
        std::string s;
        for (char c : name) {
            s.push_back(c >= 0x20 && c < 0x7F ? c : '?');
        }
        return s;
    }

    // The section: { "version": 1, "profiles": [ { "name": "BOB", "key": "424f42", "sfrush": [7 masks],
    // "rush2049": [6 masks], "stunt2049": [4 masks], "sfrush_ps1": [1 mask], "rush2_extra": [12 masks],
    // "unlocks": [item ids] } ] }. key is the
    // name's bytes (the game's character set isn't always ASCII); name is only for reading. A section a save doesn't
    // have (sfrush_ps1 before Chinatown's keys) reads as nothing found.
    struct Section {
        const char* key;
        int first;
        int count;
    };
    constexpr Section sections[] = { { "sfrush", 0, sfrush_courses }, { "rush2049", first_rush2049, rush2049_courses },
                                     { "stunt2049", first_stunt, stunt2049_courses },
                                     { "sfrush_ps1", first_ps1, sfrush_ps1_courses },
                                     { "rush2_extra", first_rush2_extra, rush2_courses } };

    void load_store() {
        if (store_loaded) {
            return;
        }
        store_loaded = true;
        // Test aid: RUSH2_TEST_GUEST_UNLOCKS=ID,ID... gives the guest (JUST PLAY) those unlock items for the run, as if
        // bought in the shop (src/unlocks.cpp's item ids, e.g. engine_9, tires_slicks). Never saved: the guest's are
        // kept in memory only.
        if (const char* ids = std::getenv("RUSH2_TEST_GUEST_UNLOCKS")) {
            std::string list = ids;
            for (size_t at = 0; at < list.size();) {
                size_t comma = list.find(',', at);
                std::string id = list.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
                if (!id.empty()) guest_bought.insert(id);
                at = comma == std::string::npos ? list.size() : comma + 1;
            }
        }
        nlohmann::json j = nlohmann::json::parse(
            rush2::data_files::read(rush2::data_files::File::Saves, store_section), nullptr, false);
        if (j.is_discarded() || !j.contains("profiles") || !j["profiles"].is_array()) {
            return;
        }
        for (const auto& pj : j["profiles"]) {
            std::string name;
            if (!pj.is_object() || !pj.contains("key") || !pj["key"].is_string() ||
                !from_hex(pj["key"].get<std::string>(), name) || name.empty()) {
                continue;
            }
            Masks& m = store[name];
            if (pj.contains("unlocks") && pj["unlocks"].is_array()) {
                for (const auto& id : pj["unlocks"]) {
                    if (id.is_string()) {
                        bought[name].insert(id.get<std::string>());
                    }
                }
            }
            for (const Section& s : sections) {
                if (!pj.contains(s.key) || !pj[s.key].is_array()) {
                    continue;
                }
                const auto& list = pj[s.key];
                for (int i = 0; i < s.count && i < (int)list.size(); i++) {
                    if (list[i].is_number_unsigned()) {
                        m[s.first + i] = (uint16_t)list[i].get<uint32_t>();
                    }
                }
            }
        }
    }

    void save_store() {
        nlohmann::json list = nlohmann::json::array();
        std::set<std::string> names;
        for (const auto& [name, m] : store) {
            if (m != Masks{}) names.insert(name);
        }
        for (const auto& [name, ids] : bought) {
            if (!ids.empty()) names.insert(name);
        }
        for (const std::string& name : names) {
            auto it = store.find(name);
            Masks m = it != store.end() ? it->second : Masks{};
            nlohmann::json pj = { { "name", printable(name) }, { "key", to_hex(name) } };
            for (const Section& s : sections) {
                pj[s.key] = std::vector<uint16_t>(m.begin() + s.first, m.begin() + s.first + s.count);
            }
            auto ids = bought.find(name);
            if (ids != bought.end() && !ids->second.empty()) {
                pj["unlocks"] = std::vector<std::string>(ids->second.begin(), ids->second.end());
            }
            list.push_back(pj);
        }
        rush2::data_files::write(rush2::data_files::File::Saves, store_section,
            nlohmann::json{ { "version", 1 }, { "profiles", list } }.dump());
    }

    // A player's profile name, or "" without a profile.
    std::string name_of_player(uint8_t* rdram, int player) {
        uint32_t slot = player_slots + (uint32_t)player * player_slot_size;
        int online_player = rush2::online::game::local_race_player();
        if (online_player >= 0) {
            // An online race (src/online/online_game.cpp): the records have no profile slot; this machine's players'
            // point at their own profiles, the others' at copies, which collect for nobody here.
            if (player < online_player || player >= online_player + rush2::online::game::local_race_players()) {
                return "";
            }
            uint32_t record = (uint32_t)MEM_W(0, (int32_t)(slot + 0x24));
            if (!rush2::in_game_ram(record) || (MEM_BU(0, (int32_t)(record + rec_flags)) & 1) == 0) {
                return "";
            }
            return read_name(rdram, record + rec_name, name_size);
        }
        uint8_t profile_slot = MEM_BU(0, (int32_t)(slot + 1));
        if (profile_slot >= profiles || (int16_t)MEM_H(0, (int32_t)(profile_of_slot + profile_slot * 2)) == -1) {
            return "";
        }
        uint32_t record = (uint32_t)MEM_W(0, (int32_t)(slot + 0x24));
        if (!rush2::in_game_ram(record)) {
            return "";
        }
        return read_name(rdram, record + rec_name, name_size);
    }

    // A race player's masks: its profile's (by name), or the no-profile set. profile_name gets the name, or "".
    Masks& masks_of(uint8_t* rdram, int player, std::string& profile_name) {
        profile_name = name_of_player(rdram, player);
        if (profile_name.empty()) {
            return guest;
        }
        load_store();
        return store[profile_name];
    }

    int bits(uint32_t v) {
        int n = 0;
        for (; v != 0; v &= v - 1) n++;
        return n;
    }

    // Points: 1 per key and silver coin, 2 per Dew can and gold coin. A key found counts whether or not the version it
    // was found on is still installed; installed limits the keys to those of versions the player has (max_points()).
    // A Rush 2 track's mask with the bits this file keeps for it (rush2_can_bits).
    uint32_t rush2_mask(const Rush2Masks& r2, const Masks& m, int t) {
        return r2[t] | (uint32_t)m[first_rush2_extra + t] << 16;
    }

    int points_of(const Rush2Masks& r2, const Masks& m, bool installed = false) {
        int p = 0;
        for (int t = 0; t < rush2_courses; t++) {
            uint32_t mask = rush2_mask(r2, m, t);
            uint32_t cans = rush2_can_bits & ((1u << (12 + rush2_cans_on(t))) - 1);
            p += bits(mask & rush2_key_bits) + 2 * bits(mask & cans);
        }
        for (int c = 0; c < courses; c++) {
            p += key_course(c) ? bits(m[c] & rush2::collectibles::key_bits(c, installed))
                               : bits(m[c] & silver_bits) + 2 * bits(m[c] & gold_bits);
        }
        return p;
    }

    // Rush 2's masks of a profile (or of players without one) from the last frame's copy.
    Rush2Masks rush2_masks_of(const std::string& name) {
        if (name.empty()) {
            return rush2_snapshot.guest;
        }
        for (const auto& [listed, masks] : rush2_snapshot.profiles) {
            if (listed == name) {
                return masks;
            }
        }
        return Rush2Masks{};
    }

    Masks side_masks_of(const std::string& name) {
        if (name.empty()) {
            return guest;
        }
        auto it = store.find(name);
        return it != store.end() ? it->second : Masks{};
    }

    Progress progress_of(const std::string& name, const Rush2Masks& r2, const Masks& m) {
        Progress p;
        p.name = name;
        for (int t = 0; t < rush2_courses; t++) {
            p.rush2[t] = rush2_mask(r2, m, t);
        }
        std::copy(m.begin(), m.begin() + sfrush_courses, p.sfrush.begin());
        std::copy(m.begin() + first_rush2049, m.begin() + first_stunt, p.rush2049.begin());
        std::copy(m.begin() + first_stunt, m.begin() + first_ps1, p.stunt2049.begin());
        // Only the PS1 course's mask: Masks goes on past it with the Rush 2 extra bits, and copying to m.end() overran
        // sfrush_ps1 by 12 masks, which smashed the caller's saved registers on iOS (car select crashed at once).
        std::copy(m.begin() + first_ps1, m.begin() + courses, p.sfrush_ps1.begin());
        return p;
    }
}

uint16_t rush2::collectibles::course_mask(const Progress& p, int course) {
    if (course < 0) return 0;
    if (course < first_rush2049) return p.sfrush[size_t(course)];
    if (course < first_stunt) return p.rush2049[size_t(course - first_rush2049)];
    if (course < first_ps1) return p.stunt2049[size_t(course - first_stunt)];
    if (course < courses) return p.sfrush_ps1[size_t(course - first_ps1)];
    return 0;
}

std::vector<Progress> rush2::collectibles::progress() {
    std::lock_guard lock{ collect_mutex };
    load_store();
    std::vector<Progress> out;
    auto add = [&](const std::string& name, const Rush2Masks& r2, const Masks& m) {
        out.push_back(progress_of(name, r2, m));
    };
    for (const auto& [name, r2] : rush2_snapshot.profiles) {
        auto it = store.find(name);
        add(name, r2, it != store.end() ? it->second : Masks{});
    }
    for (const auto& [name, m] : store) {
        bool listed = std::any_of(rush2_snapshot.profiles.begin(), rush2_snapshot.profiles.end(),
                                  [&](const auto& e) { return e.first == name; });
        if (!listed && m != Masks{}) {
            add(name, Rush2Masks{}, m);
        }
    }
    add("", rush2_snapshot.guest, guest);
    return out;
}

void rush2::collectibles::clear_profile(uint8_t* rdram, int p) {
    if (p < 0 || p >= profiles) {
        return;
    }
    uint32_t record = pak_records + (p / records_per_pak) * pak_stride + (p % records_per_pak) * record_size;
    std::string name = read_name(rdram, record + rec_name, name_size);
    std::lock_guard lock{ collect_mutex };
    load_store();
    bool erased = !name.empty() && store.erase(name) != 0;
    erased = (!name.empty() && bought.erase(name) != 0) || erased;
    if (erased) {
        save_store();
    }
}

std::string rush2::collectibles::player_name(uint8_t* rdram, int player) {
    return name_of_player(rdram, player);
}

Progress rush2::collectibles::player_progress(uint8_t* rdram, int player) {
    std::lock_guard lock{ collect_mutex };
    std::string name;
    Masks m = masks_of(rdram, player, name);
    return progress_of(name, rush2_masks_of(name), m);
}

int rush2::collectibles::points(const std::string& name) {
    std::lock_guard lock{ collect_mutex };
    load_store();
    return points_of(rush2_masks_of(name), side_masks_of(name));
}

int rush2::collectibles::max_points() {
    Rush2Masks r2;
    r2.fill(0xFFFF);
    Masks m;
    m.fill(0xFFFF);
    return points_of(r2, m, true);
}

bool rush2::collectibles::rush2_extra_can_found(const std::string& name, bool anyone) {
    std::lock_guard lock{ collect_mutex };
    load_store();
    constexpr int at = first_rush2_extra + rush2_extra_can_track;
    constexpr uint16_t bit = 1u << (rush2_extra_can_bit - 16);
    if (!anyone) {
        return (side_masks_of(name)[at] & bit) != 0;
    }
    bool found = (guest[at] & bit) != 0;
    for (const auto& [listed, m] : store) {
        found = found || (m[at] & bit) != 0;
    }
    return found;
}

std::set<std::string> rush2::collectibles::purchases(const std::string& name) {
    std::lock_guard lock{ collect_mutex };
    load_store();
    if (name.empty()) {
        return guest_bought;
    }
    auto it = bought.find(name);
    return it != bought.end() ? it->second : std::set<std::string>{};
}

void rush2::collectibles::reset_purchases(const std::string& name) {
    std::lock_guard lock{ collect_mutex };
    load_store();
    if (name.empty()) {
        guest_bought.clear();
    }
    else if (bought.erase(name) != 0) {
        save_store();
    }
}

bool rush2::collectibles::purchase(const std::string& name, const std::string& id, int cost, int spent) {
    std::lock_guard lock{ collect_mutex };
    load_store();
    std::set<std::string>& ids = name.empty() ? guest_bought : bought[name];
    if (ids.contains(id) || points_of(rush2_masks_of(name), side_masks_of(name)) - spent < cost) {
        return false;
    }
    ids.insert(id);
    if (!name.empty()) {
        save_store();
    }
    return true;
}

// func_800B0228 at 0x800B02B4, the top of the game thread's main loop (every frame): copies Rush 2's key masks for
// the Progress tab. A race player's record (player slot + 0x24) is read too, in case it is newer than the pak image's.
extern "C" void rush2_collect_frame(uint8_t* rdram, recomp_context* ctx) {
    rush2::arcade2049::checkpoints_frame(rdram, ctx);   // the Arcade Checkpoints option's banners
    Rush2Snapshot snap;
    auto masks_at = [&](uint32_t record) {
        Rush2Masks m;
        for (int t = 0; t < rush2_courses; t++) {
            m[t] = MEM_HU(0, (int32_t)(record + rec_keys + t * 2));
        }
        return m;
    };
    for (int p = 0; p < profiles; p++) {
        uint32_t record = pak_records + (p / records_per_pak) * pak_stride + (p % records_per_pak) * record_size;
        std::string name = read_name(rdram, record + rec_name, name_size);
        bool listed = std::any_of(snap.profiles.begin(), snap.profiles.end(), [&](const auto& e) { return e.first == name; });
        if ((MEM_BU(0, (int32_t)(record + rec_flags)) & 1) != 0 && !name.empty() && !listed) {
            snap.profiles.emplace_back(name, masks_at(record));
        }
    }
    for (int player = 0; player < local_players; player++) {
        if (rush2::online::game::local_race_player() >= 0) {
            break;  // Online the records have no profile slots (name_of_player).
        }
        uint32_t slot = player_slots + (uint32_t)player * player_slot_size;
        uint8_t profile_slot = MEM_BU(0, (int32_t)(slot + 1));
        uint32_t record = (uint32_t)MEM_W(0, (int32_t)(slot + 0x24));
        if ((int16_t)MEM_H(0, (int32_t)(profile_of_slot + profile_slot * 2)) == -1 || !rush2::in_game_ram(record)) {
            continue;
        }
        std::string name = read_name(rdram, record + rec_name, name_size);
        for (auto& [listed, masks] : snap.profiles) {
            if (listed == name) {
                masks = masks_at(record);
            }
        }
    }
    for (int t = 0; t < rush2_courses; t++) {
        snap.guest[t] = MEM_HU(0, (int32_t)(no_profile_keys + t * 2));
    }
    std::lock_guard lock{ collect_mutex };
    rush2_snapshot = std::move(snap);
    int state = MEM_W(0, (int32_t)race_state);
    bool racing = (state >= 3 && state <= 5) || state == 0xA;
    if (!coins.empty() && coin_course(hosted_course(rdram)) && racing) {
        static const float axes[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 };
        for (const auto& [breakable, coin] : coins) {
            if (coin.glow < 0) {
                continue;
            }
            if (coin.taken) {
                rush2::battle_render::hide(coin.glow);
                continue;
            }
            float pos[3];
            for (int i = 0; i < 3; i++) {
                uint32_t w = (uint32_t)MEM_W(0, (int32_t)(breakable + 0x2C + i * 4));
                std::memcpy(&pos[i], &w, sizeof(float));
            }
            rush2::battle_render::place(coin.glow, "COIN_GLOWG1", axes, pos, coin.gold ? glow_gold : glow_silver, -1,
                                        false, true, glow_push);
            glows_shown = true;
        }
    }
    else if (glows_shown) {
        hide_glows();
    }
}

// Start of func_8008BC64 (the race's object setup, before the placement is instantiated): a new race's coins.
extern "C" void rush2_collect_race_reset(uint8_t* rdram, recomp_context* ctx) {
    bool mod_race = MEM_BU(0, (int32_t)track_id) == rush2::track2049::host_slot && rush2::track_mod::race_track() >= 0 &&
                    rush2::track_mod::race_type() == rush2::track_mod::race_race;
    int arcade = mod_race ? rush2::collectibles::raced_arcade_course() : -1;
    std::lock_guard lock{ collect_mutex };
    coins.clear();
    hide_glows();
    race_arcade = arcade;
    race_bits = 0;
}

uint16_t rush2::collectibles::race_pickups() {
    std::lock_guard lock{ collect_mutex };
    return race_bits;
}

int rush2::collectibles::race_arcade_course() {
    std::lock_guard lock{ collect_mutex };
    return rush2::track_mod::race_track() >= 0 ? race_arcade : -1;
}

// func_800BC3F8 at 0x800BC490 ($v1 = the new key, its number at +0x68): on an added track, the bit named by its record.
extern "C" void rush2_collect_number(uint8_t* rdram, recomp_context* ctx) {
    int c = hosted_course(rdram);
    if (c < 0) {
        return;
    }
    uint32_t key = (uint32_t)ctx->r3;
    std::string name = read_name(rdram, (uint32_t)MEM_W(0, (int32_t)current_record), 16);
    int bit = bit_of(name, c);
    if (bit < 0) {
        return;
    }
    MEM_H(0, (int32_t)(key + 0x68)) = (int16_t)bit;
    {
        std::lock_guard lock{ collect_mutex };
        race_bits |= (uint16_t)(1u << bit);
    }
    if (coin_course(c)) {
        // The radius of the hit test's first, sphere check (func_8008B95C).
        uint32_t radius;
        std::memcpy(&radius, &coin_radius, sizeof(radius));
        MEM_W(0, (int32_t)(key + 0x54)) = (int32_t)radius;
        rush2::battle_render::ready(rdram);
        std::lock_guard lock{ collect_mutex };
        Coin coin;
        coin.glow = coins.size() < glow_slots ? glow_slot_first + (int)coins.size() : -1;
        coin.gold = bit >= coins_per_kind;
        coin.bit = bit;
        int players = (int16_t)MEM_H(0, (int32_t)race_players);
        std::string name;
        coin.taken = players > 0;
        for (int p = 0; p < players; p++) {
            coin.taken = coin.taken && (masks_of(rdram, p, name)[c] >> bit & 1) != 0;
        }
        coins[key] = coin;
    }
}

// Start of func_8005F00C ($a0 = key bit): returns ($v0) whether every racer has taken the key. On an added track the
// answer comes from this file's masks.
extern "C" int rush2_collect_taken(uint8_t* rdram, recomp_context* ctx) {
    // Online each machine knows only its own players' profiles (the others' records are copies), so the answer
    // differed by machine and a key could be out on one only, where touching it changed the synced player record:
    // every key is out online, on every track, and taking it still counts for this machine's players.
    if (rush2::online::game::in_race()) {
        ctx->r2 = 0;
        return 1;
    }
    uint32_t bit = (uint32_t)ctx->r4 & 31;
    int c = hosted_course(rdram);
    if (c < 0 && extra_can(rdram, bit)) {
        c = first_rush2_extra + rush2_extra_can_track;
        bit -= 16;
    }
    else if (c < 0) {
        return 0;
    }
    if (MEM_BU(0, (int32_t)attract_demo) != 0) {
        ctx->r2 = 1;
        return 1;
    }
    int players = (int16_t)MEM_H(0, (int32_t)race_players);
    std::lock_guard lock{ collect_mutex };
    std::string name;
    for (int p = 0; p < players; p++) {
        if ((masks_of(rdram, p, name)[c] >> bit & 1) == 0) {
            ctx->r2 = 0;
            return 1;
        }
    }
    ctx->r2 = 1;
    return 1;
}

// Start of func_8005F418 ($a0 = key bit, $a1 = player): the player takes the key. On an added track it goes into this
// file's masks (saved at once for a profile).
extern "C" int rush2_collect_take(uint8_t* rdram, recomp_context* ctx) {
    uint32_t bit = (uint32_t)ctx->r4 & 31;
    int c = hosted_course(rdram);
    if (c < 0 && extra_can(rdram, bit)) {
        c = first_rush2_extra + rush2_extra_can_track;
        bit -= 16;
    }
    else if (c < 0) {
        return 0;
    }
    if (MEM_BU(0, (int32_t)attract_demo) != 0 || MEM_W(0, (int32_t)game_mode) == 3) {
        return 1;
    }
    int player = (int32_t)ctx->r5;
    bool taken;
    {
        std::lock_guard lock{ collect_mutex };
        std::string name;
        uint16_t& mask = masks_of(rdram, player, name)[c];
        uint16_t before = mask;
        mask |= (uint16_t)(1u << bit);
        taken = mask != before;
        for (auto& [address, coin] : coins) {
            if (coin.bit == (int)bit) coin.taken = true;
        }
        if (taken && !name.empty()) {
            save_store();
        }
    }
    if (taken && coin_course(c) && rush2::audio2049::loaded()) {
        rush2::audio2049::sfx_start(coin_sound);
    }
    return 1;
}

// Start of func_8008B0CC, the car hit test for a breakable ($a0 = the car, $a1 = the breakable; returns $v0): a coin is
// taken as in Rush 2049, by a car within coin_radius of it.
extern "C" int rush2_collect_hit(uint8_t* rdram, recomp_context* ctx) {
    uint32_t breakable = (uint32_t)ctx->r5;
    {
        std::lock_guard lock{ collect_mutex };
        if (!coins.contains(breakable)) {
            return 0;
        }
    }
    auto f = [&](uint32_t addr) {
        uint32_t w = (uint32_t)MEM_W(0, (int32_t)addr);
        float v;
        std::memcpy(&v, &w, sizeof(v));
        return v;
    };
    uint32_t car = cars + (int16_t)ctx->r4 * car_size;
    float d2 = 0.0f;
    for (int i = 0; i < 3; i++) {
        float d = f(breakable + 0x2C + i * 4) - f(car + i * 4);
        d2 += d * d;
    }
    ctx->r2 = d2 < coin_radius * coin_radius;
    return 1;
}

// func_80081790 at 0x8008194C, the placement walker's model lookup ($a0 = the class's model, KEYO1 for a key): a coin
// draws Rush 2049's coin model.
extern "C" void rush2_collect_record_model(uint8_t* rdram, recomp_context* ctx) {
    int c = hosted_course(rdram);
    if (!coin_course(c)) {
        return;
    }
    int bit = bit_of(read_name(rdram, (uint32_t)MEM_W(0, (int32_t)current_record), 16), c);
    if (bit < 0) {
        return;
    }
    if (coin_names == 0) {
        coin_names = (uint32_t)((uint8_t*)recomp::alloc(rdram, 32) - rdram) + 0x80000000;
        for (int k = 0; k < 2; k++) {
            for (int i = 0; i < 16; i++) {
                size_t n = strlen(coin_models[k]);
                MEM_B(0, (int32_t)(coin_names + k * 16 + i)) = i < (int)n ? coin_models[k][i] : 0;
            }
        }
    }
    ctx->r4 = (int32_t)(coin_names + (bit >= coins_per_kind ? 0 : 16));
}

// func_8008A01C at 0x8008A0CC, the per-frame breakable update ($s0 = the breakable, $t3 = its node, $a0 = the model
// about to be set from the breakable's +0x62 id, KEYO1 for a key): a coin keeps the model it was created with while
// the id is the one it started with.
extern "C" void rush2_collect_breakable_model(uint8_t* rdram, recomp_context* ctx) {
    std::lock_guard lock{ collect_mutex };
    if (coins.empty()) {
        return;
    }
    uint32_t breakable = (uint32_t)ctx->r16;
    auto it = coins.find(breakable);
    if (it == coins.end()) {
        return;
    }
    uint32_t node = (uint32_t)ctx->r11;
    Coin& coin = it->second;
    if (!coin.seen) {
        coin.seen = true;
        coin.node = node;
        coin.id = (int16_t)MEM_H(0, (int32_t)(breakable + 0x62));
        coin.model = (uint16_t)MEM_HU(0, (int32_t)(node + 0xC));
    }
    bool untaken = coin.node == node && coin.id == (int16_t)MEM_H(0, (int32_t)(breakable + 0x62));
    if (untaken) {
        ctx->r4 = coin.model;
    }
}
