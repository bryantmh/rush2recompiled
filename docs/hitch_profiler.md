# Hitch profiler

A sampling profiler built into the game for finding what causes long frames. It is off unless `RUSH2_HITCH_LOG` is set.

## Recording

`RUSH2_HITCH_LOG=<file>` starts a sampler thread in `rush2::hitch::start` (`src/hitch_profiler.cpp`, called first
thing in `main`). About once a millisecond it suspends each thread that used CPU since the last tick, walks its stack
and resumes it. It always samples the game threads (`[Game] N`), `Gfx Thread`, `VI Thread`, `SP Task Thread`,
`RT64 Present` and `RT64 Workload`, so a thread that is blocked shows what it is waiting on. The log also gets frame
markers:

- `D` / `d`: ultramodern's gfx thread hands a display list to RT64 / RT64 returns (`send_dl`).
  `ultramodern::displaylist_profile_mark`, in `lib/N64ModernRuntime` `events.cpp`.
- `P` / `p`: RT64's swap chain present begins / ends. `RT64::presentProfileMark`, in `lib/rt64`
  `rt64_present_queue.cpp`.
- `rush2::hitch::mark(tag)`: any named marker.

The stack walk reads each module's unwind table (`.pdata`) itself and never calls `RtlLookupFunctionEntry`, the heap or
the loader while a thread is suspended, so it can't deadlock on a lock the suspended thread holds. A 50-second run
logs about 30 MB. The game behaves the same with it on: a race run with and without it reached the same race clock.

The walk reads only inside the thread's stack (the bounds in its TEB), so it never raises an exception (dispatching one
takes locks the suspended thread may hold), and modules unloaded since are dropped from its list. A run of 2026-10-21
stopped logging at 57 s with a background thread left suspended; the scanner thread now resumes any thread the sampler
has held for more than 100 ms and the log gets a `watchdog` mark for it.

A run from launch to a race, stepping through the track and car selects (shots.py gives the timing; set the car and
track explicitly):

```
RUSH2_HITCH_LOG=$PWD/tmp/hitch/prof.log RUSH2_TEST_CAR=7 RUSH2_TEST_TRACK=0 python tools/rush1/shots.py tmp/hitch \
  "8:START,11:A,13.5:A,16:DR,...,26:A,28:DR,...,35.5:A,38:A:14" 52
```

`A` at 26 picks the track, `A` at 35.5 picks the car, and the race starts about 0.1 s later. `38:A:14` holds the gas
for 14 seconds.

## Reading

`python tools/hitch_profile.py LOG [--ms 20] [--game-ms 45] [--from S] [--to S] [--folded DIR]`

