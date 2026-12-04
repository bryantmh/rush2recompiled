// The race announcer: the Sound tab's Announcer picks which game's voice calls a race's countdown, its GO and its
// checkpoints, and the Games tab's Laps to Go adds Rush 2049's lap calls (docs/announcer.md). Rush 2's stays the
// default and plays as the game does.
//
// Rush 2 calls the countdown from race_countdown_update (each frame of the race intro, once per frame for the last
// view): when the countdown digit (0x8010C014, trunc(time left of 3.5 s + 0.999)) drops, 3 plays sound 0x71, 2 plays
// 0x72 and 1 plays 0x69, all through menu_play_sound. As the race starts, func_800AE670 plays 0x6C (GO). A human car's
// checkpoint (checkpoint_passed) plays the chime 0x4B and then 0x60. The hooks at those calls mark the cue, and the
// hook at the start of menu_play_sound plays the chosen announcer in its place:
// - California Speed's countdown is 2.5 s (0x80093158), so its digit starts at 3 with no sound; 0x800ADB00 plays
//   0x5B on 2, 0x5C on 1 and 0x5D on 0, as its race starts. Here they play on Rush 2's 2, 1 and GO, and 3 is silent,
//   at California Speed's pitch 0.5 (its table 0x80057D0C) through src/car_engines.cpp.
// - California Speed's checkpoint handler (0x800802E8) plays 0x5E ("Checkpoint!", pitch 0.5) at a human car's
//   checkpoint and lap, but on a lap once the fewest laps any human has left (0x800F779D) is 1 it plays 0x80A7 in its
//   place, a stop of a sound that doesn't exist, so that lap is silent. It plays here in place of Rush 2's 0x60 (the
//   chime stays), silent in the same case (Rush 2's 0x8010C020 is the same count).
// - SF Rush's N64 countdown (0x41, 0x42, 0x39 and GO 0x3C) is Rush 2's: the same samples at the same pitches. Rush
//   2049's (0x4B-0x4E) is Rush 2's recordings re-encoded, so neither has a choice.
// Without California Speed's ROM Rush 2's sound plays.
//
// Laps to Go: Rush 2049's checkpoint handler (func_800D24C8) keeps the fewest laps any human has left (0x80152014),
// as Rush 2's does (0x8010C020); when a human's lap lowers it, and the race isn't over for that car, it plays "Final
// lap!" (0x4A) at 1, else the number word 0x4F + laps left (0x51 "two" .. 0x56 "seven") and then "laps to go" (0x50,
// queued through func_800D197C). Here that runs at the same point of Rush 2's checkpoint_passed (0x8008F340), after
// California Speed's "Checkpoint!" if it plays, and only up to seven laps left (0x57 on is another sound).

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <deque>

#include "recomp.h"
#include "announcer.h"
#include "audio2049.h"
#include "calspeed.h"
#include "car_engines.h"
#include "rush2_hooks.h"
#include "sfx_sweep.h"
#include "track2049.h"

namespace {
    using rush2::announcer::Choice;

    std::atomic<uint32_t> choice = (uint32_t)Choice::Rush2;
    std::atomic<bool> laps_to_go = false;
    // The cue whose call to menu_play_sound comes next, or -1.
    std::atomic<int> pending = -1;

    // By cue: 0 GO, then 1, 2 and 3, 4 a checkpoint, 5 a checkpoint California Speed keeps silent.
    constexpr int cue_count = 6;
    constexpr int checkpoint_cue = 4, silent_checkpoint_cue = 5;
    constexpr int rush2_sounds[cue_count] = { 0x6C, 0x69, 0x72, 0x71, 0x60, 0x60 };
    constexpr int calspeed_sounds[cue_count] = { 0x5D, 0x5C, 0x5B, -1, 0x5E, -1 };
    constexpr float calspeed_pitch = 0.5f;   // 0x80057D0C [id * 3] for 0x5B-0x5E

    constexpr uint32_t sounds_on = 0x800D5700;          // s32: menu_play_sound returns at once while 0.
    constexpr uint32_t race_game_mode = 0x800FAE6C;     // u8: checkpoint_passed plays no sounds while nonzero,
    constexpr uint32_t race_mode_option = 0x8010C169;   // u8: nor while this is.
    constexpr uint32_t fewest_laps_left = 0x8010C020;   // s8: the fewest laps any human has left.
    constexpr uint32_t car_laps = 0x7FD;                // s8: a car's laps done.

    // Rush 2049's lap calls (N64 ids), played one after another.
    constexpr int final_lap = 0x4A, laps_to_go_word = 0x50, number_words = 0x4F;   // 0x4F + n says n, for n 2-7
    std::deque<int> lap_calls;
    int lap_call_handle = -1;
    // How long a lap call waits for California Speed's "Checkpoint!" to end, in frames, in case nothing mixes it.
    int wait_frames = 0;
}

void rush2::announcer::set(Choice c) {
    choice = (uint32_t)c;
}

void rush2::announcer::set_laps_to_go(bool on) {
    laps_to_go = on;
}

