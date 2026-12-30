# LOW VISIBILITY implementation and verification

## Native execution

The release target is the normal 32 MiB FuryFS1 disk at `build/LOWVIS.f32`. On Apple Silicon using Python 3.13 and Apple Clang 21.0.0, the disk SHA-256 was `6ecc9e4acce003cf79cf297cbc1d399c53f82421d60cfdf6c0340ec53e17e1ba`. FuryOS 2.1 loaded the 319,488-byte v2 BOOT.EXE. Guest PRAM occupies 67,134 bytes across two segments (54,158 bytes of program and effects plus 12,976 bytes of solid meshes). Static near DRAM ends at offset 32,046.

- [build.py](build.py) compiles freestanding C for the FuryCC ABI. It uses the repository Gemini backend, Reef's optimized IR lowering and assembly helpers, FuryASM, boot.pack_segments, disk.build and disk.catalog. The builder compiles with provisional sector addresses and repeats until the final disk catalog agrees. The builder emits code, symbol addresses, binary assets and a manifest of sector starts, lengths and SHA-256 hashes under `build/lowvis/`. Keep the repo's `sdk/prism3d`, `demos/prism3d` and `demos/reef` sources with the project.
- [game.c](game.c) runs the simulation on Core 0. The sound sample counter advances the game one step per 735 samples, or 30 Hz. Input is polled per rendered frame. The player moves in fixed point with 16 world units per cell, 16 subunits per world unit and binary turns. A half-metre is one world unit. A shot advances at most one cell per step. Enemy patrols use grid line of sight, cooldowns and bounded reinforcements. Physical feeds disappear on a valid shot. Restoring a saved sector reconstructs completed feeds.
- VRAM bank 0 holds two command lists at offsets 0 and 20,480. Banks 1 and 2 alternate 320×200 Indexed8 pages. Bank 3 holds two precipitation textures. The loader preloads both list prefixes, the 4×4 Bayer field in bank 4, the type atlas in bank 5 and the LUT. Each sector streams its own wrapping panorama and scope into bank 6. The guest draws local landmarks, vehicles, ground flecks and overlays. Encoded pixels use four bits each for distance and material. The 65,536-byte LUT rounds the interpolation toward gray 10 using the low four source bits as the threshold. COMBINE reads exactly 320×150 pixels. The 50-row instrument strip is painted afterward. The glyphs adapt the existing Prism3D bitmap alphabet with extra punctuation.
- All R01–R24 WAVs in [raw_audio](raw_audio/) are present. SDK furyaudio converts to signed mono 11,025 Hz PCM using its antialiasing resampler. Clover RATE 2048 restores the recorded timing. The largest clip occupies 41,873 bytes. Voice 0 runs the engine, 1 the wind, precipitation and receiver noise, 2 the filtered speech and 3 the effects. A single disk-to-ARAM transfer through DMA2 precedes each note. Calls are separated by at least six simulated seconds, longer than the longest clip. Receiver gain and static follow range and obstacles. The triangle LFO starts near minimum and its depth attenuates the playing PCM without restarting syllables. Absent WAVs produce a zero LBA, a build warning and a text-only cue. The build never creates substitute speech.

## Cockpit audio

Clover synthesizes the engine with a pulse and a detuned triangle, with slow pitch modulation. Voice 1 varies noise bandwidth, pan and gain with gusts, rain, speed and reception. A faint sine adds the snow whistle. Voice 3 sends a 1,150 Hz sweep and an 880 Hz return after 8–38 simulation ticks, subject to combat priority. These sounds require no new disk reads or sample RAM.

Run `sh demos/low_visibility/test.sh audio` to isolate the effects bus and record idle, acceleration, map silence and both weather sectors. The instruments test records the sweep and checks return pitch and pan. The combat test triggers a sweep during a blast. A full test also exports `build/lowvis/cockpit.wav` in idle, acceleration, sweep, rain and snow order at native levels with short fades between clips.

Run `sh demos/low_visibility/test.sh printer` to recover the first two field records. The first prints at about 30 characters per second. Each printable character triggers a six-millisecond filtered noise burst on voice 3 at the effects volume. The pilot counts the bursts in the emulator output, checks that simulation time stays paused and exercises Space and archive navigation.

## Dual-core rendering