A hitch is a gap of more than `--ms` between two presents (what RTSS's frame time graph shows) or of more than
`--game-ms` between two display lists. The game runs at 30 fps, so a 33 ms display list gap is normal. For each hitch
the report lists the threads that used the most CPU in it, plus the game, gfx, present and workload threads. For each
thread it shows the dominant call path: the chain of functions that at least half of its samples went through, then
where that chain branches. Symbols come from the PDBs, and recompiled functions keep their names
(`race_setup_800A5ADC`). `--folded` writes folded stacks per hitch for a flame graph viewer such as speedscope.

A thread's CPU comes from `QueryThreadCycleTime`, so a thread that only wakes briefly reads close to 0 ms. A
`send_dl` that blocks shows up as a long `D` to `d` span with the gfx thread waiting inside RT64.

## Findings, 2026-10-14

Measured on Las Vegas, car 7, with RTSS running. "Per build" means the work is cached on disk keyed on the
executable, so it happens on the first launch of every new build (and on every user's first launch of a release).

| When | Cost | Thread | Code | Per |
|---|---|---|---|---|
| Boot, before the first frame | 1.1 s | game | `rush2_cheats_frame` -> `rush2::car2049::prepare_bars` -> `find_ranges` (test car runs for Accurate Car Stats) | build |
| First frame | 50 ms | gfx | `RT64Context::check_texture_pack_actions` -> `TextureCache::loadReplacementDirectories` (JSON parse, `waitForAllStreamThreads`) inside `send_dl` | launch |
| First frames | a few ms | present | RmlUi building font glyphs (`Rml::BuildGlyphMap`) in `draw_hook` | launch |
| Opening track select | 50 ms | game | `trackselect_init_draw_803AB294` -> `rush2_track49_select_init` -> `refresh_mods` -> `track_mod::menu_art` -> `convert_and_store` -> `track_mod::convert` | build |
| Race start, first frame | 45-51 ms `send_dl` | gfx | `State::fullSync` -> `TextureCache::waitForGPUUploads` (about half; the `RT64 Texture` thread creates D3D12 textures and waits for the copy); `rush2::upscale::Upscaler::textureDrawn` -> `decode_tmem` (about 8 ms); TMEM hashing | launch |
| Race start, next 3 frames | 16-20 ms `send_dl` each | gfx | same | launch |
| Race start | about 3 s CPU over 1 s | 16 `RT64 Shader` threads | `RasterShaderCache` compiling specialized shaders with DXC (idle priority, not persisted). They fight the gfx thread for the process heap lock (`RtlEnterCriticalSection` in `RtlAllocateHeap`) | launch |
| After any hitch | 4-5 frames at 27-34 ms | present | the variable refresh rate pacing in `WorkloadQueue::renderThreadLoop` presents one frame per game frame until it catches up (present thread waits in `threadLoop`) | follows the others |
| Anywhere | about 20 ms | present | RTSS's own hook (`RTSSHooks64!VideoCaptureEx` in `D3D12SwapChain::present`) | RTSS |

Browsing every track and car and driving 10 seconds of the race had no hitches once the build's caches existed.

## Fixed

Checked with the same run on the first launch of a new build (this build's cache entries deleted), 2026-10-14:

- Car bar ranges: `prepare_bars` works through the setups `plan_ranges` lists about 6 ms a menu frame (`run_ranges`);
  a car select reached before they're done finishes them (`find_ranges`). The first frame now comes at 1.0 s instead of
  2.4 s, and the stored ranges are byte for byte the same.
- Custom tracks: `rush2::track_mod::prepare_in_background` (polled from `rush2_cheats_frame`) converts the enabled mods'
  tracks into the disk cache on a background thread when the enabled mods change, so the track select only reads
  the cache. Opening the track select no longer hitches.
- Upscaler: `textureDrawn` copies TMEM into a job and the upscaler's decode thread (`decode_loop`) decodes it, so
  `decode_tmem` is off the gfx thread.

2026-10-19: every conversion now runs at launch in the background (docs/prewarm.md): the boot's car conversions, the
first race of each added track, the track select's mod track reads and the car select's save write are gone from the
game thread.

`--brief` prints one line per busy game or graphics thread per hitch, and `--sym-path DIR` reads a copy of the run's
exe and PDB (another session's build replaces build/'s, after which a log can't be symbolized).

`--sends MS` lists every `send_dl` of at least MS ms between `--from` and `--to` (how long RT64 held the gfx thread)
and their median, p90 and max, for comparing runs. `--timeline S` prints presents and game frames per S-second bucket,
`--blind MS` the times the sampler itself stalled (a thread it suspended was inside a long kernel call; its samples are
missing there, so a report of that stretch is incomplete), `--busy` each thread's running samples only.

`--profile N` (with `--from`/`--to`) reports a stretch as a whole instead of per hitch: each busy thread's running CPU
in ms per second, its N heaviest functions (inclusive), its self time and its innermost 7 frames. That is the steady
per-frame cost when the frame rate is low but no single frame is long. `--waits` counts every sample by wall time,
waits included, for the frame threads only (Gfx, RT64 Workload, RT64 Present, the game's), so it shows what the
thread that sets the pace is blocked on.

## Race start textures

The race start's first frames bring hundreds of new textures, and RT64 uploads each one (copies TMEM, decodes it on the
GPU) before the frame that draws it can go on. Measured 2026-10-21 (`tools/test_race.py`, clean data folder):

| Case | Race start `send_dl` |
|---|---|
| Las Vegas (track 0), no texture list | 34-38 ms one frame, 10-14 ms the next |
| Arcade Alcatraz, second run, no texture list | 30-46 ms for 5 frames |
| Arcade Alcatraz, second run, with its texture list | at most 11 ms (no hitch) |

Texture prewarming (`src/texture_prewarm.cpp`) is what fixes it: the textures a track's race start uploaded are kept
per track (`<config>/shader_cache/race_textures_<track>.bin`, recorded through `RT64::TextureUploadObserver`) and handed
to RT64 again at that track's car select (`RT64::prewarmTexture`, uploaded in batches of 24 behind the game's own),
so the race finds them in the texture cache. A recorded texture is kept only if it's still in RT64's cache 12 frames
after its upload (`sift`), which drops one-frame render-to-texture copies RT64 evicts at once. The file header carries
the `LoadTile` size and RT64's TMEM hash version, so a list from another RT64 version is ignored. Picking the same track
again without racing doesn't prewarm it a second time.

Tried and taken out (2026-10-21): making RT64's frame never wait for an upload on the GPU. Each batch had its own
command lists and fence (so a batch never waited for the one before), was published as soon as it was submitted and
signaled a semaphore the framebuffer worker's next submission waited on; TMEM textures were made ahead and evicted
decoded textures reused by size. It changed nothing measurable: without a texture list the gfx thread waited about as
long, on the framebuffer submission's fence instead, because the GPU itself is busy decoding the textures with the
frame. Racing frames were 6-9 ms `send_dl` with and without it. The upload wait on the CPU isn't the cost to cut.

The specialized shaders RT64 compiles are kept on disk (`rt64_shaders_<format>.bin` in the same folder,
`RasterShaderCache` in the RT64 patch) and all built at launch, so a race no longer compiles them on first use.

Only one running game writes that file. It holds an OS lock on `<file>.lock` for as long as it runs, and a second
copy of the game started alongside (two-instance online tests, tools/online_test.py) only reads it. Without the lock
both games appended at once: their buffered writes interleaved, and because two games in the same lockstep race compile
the same shaders in the same order, the mixed file still parsed. One record kept its sizes but carried a pixel shader
whose bytes restarted 4096 bytes in, so D3D12 failed to make its pipeline, and every later launch crashed in
`SetPipelineState(null)` when that shader drew (online Stunt arena, 2026-10-30). The loader now checks each DXIL record's
container and drops a damaged record and everything after it. `python tools/shader_cache_check.py <file>` reports damaged
and duplicate records, and `--extract N` writes record N's shaders out for `dxc -dumpbin`.

Still open: the pacing after a hitch, and a track's first race (no texture list yet).

## Frame rate cap: the render thread waits on the GPU every frame

Measured 2026-11-28 on The Heights NIGHT (`the_heights_night`, SF Rush PS1 mod's N64 night version), the user's
settings (3440x1440, MSAA 4x, AO Medium, Car Lights On, variable refresh at 174 Hz), 3 to 7 drones: 75 to 120 presents
a second, game frames a steady 30, no long frames. The user's other tracks lock at the refresh rate.

`hitch_profile.py LOG --from 15 --to 38 --profile 1 --waits`:

| Thread | Where its time goes |
|---|---|
| RT64 Workload (renders and hands each presented frame over) | about 53% blocked in `WaitForSingleObjectEx` straight under `WorkloadQueue::threadRenderFrame`: the `ext.workloadGraphicsWorker->wait()` after `execute()` (`lib/rt64/src/hle/rt64_workload_queue.cpp`, after `commandList->end()`). About 2.2 ms CPU a frame recording it (`GameFrame::matchScene`, `FramebufferRenderer::createGPUTiles` with `TextureMap::use`/`unreplace`, `recordFramebuffer`, `submitCarReflection`) |
| RT64 Present | waits for the workload thread (`threadPresent`, `advanceToNextWorkload`) |
| Gfx Thread | 30 display lists a second, about 15 ms each, mostly `State::fullSync` from `texrectFlipLLE`: `fullSyncFramebufferPairTiles` (TMEM hashing and `dumpTexture` of the read-back tiles) and waiting for the workload thread to render the framebuffer it reads back |

`RUSH2_GPU_LOG=1` (same run): GPU time per workload 3.3 to 3.7 ms, of which car lights 0.9 to 1.3 ms (every workload
at night) and ambient occlusion 0.5 to 0.9 ms.

So each presented frame was CPU record (about 2.2 ms), then the thread sat idle until the GPU finished that frame
(3.5 ms of GPU work plus queue latency, about 4.8 ms measured), and only then started the next one, also waiting for
the frame before to be shown (our variable refresh pacing): no overlap between the CPU and the GPU, 110 to 140 fps
while the GPU sat idle half the time (why it didn't look GPU-bound).

**Fixed (2026-11-28): pipelined frames** (`lib/rt64` `WorkloadQueue`, RT64 patch). At a variable refresh rate a game
frame's interpolated frames are recorded while the GPU still draws the one before:

- Two command lists, fences and query pools take turns (`spareCommandList` etc., swapped before each pipelined
  frame once the frame two before it is done). The idle thread has its own list and fence.
- `completionThreadLoop` waits on each frame's fence in order and runs what used to follow the wait (`finishFrame`:
  GPU timings, `RUSH2_GPU_LOG`, the texture cache unlock), then hands the frame to the present queue (`available`,
  the workload id for frame 0).
- The variable rate pacing lets a frame start once the frame two before it is shown (`shownLag`), and the queue
  drains at the end of each game frame (`waitForSubmittedFrames`), so nothing between game frames (target resizes,
  config changes, the workload ring's barrier) ever sees a frame in flight. The present queue's direct (not
  interpolated) paths wait for submitted frames after taking `workloadMutex`.
- CPU-written data a frame in flight may still read is double buffered: `BufferUploader::ringUploads` (the
  processors', workload tiles, velocity, extras and the framebuffer renderer's uploaders write each submit into the
  other of two upload buffers, recreated buffers kept until the next recreation) and the car reflection normals
  (`CarReflectionSlot::spareNormBuffer`, grown buffers kept in `retiredBuffers`).
- Dynamic textures (render targets and tile copies drawn as textures) never take a texture slot the frame before
  used for one (`FramebufferRenderer::getDestinationIndex` skips `prevDynamicIndices`), and a texture descriptor set
  replaced by a bigger one is kept until the next replacement. Before this, frame N rewrote slot X with its own
  target while frame N-1 still sampled slot X (found with a temporary watch on `vkUpdateDescriptorSets`: about 5 a
  second on the render thread, none after; the 3 left in 40 s are texture cache updates, a new or upscaled texture).
- GPU objects replaced or dropped while frames are in flight go in `RT64::RetireBin` (`render/rt64_retire_bin.h`)
  instead of being freed: render target textures (`RenderTarget::releaseTextures`, when a target grows), framebuffer
  storages (`RenderFramebufferManager::destroyAll*`) and the ambient occlusion and car light textures remade for a new
  size. Each pipelined frame flushes it once the frame two before is done; a flush frees what was retired before the
  previous flush. Without it, MSAA Off lost the device at race start (DXGI_ERROR_DEVICE_HUNG: DRED showed a draw in
  the pipelined list faulting on "Render Target Depth", freed and remade under it when the depth target grew to an
  interpolated color target's size). With MSAA every in-between frame draws the same multisampled target, so it
  didn't come up there.
- Shutdown: the completion thread stops only after the render thread has (`completionRunning`). It used to stop as
  soon as `threadsRunning` cleared, while the render thread could still submit a frame and wait on it: the game hung
  on quitting (gfx thread in `Application::end` joining the render thread, the render thread in `waitForCompletion`).
- Both refresh modes: at Display (a fixed rate, the Steam Deck's setting) a game frame's frames are drawn back to
  back, and a pipelined one checks whether the next game frame is already waiting as it starts (the serial path checks
  once it's drawn) and hands that to the present queue with the frame (`pipelinedSkip`).
- Every graphics API (D3D12, Vulkan, Metal: each fence is waited on by the completion thread alone, once per submit,
  which all three allow). `RUSH2_RT64_SERIAL=1` runs the old path. The game log says `[rt64] pipelined frames on|off`.
- Regression runs: `tools/test_race.py ... --close 20` quits the way a player does (the window's close, then Quit on
  the prompt) and reports `closed in` or `HANG ON EXIT` with every thread's stack. The old shutdown hung 2 of 3; the
  fixed one closed 6 of 6.

Measured, same build, The Heights NIGHT, 3440x1440, the user's settings: player view with 3 drones, 174 fps (the
display's cap, p99 gap about 6 ms) against about 140 serial; following a drone with 7 drones, 150 to 174 (about 155 in
the bunched race start, 165 to 173 after) against 75 to 120 serial. The game frame's end drain is what's left below
the cap in the heaviest stretch.

## Steam Deck: The Heights NIGHT

Measured 2026-11-29 on the user's Steam Deck (OLED, 90 Hz, Desktop Mode) with `tools/deck_profile.sh`: the user's
settings (2x draw distance, MSAA 2x, refresh rate Display, car lights on), 7 drones. Frames per second from the
`RUSH2_GPU_LOG` lines' timestamps (120 presented frames each).

| Build, refresh rate | fps |
|---|---|
| Serial, Display | about 60 |
| Serial, Variable | about 72 |
| Pipelined, Variable | about 85 |
| Pipelined at Display too, faster TLUT hashing (below), Display | about 90 (each 120 frames 1.33 to 1.36 s) |

GPU time a frame: 5.5 ms at night (car lights 2.2 to 2.5 ms of it, their composite 1.2 ms), about 4 ms by day. perf
over the race: the graphics thread was busy 66 to 70% of the time, and `TMEMHasher::hash` took 44% of it: version 5
hashes find the TLUT entries a palette texture uses by OR-ing each texel byte into a bitset, a dependency chain per
byte. `common/rt64_tmem_hasher.h` now marks the byte values seen in a 256-byte table and builds the same bitset
once at the end: identical hashes (2.4 million random TMEM and tile cases against the pinned version, every hash
version, on the PC and the Deck), 2.7x faster for CI8 and 1.4x for CI4 on the Deck, and the graphics thread's hashing
samples fell 54% in the same race while it drew 50% more frames.

### Cube map reflections and car lights

Car Sheen = CubeMap redraws the six faces of the nearest car's cube map every redraw (30 or 15 a second), and each face
drew every draw of the view: on the Deck a redraw cost 4.5 to 6.3 ms of GPU, and the render thread spent 42% of its
time in RADV recording the six copies of each draw. `FramebufferRenderer::cubeFaceMasks` now works out each draw's box in
the cube's space on the CPU (every vertex at both ends of its interpolation, `pos` and `pos - vel`, through the
interpolated world transform, as RSPProcessCS.hlsl places it, with a margin for the GPU's rounding) and leaves a draw
off the faces whose frustum (four sides and near plane) it lies wholly outside. A draw with a vertex whose screen XY the
game overrides keeps every face. The Heights NIGHT with 7 drones: 82% of draw faces skipped, about 3000 draws a redraw.
`RUSH2_GPU_LOG` prints `[cube]` lines with the share; `RUSH2_CUBE_CULL=0` draws everything, and `RUSH2_CUBE_CULL=invert`
draws only what would be skipped (a check: the car's reflection then shows nothing but the clear color, which it did
on a day track (`test_race.py 0`), where the culled run reflects the sky).

Deck, same race and settings (frames per second each second of the race, worst to best, mean):

| Car Sheen | Before | Culled |
|---|---|---|
| Cube Map, 30 a second | 25 to 59 | 33 to 90 (mean 64) |
| Cube Map, 15 a second | | 49 to 90 (mean 69) |
| Original | 77 to 90 | 66 to 90 (mean 86) |

A redraw now costs 1.0 to 1.5 ms of GPU (was 4.5 to 6.3), RADV is out of the render thread's top symbols, and
`cubeFaceMasks` takes about 2% of the graphics and render threads' samples. The frame's GPU time is 7.2 ms mean (8.8
worst), under the 11.1 ms of 90 Hz; the graphics thread (TLUT hashing still its largest part) and the render thread
are what's left in the bunched stretches.

Car lights copied the whole color target for the composite and composited one box round every lamp on screen (cars
spread across the screen made it most of the screen). The copy and the composite now run over each lamp's light and
glow boxes grown by 4 pixels (how far the composite reads light past them) and merged where they overlap. The copy is
CarLightCompositePS.hlsl built with `SCENE_COPY` (`ShaderLibrary::carSceneCopy`, per sample with multisampling: D3D12
can't copy part of a multisampled texture). Pixels left out had no light and no glow, which the composite leaves as
they are, so the picture is the same. On the Deck it saves next to nothing (copy 0.38 ms, composite 1.13 to 1.25 ms
either way): at 1280x800 the player's own headlight pool and the drones' lamps cover most of the screen. The lamps'
light pass (about 2 ms there) is the larger part of the car lights' 3.5 ms.

Windows comparisons need a quiet machine: other projects' live tests (a game running in the background) cost a
pipelined Heights NIGHT run half its frame rate once; runs interleaved under the same load (pipelined 151 to 173 fps,
serial 110 to 150) were consistent.