extern "C" void rush2_announcer_cue(uint8_t* rdram, recomp_context*, int cue) {
    pending = choice.load() == (uint32_t)Choice::Rush2 ? -1 : cue;
    // The frame is the audio stream's (RUSH2_AUDIO_LEVELS dumps), for checking a run's recording.
    fprintf(stderr, "[announcer] cue %d, announcer %u, stream frame %llu\n", cue, choice.load(),
            (unsigned long long)rush2::sfx_sweep::dump_frames());
    // GO: starts loading Rush 2049's sounds if nothing has, so the first lap call has them.
    if (cue == 0 && laps_to_go) rush2::track2049::music_ready();
    (void)rdram;
}

// checkpoint_passed_8008F220 at 0x8008F4A8, about to play its second checkpoint sound ($a3: 0x60 at a checkpoint or
// a lap, a finish place call at the end of the race). $sp + 0x1F is set when this checkpoint ended a lap.
extern "C" void rush2_announcer_checkpoint_cue(uint8_t* rdram, recomp_context* ctx) {
    bool lap = MEM_BU(0x1F, (int32_t)ctx->r29) != 0;
    bool silent = lap && MEM_B(0, (int32_t)fewest_laps_left) == 1;
    rush2_announcer_cue(rdram, ctx, silent ? silent_checkpoint_cue : checkpoint_cue);
}

// Start of menu_play_sound ($a0 = sound). True when the chosen announcer played in its place.
extern "C" bool rush2_announcer_sound(uint8_t* rdram, recomp_context* ctx) {
    int cue = pending.exchange(-1);
    // menu_play_sound plays nothing while 0x800D5700 is 0; neither does the announcer.
    if (cue < 0 || cue >= cue_count || (int)ctx->r4 != rush2_sounds[cue] || MEM_W(0, (int32_t)sounds_on) == 0) {
        return false;
    }
    Choice c = (Choice)choice.load();
    if (c != Choice::CalSpeed || rush2::calspeed::get_rom() == nullptr) return false;
    int id = calspeed_sounds[cue];
    if (id >= 0 && !rush2::car_engines::play_calspeed_sound(rdram, id, calspeed_pitch)) return false;
    fprintf(stderr, "[announcer] cue %d played by announcer %u\n", cue, (uint32_t)c);
    ctx->r2 = 0;
    return true;
}

// checkpoint_passed_8008F220 at 0x8008F340, a human car's lap just counted: $v0 = the fewest laps any human had left
// (0x8010C020) before it, $t7 = after it, $v1 = the race's laps (0x8010C0E2), $a2 = the car.
extern "C" void rush2_announcer_lap(uint8_t* rdram, recomp_context* ctx) {
    if (!laps_to_go) return;
    int before = (int8_t)ctx->r2, left = (int8_t)ctx->r15, laps = (int16_t)ctx->r3;
    if (MEM_B(car_laps, (int32_t)ctx->r6) == laps || before == left) return;
    // Rush 2's checkpoint sounds are skipped in these modes; so are the calls.
    if (MEM_BU(0, (int32_t)race_game_mode) != 0 || MEM_BU(0, (int32_t)race_mode_option) != 0 ||
        MEM_W(0, (int32_t)sounds_on) == 0) {
        return;
    }
    if (left == 1) {
        lap_calls = { final_lap };
    }
    else if (left >= 2 && left <= 7) {
        lap_calls = { number_words + left, laps_to_go_word };
    }
    else {
        return;
    }
    wait_frames = 120;
    fprintf(stderr, "[announcer] %d laps to go\n", left);
}

// Each frame (func_800AE670's entry): plays the queued lap calls one after another.
void rush2::announcer::frame(uint8_t* rdram) {
    if (lap_calls.empty() && lap_call_handle < 0) return;
    if (!rush2::track2049::music_ready() || !rush2::audio2049::loaded()) {
        lap_calls.clear();   // Without Rush 2049's sounds, nothing to say.
        lap_call_handle = -1;
        return;
    }
    rush2::track2049::effects_running(rdram);   // The 2049 effects are mixed only while something reports them.
    if (lap_call_handle >= 0 && rush2::audio2049::sfx_active(lap_call_handle)) return;
    lap_call_handle = -1;
    if (lap_calls.empty()) return;
    // After California Speed's "Checkpoint!", as it was called first.
    if (wait_frames > 0 && rush2::car_engines::one_shot_playing()) {
        wait_frames--;
        return;
    }
    int id = lap_calls.front();
    lap_calls.pop_front();
    lap_call_handle = rush2::audio2049::sfx_start(id);
    fprintf(stderr, "[announcer] lap call 0x%X, stream frame %llu\n", id,
            (unsigned long long)rush2::sfx_sweep::dump_frames());
}

// func_800AE670's entry (the game state machine, each frame).
extern "C" void rush2_announcer_frame(uint8_t* rdram, recomp_context*) {
    rush2::announcer::frame(rdram);
}

// Test aid: RUSH2_TEST_ANNOUNCER_CAR=<car> makes checkpoint_passed take that car (a computer car, which drives the
// course by itself) for a human one, so its checkpoints and laps play the checkpoint sounds and lap calls a player's
// would. checkpoint_passed_8008F220 at 0x8008F2F0: $t4 = the car's kind (8 human, 0x800D9C18 + 9 x car), $t0 = the
// car.
extern "C" void rush2_announcer_test_car(uint8_t*, recomp_context* ctx) {
    static const int car = [] {
        const char* v = getenv("RUSH2_TEST_ANNOUNCER_CAR");
        return v != nullptr ? atoi(v) : -1;
    }();
    if (car >= 0 && (int)ctx->r8 == car) ctx->r12 = 8;
}