1. Core 0 polls input and steps the simulation while Prism renders the previously submitted page. Sector loads wait for any outstanding skyline reads before streaming into bank 6. The loader caches X, Z and elevation for up to 90 sites in 540 bytes of near DRAM. Gates, feeds, mines and radar still reflect live gameplay.
2. Core 0 freezes the world and sends a page token. Core 1 builds the [scene](render.h) in DRAM offsets 2,048–13,279. At the same time Core 0 handles sound and builds instruments and panels in offsets 13,280–20,479. Separate cursors at 32 and 96 keep the two writers independent. A space advances the text cursor without a transparent glyph blit.
3. With no action or live simulation step, tokens 3 and 4 ask Core 1 to reuse the scene for page 1 or 2. It walks the command lengths and changes only the destination bank. Core 0 still refreshes the HUD and mouse sights. Core 1 replies with the page number before the next simulation update.
4. [display.asm](display.asm) waits on event 4096 for Prism completion, rechecking GPU status because scanline events share the bit. It arms a blank-synchronized flip. Once Core 1 replies, DMA0 packs the scene and HUD after the target page’s 400-byte permanent prefix. The GPU starts only after the old front page becomes available. The pipeline can have one submitted frame ahead of the visible image.

Each 20-command prefix paints the gradient above and below the panorama. The opaque skyline supplies rows 33–80. This eliminates the full-screen background copy and avoids painting 15,360 pixels twice. The two prefixes together replace a 48,000-byte image. [checks.py](checks.py) reconstructs the rows from both on-disk lists and compares them against the original gradient.

### Citadel benchmark

Run `sh demos/low_visibility/test.sh bench`. The pilot loads a disposable checkpoint, drives to (200, 139), holds still for 120 refreshes and turns left for 120. The latest run advanced 60 simulation steps in the turn and ended at yaw −30,720. Counts below come from the stock emulator on macOS.

| Two-second sample | Page flips | Changed scanouts | Core 0 retired | Core 1 retired |
| --- | ---: | ---: | ---: | ---: |
| Parked, original solid renderer | 40 | 1 | 3,813,869 | 2,882,958 |
| Parked, pipelined | 80 | 1 | 845,339 | 4,249,130 |
| Parked, new scenery | 79 | 1 | 842,483 | 4,548,585 |
| Parked, cockpit audio | 81 | 1 | 886,999 | 4,474,138 |
| Parked, enlarged scene list | 82 | 1 | 910,537 | 4,508,190 |
| Turning, original solid renderer | 45 | 46 | 4,348,334 | 2,644,877 |
| Turning, pipelined | 92 | 59 | 1,107,177 | 3,450,574 |
| Turning, new scenery | 91 | 61 | 1,105,680 | 4,029,401 |
| Turning, cockpit audio | 93 | 60 | 1,160,549 | 3,954,878 |
| Turning, enlarged scene list | 91 | 59 | 1,157,108 | 3,916,993 |

A flip is a change in FRONT_H. A changed scanout is a difference between consecutive RGB565 frames, including overlays. These counts can differ even for a stationary camera. The 30 Hz simulation can supply the same pose to multiple pages. The original turn produced 23 changed images per second. Both later versions are close to the simulation rate of 30 Hz. The new ground detail changes static captures. The wall test checks continuity across four views.

Sampling the earlier program counters every 5,000 master ticks near the test wall found Core 0 in the GPU polling loop for about 39% of samples. The new wait sleeps until an event. The extra scene reuse pass reduced Core 1’s turning cost from 5,096,561 instructions to 3,450,574 at the same 92 flips. Retired counts show the work executed by each core.

## Weather and instruments

The packer assembles the mesh table at offset zero in a standalone PRAM section and loads it at 0x10000. Core 1 reads mesh pointers, vertices, face planes and clip indices through LPM using bank 1. Camera-facing shells and explosion effects remain in bank 0. The packed image omits the unused space between segments.

The cockpit draws keyed windows of a 256×128 rain texture in Blackwater and a snow texture of the same size in Whiteout. Origin offsets follow yaw and the simulation clock. The builder trims each 32×16 cell down to its visible pixels. A 664-byte table in near DRAM stores 34 rain patches and 49 snow patches. At runtime the HUD clips each patch against the viewport, repeats it at the tile pitch and overlays faster foreground drops or flakes. The disk check rebuilds both textures from the stored rectangles to catch lost pixels. Weather draws after fog and before the sight and subtitles. A sweep adds a rotating scope line, a cooldown indicator and a range estimate for the closest active patrol in the forward cone with clear line of sight. It uses the same terrain test as enemy fire. Hits from shells light the corresponding screen edge. Mines have no directional indicator.

