# Reef release notes

## Native execution

The game runs on the stock revision 1 machine through FuryOS 0.1. The release is a 33,554,432-byte FuryFS1 volume containing 11 files with 3,811,840 file bytes and 29,698,048 free resource bytes. No expansion card is used. The optional intermediate stages are omitted. This build follows the five essential chapters.

The 57,856-byte BOOT.EXE uses 113 sectors including its header. The loader installs 55,152 PRAM bytes, 2,158 initialized DRAM bytes and 10,474 zero-filled DRAM bytes. Static near data ends at offset 13,656. The UI map starts at 16,384, uses 16,000 bytes and leaves the upper half of near DRAM for the two guarded FuryCC frames. CPU stacks start at 13FC00 and 13F000 hex. A separate 64 KiB at 110000 hex receives readback data. These are allocations, not measurements of peak stack depth.

- Core 0 owns input, menus, movement, progression, file services, video and damage commits. Each frame it publishes a token over the pipe, wipes the inactive HUD and prepares the camera concurrently with Core 1. It waits for the reply before reading simulation outputs. Level loads run only between acknowledged frames.
- Core 1 handles hunter steering and telegraphs, projectile substeps, armed buoy contacts, the windsurfer, reflection offsets and Clover playback requests. The worker sleeps on receive between frames. The engine never queues a second request while one is outstanding.
- DMA 0 clears the near HUD. FuryOS owns DMA 1 for file sessions. Channel 2 streams verified disk extents and uploads video tables through INT 4. Channel 3 reads back streamed banks for checksums. Nothing writes FAT metadata directly.
- Prism mode 4 displays 640 × 400 indexed8. VRAM bank 0 holds double-buffered sprite/map descriptors and HUD maps, command lists, the hand-lettered font, cargo icons, title matrices and raster tables. Banks 1–8 hold two 256,000-byte pages. Banks 9–11 hold the sprite set and mirrored strips. Banks 12–14 hold the 16-pixel terrain map and atlas. Bank 15 holds four phases of wake foam, the anchor, the reel marker and shared dial tiles. The second map uses 8-pixel UI tiles. Each map has 4-byte entries. A 380-slot sprite allowance covers descriptor charges and maximum overlapping art fetches in 64-line bands.
- The title uses line-selected affine translations for glints. During play two framebuffer pages independently repair old reflection rectangles. Up to four mirrored images use five horizontally displaced COMBINE strips each, a maximum of 5,120 pixels. A 65,536-byte level LUT blends water classes. Opaque terrain hides the effect. The overlay supplies the physical aiming reticle and rotating disk indicator.
- Each ARAM bank includes 9,496 score bytes, followed by voice data ending by byte 97,433. The lead chorus uses bytes 114,688–122,879. Three sequenced voices play lead, bass and percussion. The fourth handles speech and effects. The lead patch uses a detuned harmonic, LFO and chorus. Bass uses a filter envelope. The 7,350 Hz clips trade bandwidth for full resident phrases.

## Visual checks

The disk tests reconstruct the title glint map and check all seven possible horizontal displacements against the foreground mask. The [title capture](../../docs/reef/title.png) shows the protected scenery. The [first sailing frame](../../docs/reef/wake.png) and [second frame](../../docs/reef/foam.png) sample both arms of the wake. The [offshore frame](../../docs/reef/sail.png) shows the anchor after the pier leaves view. The [first cast](../../docs/reef/cast.png) and [first hit](../../docs/reef/dial.png) show the two targets moving. Tests decode each of the 24 layouts and compare all 64 marker positions to the hit window. A successful tap shifts the centers by 12, 16 or 20 ticks on a 64-tick circle. Misses leave the targets in place. The [edge replay](reel.events) misses once and then lands four quarter-meter hits alternating between opposite arcs, including one at tick 63. The catch opens the hold at 226,400,000 master ticks.

## Pursuit

Each level stores four safe exits per 64-pixel cell in header words 740–989. The builder checks that all routed cells are connected. An unobstructed hunter steers directly. When land blocks its approach, Core 1 searches backward from the boat using breadth-first search, expanding up to 12 cells per simulation step. The search queue and successor table occupy 4,000 bytes of near DRAM. The hunter follows the route until it can attack or the target moves far enough to require a new search. Checkpoint loads discard the temporary route.

The [detour replay](../../docs/reef/detour.png) starts a shark and a stationary boat on opposite sides of the island at (944, 240). The pilot checks position continuity, island clearance and a single point of damage. The [dive](../../docs/reef/dive.png) lasted 150 display intervals in this run. The shark resurfaced at (880, 465). Dive time is randomized from 105 to 155 simulation steps, with a short retry if no safe surfacing point is available. Each new approach favors a bearing at least 90 degrees away from the previous charge.

## On-disk layout and recovery

The disk builder verifies the FAT and directory positions against the exact bytes streamed by the guest. COMMON.PAK is a 64 KiB VRAM bank. TITLE.PAK and L1.PAK through L5.PAK start with 1,024 little-endian words. Palette entries occupy 0–255. Dimensions, counts, boss health and price factors begin at 256. Words 270–272 contain RF magic, version 1 and stage ID. Island envelopes start at 280, schools at 400, score pointers at 480, PCM start/end pairs at 500, cursor at 600 and paired bank checksums at 700. Word 1023 is the header CRC. After the header come two ARAM banks. The title follows with four image banks. Each level follows with one LUT, three sprite and four terrain banks. The runtime verifies the header and both sums per 64 KiB bank. It does not check COMMON.PAK at runtime.

