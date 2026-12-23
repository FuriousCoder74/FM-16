# LOW VISIBILITY implementation and verification

## Native execution

The release target is the normal 32 MiB FuryFS1 disk at `build/LOWVIS.f32`. On Apple Silicon using Python 3.13 and Apple Clang 21.0.0, the disk SHA-256 was `92a444e879f7ea94d83e57d12f755f773f8d38f14e724fc38375cda1a30217ce`. A clean conversion and build in a new intermediate directory matched byte for byte. The stock loader accepted the 50,176-byte BOOT.EXE. Guest PRAM occupies 43,966 bytes. Static near DRAM ends at offset 25,724.

- [build.py](build.py) compiles freestanding C for the FuryCC ABI. It uses the repository Gemini backend, Reef's optimized IR lowering and assembly helpers, FuryASM, boot.pack_segments, disk.build and disk.catalog. The first catalog pass supplies the actual LBAs. The final pass verifies placement. The builder emits code, symbol addresses, binary assets and a manifest of sector starts, lengths and SHA-256 hashes under `build/lowvis/`. Keep the repo's `sdk/prism3d`, `demos/prism3d` and `demos/reef` sources with the project.
- [game.c](game.c) runs the simulation on Core 0. The sound sample counter advances the game one step per 735 samples, or 30 Hz. Input is polled per rendered frame. The player moves in fixed point with 16 world units per cell, 16 subunits per world unit and binary turns. A half-metre is one world unit. A shot advances at most one cell per step. Enemy patrols use grid line of sight, cooldowns and bounded reinforcements. Physical feeds disappear on a valid shot. Restoring a saved sector reconstructs completed feeds.
- [render.h](render.h), [models.py](models.py) and [display.asm](display.asm) implement the cockpit. Core 0 sends the hidden page through the pipe, keeps the world stable and updates sound. Core 1 transforms instances, sorts by depth and projects local relief triangles with Prism3D. It appends clipped triangle commands and the viewport COMBINE, then returns the page token. Core 0 appends instruments, uploads the list via DMA0, waits for Prism and presents at blank. One shared command workspace has a single writer at a time. The library's first 16 KiB of DRAM is reserved. The model command cutoff at 8,800 bytes leaves room for the longest logs and HUD.
- VRAM bank 0 holds the list. Banks 1 and 2 alternate 320×200 Indexed8 pages. Banks 3–6 hold a sky/ground gradient, 4×4 Bayer field, type atlas and scrolling ridgelines with radar art. The guest draws all landmarks, vehicles, ground flecks and overlays. Encoded pixels use four bits each for distance and material. The 65,536-byte LUT rounds the interpolation toward gray 10 using the low four source bits as the threshold. COMBINE reads exactly 320×150 pixels. The 50-row instrument strip is painted afterward. The glyphs adapt the existing Prism3D bitmap alphabet with extra punctuation.
- All R01–R24 WAVs in [raw_audio](raw_audio/) are present. SDK furyaudio converts to signed mono 11,025 Hz PCM using its antialiasing resampler. Clover RATE 2048 restores the recorded timing. The largest clip occupies 41,873 bytes. Voice 0 runs the engine, 1 the static, 2 the filtered speech and 3 the effects. A single disk-to-ARAM transfer through DMA2 precedes each note. Calls are separated by at least six simulated seconds, longer than the longest clip. Receiver gain and static follow range and obstacles. The triangle LFO starts near minimum and its depth attenuates the playing PCM without restarting syllables. Absent WAVs produce a zero LBA, a build warning and a text-only cue. The build never creates substitute speech.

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

The [native pilot](pilot.cpp) mounts a private memory copy, boots the real ROM and schedules input. Its navigation reads guest coordinates, targets and grid cells. Gameplay, damage, audio and pixels all originate inside the emulator. Tests exercised the slice before campaign expansion. Final runs covered both routes starting from a new game and continuing the saved fork. All 15 records were recovered. Command extracted at 76% hull, Severance at 64%. The pilot saw no CPU faults, DMA errors, VIDEO_ERR or SOUND_ERR.

| Sector | New front pages | Active 60 Hz refreshes | New frames/s |
| --- | ---: | ---: | ---: |
| The Flats | 380 | 770 | 29.61 |
| Dead Industry | 401 | 843 | 28.54 |
| The Graveyard | 588 | 1,205 | 29.28 |
| Blackwater | 685 | 1,577 | 26.06 |
| The Listening Post | 586 | 1,223 | 28.75 |
| Whiteout | 669 | 1,627 | 24.67 |
| The Citadel | 501 | 1,232 | 24.40 |
| The Last Signal, both branches | 947 | 2,374 | 23.93 |
| **Total** | **4,757** | **10,851** | **26.30** |

The pilot samples FRONT_H at 400,000-master-tick intervals during play. The sample spans 4,340,400,000 virtual ticks. The longest observed interval was nine refreshes, about 150 ms. These are virtual machine timings. The scripted pilot takes direct paths and closes most panels immediately.

- Combat testing destroyed a patrol with two shots and checked all five animation phases, the noise envelope and cleanup. Service testing checked HUD mouse exclusion, map pause, repeating PCM, damage, repair, save before and after repair, read-only failure, fallback after corrupting the newest record in memory, death and retry. The earlier save restored 76% hull and A01.
- [checks.py](checks.py) validates disk allocation and hashes, ID coverage, missing-file handling, invalid sectors, reachability, dither and LUT convergence. The repository's diagnostic, cross_compilers, prism3d_native and prism3d_library tests passed. The CLI and pilot title PPM matched exactly at 100 million ticks.
- `build/lowvis/` contains campaign.txt, combat.txt, services.txt and campaign.events. The captures directory contains lossless PNGs, frame hashes and gameplay.wav. After a full test, optional `bash demos/low_visibility/movie.sh` uses FFmpeg to package the first sector's stock RGB565 scanout and stereo audio as `build/lowvis/captures/LOWVIS.mp4`. The movie pilot holds each archive open six additional seconds. Run `bash demos/low_visibility/movie.sh combat` to replay combat.events and capture the ten-second Combat.mp4 with the explosion at about 7.6 seconds.

## Remaining limits

The maps are much shorter than the proposed 5–12 minutes per sector. The renderer uses camera-facing low-relief triangles and per-instance fog. The near plane clamps rather than splitting every intersecting face. Overlap, popping and missing details are possible in dense or very close views. Elevation is localized to the graveyard ridge. Water is impassable except at the crossing. The fixed view uses Prism3D's 128-pixel focal length.

Sensors use a simple range display. Fort reinforcements use a finite reserved patrol. There is no upgrade economy, exploration history, remapping, adjustable field of view or separate score. Receiver scheduling uses one strongest-source clock. Blocking disk transfers and command submission can delay input. Automated runs used the stock core on macOS. A human playthrough in the AppKit frontend, physical mouse feel and a listening pass over every line remain unverified.