Run `sh demos/low_visibility/test.sh instruments` to test acquisition, expiration and precipitation movement, then capture the truss in The Listening Post. The checkpoint fixtures use private in-memory disks. [checks.py](checks.py) compares the packaged weather and mesh segments against the generated bytes.

## Solid geometry

[solids.py](solids.py) builds indexed meshes for walls, gates, buildings, rocks, hills, water, caches, wrecks, vehicles, truss towers, power feeds, mines, dishes and conifers. [solid.asm](solid.asm) adds local offsets before applying the fixed-point camera rotation. Adjacent wall cells share the same endpoints at ±8 world units. The renderer skips sides facing a neighboring wall or closed barrier. Opening the barrier exposes the jambs. The patrol hull travels east or west and the barrel switches from the travel direction to a firing bearing before the shot.

Core 1 culls faces against their world planes, caches projected points in the unused Prism3D sort area and sends filled triangles to Prism. Meshes crossing the near plane use the SDK polygon clipper. The wall test boots a disposable Citadel checkpoint, checks three rows of Bayer-pattern continuity on either side of the gate and captures the approach at four angles. Run `sh demos/low_visibility/test.sh walls` to reproduce.

### Close approaches and dense views

The scene is drawn far to near. When its old 6,752-byte command area filled, nearby surfaces could disappear first. The new area holds 11,232 bytes and the HUD keeps its own 7,200 bytes. The camera stays seven units clear of adjacent blocked faces and eases around corners. The sight brackets use the same viewpoint as the models. Physics, shots, radar and saves retain the tank position.

Run `sh demos/low_visibility/test.sh dense` for a full turn against the field relay in The Last Signal. The tank reaches Z 111 while the camera stops at Z 105. The test samples the rendered facade and checks the scene cursor throughout the turn. Peak usage was 7,396 bytes. The separate `sh demos/low_visibility/test.sh finale` run finished both branches from a sector 8 checkpoint, peaking at 7,564 bytes.

## Tank destruction and radio treatment

On the killing hit, the patrol stops firing and its last coordinates anchor five original triangle models. Each lasts four 30 Hz simulation steps. The flash, expanding fireball, debris and two smoke shapes use the same depth sort and fog as nearby scenery. Pausing freezes the animation. The sector loader clears pending effects.

Clover voice 3 gives the blast priority for 14 ticks. A fast noise attack decays over 10,290 samples while the cutoff falls. The normal effects settings return on the next trigger. The blast respects the effects and master levels. In the combat replay the 100 ms window starting at 7.6 seconds measured −19.7 dBFS RMS, compared with −28.3 dBFS at 6.8 seconds during the first shot. Both measurements include the rest of the native stereo mix.

Only voice 2 applies the new radio overdrive. DRIVE 24 adds 24/16 to unity before clipping. At note-on, a weak signal below 130 selects CRUSH 0x0205, dropping five low bits and holding for three samples. Otherwise CRUSH 0x0104 drops four bits and holds for two samples. Neither changes playback speed. The original WAVs and converted PCM stay dry.

## Sector and checkpoint formats

[sectors.py](sectors.py) authors eight fixed 24×24 maps. The sector compiler rejects overlapping objects and invalid records and walks each map with barriers closed and open. S0.SEC through S7.SEC are 2,048 bytes each. The guest checks each record against the executable's CRC before use.

| Byte offset | LV1 contents |
| --- | --- |
| 0 | ASCII LV1, then byte counts for goals, radio sources, enemies and objects, then zero-based sector ID |
| 8 | NUL-terminated display name |
| 32 | Up to 12 ordered 24-byte goals. X, Z, action, terminated label |
| 320 | Up to eight four-byte radio records. X, Z, recording ID, padding |
| 352 | Up to six four-byte spawns. X, Z, padding |
| 512 | Row-major tile bytes, empty 0, otherwise model index + 1 |
| 1088 | Sparse display instances, three bytes each for X, Z and model |

Actions 1–15 unlock the corresponding written archive. Action 16 requires a shell, 17 restores an endpoint, 18 and 19 open the authorization prompts, and 20 disconnects the network. Barriers use ordered progression and a power flag. A15 branches to two explicit subsequences. Entry is (12,2), exit (12,21), north is increasing Z. The authoring previews in `build/lowvis/S0.png` through `S7.png` use white for insertion, cyan for archives, green for service, purple for feeds and gold for gates.