Each checkpoint occupies 768 bytes of a preallocated 2,048-byte file. The six header words contain a commit marker, schema, generation, length, CRC and duplicated generation. The CRC uses polynomial 1021 hex with initial FFFF over words 5–383, high bit first. The game writes the inactive slot uncommitted, reads it back, commits the marker and verifies the result. Continue chooses the newest valid generation. The separate score table is CRC protected but single-copy. Checkpoints preserve deployed mines, schools, hunter, timer, cargo records, upgrades and RNG. Ambient effects and shots reset. The previous generation remains available after an interrupted write. A changed medium requires remount and reboot. The filesystem itself has no journal.

## Scope and limitations

The campaign uses fixed authored maps, shared modular structures and stage-specific landmark art. The native generator and dispatcher target exactly five stages. The sea uses projected elliptical shoreline collision and approximate distance checks. A hunter that has pursued for more than 720 simulation steps without reaching attack range dives and tries another approach. The wake, gulls, attacks and weather use compact animations. The player, a neighboring boat, the windsurfer and hunters have moving reflections. Each jumping fish carries its compressed reflection in the same sprite. The two title sailboats have painted ripple reflections. Buildings and palms have static shading. There is no attract sequence, player initials entry, full weather simulation, moving palm canopy or separate cinematic ending. Most late-stage difficulty comes from shorter windows and phased attack patterns. The same cargo species icon repeats over occupied cells. Scores and upgrades have finite caps. Speech selection is contextual and a new vocal can interrupt a previous one.

Tests do not exhaust every input combination, machine reset during a physical sector write, physical media removal or every possible boss route. The Mac smoke test uses the repository frontend with an isolated test entry point to mount the disk read-only and send a key. Long replays use the headless machine. Frame samples are quantized to display intervals and do not measure physical monitor latency.

## Recorded results

The final disk SHA-256 is `37acb650d795054dc834a06ace573bdfd639e9f675aaf90353dc1a19ada39f24`. A second build regenerated all assets and matched the disk byte for byte. FuryDisk and SHA-256 verification passed. The distributed save files and score table contain only zero bytes.

The automated pilot booted at reset and finished all five stages with an unmodified boat and unlimited baseline harpoon. It scored 7,625 points and returned through credits to the main menu at 10,349,200,000 master ticks. The emulator retired 1,110,279,095 instructions on Core 0 and 69,870,459 on Core 1. The worker completed 24,535 active simulation steps. The pilot detected no CPU faults, channel errors, VIDEO_ERR, GPU failure or SOUND_ERR. The first level took approximately 1.68 seconds between New Game input and entering the intro, before checkpoint write. A load includes DMA readback and verification.

| Sailing samples | P50 | P95 | Worst | Over one display interval |
|---:|---:|---:|---:|---:|
| 24,359 | 400,000 ticks | 400,000 ticks | 800,000 ticks | 41 |

The 24 MHz machine displays 60 frames per second. A late update holds the previous frame for another interval, so some busy scenes slow down. This sample counts sailing and combat updates only. It omits modal screens, fishing, transitions and file I/O. Moving sprite budget checks and descriptor packing into FuryASM improved P95 from two intervals to one.

A level-four save fixture starts the hunt with the first bearing inside the lighthouse and the next outside the map. The serpent chose safe water and appeared on the HUD. The separate loss run sank the boat and returned through Continue to the intact first checkpoint. Additional native tests sold a rotated snapper, bought ammunition, verified 35 sales and 24 persistent buoys on a capacity fixture, deployed a buoy and took one hull unit of damage, saved its state, restored the latest generation, recovered the previous generation after corruption and rejected a damaged level bank. The stereo harbor replay measured signed 16-bit samples from −9,953 to 9,202 on the captured gameplay segment. The static map check reached all nine docks and 75 schools, covered 16 species and checked four rotations per shape. The navigation check uses a conservative eight-pixel grid.

The recorded input files are relative to reset. Use writable emulated media for campaign and loss replays. For example, run from the repository root with a fresh save-copy destination.

```sh
build/fm16 build/furyos.bin 10349200000 --require pram --disk build/Reef.f32 --replay demos/reef/campaign.events --save-copy build/reef/campaign-copy.f32
build/fm16 build/furyos.bin 2483200000 --require pram --disk build/Reef.f32 --replay demos/reef/sink.events --save-copy build/reef/loss-copy.f32
build/fm16 build/furyos.bin 114000000 --require pram --disk build/Reef.f32 --replay demos/reef/diskload.events --frame build/reef/diskload.ppm
```

See the [lagoon](../../docs/reef/boss1.png), [great white](../../docs/reef/boss3.png), [Kraken](../../docs/reef/boss5.png), [ending](../../docs/reef/L5-13.png). Local verification outputs include `build/reef/Mac.png`, `build/reef/harbor.wav`, `build/reef/disk_budget.json` and `build/reef/log`.