FuryOS INT 3 alternates SAVE0.DAT and SAVE1.DAT. Each has 512 bytes allocated. The first 32 little-endian words hold the record. Words 0–7 contain signature/version 0x4C31, generation, sector, progress, hull, ammunition, log count and ending bits. Words 8–13 store enemy health. Words 14–15 hold power and reinforcement flags. Word 31 checks words 0–30 with CRC-16/CCITT, high byte of each word first. Readback precedes committing the new generation. The most recent valid generation wins. Patrol positions and transient projectiles reset at the entry bay. After authorization, saves protect the pre-choice checkpoint. Extraction updates ending bits while preserving that checkpoint.

## Measured results

The [native pilot](pilot.cpp) mounts a private memory copy, boots the real ROM and schedules input. Its navigation reads guest coordinates, targets and grid cells. Gameplay, damage, audio and pixels all originate inside the emulator. Tests exercised the slice before campaign expansion. Final runs covered both routes starting from a new game and continuing the saved fork. All 15 records were recovered. Command extracted at 88% hull, Severance at 64%. The pilot saw no CPU faults, DMA errors, VIDEO_ERR or SOUND_ERR.

| Sector | New front pages | Active 60 Hz refreshes | Flips/s |
| --- | ---: | ---: | ---: |
| The Flats | 657 | 770 | 51.19 |
| Dead Industry | 702 | 867 | 48.58 |
| The Graveyard | 953 | 1,215 | 47.06 |
| Blackwater | 1,157 | 1,580 | 43.94 |
| The Listening Post | 1,006 | 1,339 | 45.08 |
| Whiteout | 1,301 | 1,953 | 39.97 |
| The Citadel | 799 | 1,240 | 38.66 |
| The Last Signal, both branches | 1,461 | 2,387 | 36.72 |
| **Total** | **8,036** | **11,351** | **42.48** |

The pilot samples FRONT_H every 400,000 master ticks during play. Before the new landmarks, ground detail and weather, the two-core renderer averaged 46.99 flips/s. With full-screen precipitation the campaign averaged 38.67. Trimming the transparent regions increased Blackwater from 29.51 to 43.94 and Whiteout from 29.54 to 39.97. The rain capture matched pixel for pixel. The matching snow frame appeared two refreshes earlier. Campaign navigation responds to the guest, so exact routes and damage can differ. The longest measured gap was seven refreshes (about 117 ms). The fixed-input Citadel benchmark above measures visible change separately. All figures use virtual machine time.

- Combat testing destroyed a patrol with two shots and checked all five animation phases, the noise envelope and cleanup. Service testing checked HUD mouse exclusion, map pause, repeating PCM, damage, repair, save before and after repair, read-only failure, fallback after corrupting the newest record in memory, death and retry. The earlier save restored 76% hull and A01.
- [checks.py](checks.py) validates disk allocation and hashes, ID coverage, missing-file handling, invalid sectors, reachability, dither and LUT convergence. The repository's diagnostic, cross_compilers, prism3d_native and prism3d_library tests passed. The CLI and pilot title PPM matched exactly at 100 million ticks.
- `build/lowvis/` contains campaign.txt, bench.txt, walls.txt, instruments.txt, combat.txt, services.txt and campaign.events. The captures directory contains lossless PNGs, frame hashes and gameplay.wav. After a full test, optional `bash demos/low_visibility/movie.sh` uses FFmpeg to package the first sector's stock RGB565 scanout and stereo audio as `build/lowvis/captures/LOWVIS.mp4`. The movie pilot holds each archive open six additional seconds. Run `bash demos/low_visibility/movie.sh combat` to replay combat.events and capture the ten-second Combat.mp4 with the explosion at about 7.6 seconds.

## Remaining limits

The maps are much shorter than the proposed 5–12 minutes per sector. Shells and blasts still use camera-facing triangles. Fog and painter ordering operate per instance. The near plane cuts geometry within about four world units of the eye. Intersecting meshes can still draw out of order, and mobile objects can cross the near plane. Elevation is localized to the graveyard ridge. Water is impassable except at the crossing. The fixed view uses Prism3D's 128-pixel focal length.

The map keeps 32 recent positions and shows active patrols during a sweep. Sector entry and retry reset this trail. Fort reinforcements use a finite reserved patrol. There is no upgrade economy, persistent exploration history, remapping, adjustable field of view or separate score. Receiver scheduling uses one strongest-source clock. Blocking disk transfers and command submission can delay input. Automated runs used the stock core on macOS. A human playthrough in the AppKit frontend, physical mouse feel and a listening pass over every line remain unverified.
