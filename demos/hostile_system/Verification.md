# Hostile System verification

Built on arm64 macOS with Apple Clang and the FuryOS 2.1 release configuration. The disk checker accepted both read-only FuryFS1 images.

| Title | Recorded clear |
| --- | --- |
| ![Title screen](title.png) | ![Score screen](extraction.png) |

## Reproduction

### Guest compiler compatibility

With the [release build and Python environment](README.md#build) ready, run each test from the repository root. Each run replaces the generated disk and logs.

```sh
CLANG=/usr/bin/clang sh demos/hostile_system/test.sh
CLANG="$(brew --prefix llvm@22)/bin/clang" sh demos/hostile_system/test.sh
```

Apple Clang 21.0.0 and Homebrew Clang 22.1.8 both produced a playable five-sector campaign. The measurements and disk hashes below are for Apple Clang. Clang 22 lowered the title-mode check in `draw()` to the following seven-bit lookup in `build/hostile/game.ll`.

```llvm
%switch.cast = trunc i16 %0 to i7
%switch.downshift = lshr i7 -31, %switch.cast
%switch.masked = trunc i7 %switch.downshift to i1
```

FuryCC previously rejected the first instruction in `scalar()` when emitting the result store. The lookup tests bits 0, 5 and 6 of the seven-bit value 97 (`-31` in signed form). These bits correspond to title, options and credits. The [compiler regression test](../../tests/compiler.py) exercises this IR directly even when the host Clang chooses a different optimization.

### Disk and replay checks

The [build and test commands](README.md#build) generate the disks, assembly, IR, address maps, resources, a boot segment manifest with SHA-256 hashes, pilot logs, RGB captures and input traces under `build/`. The game disk has SHA-256 `b56704ce65223d781ef1c2446b8d007f8154e4b899537af61d5fd65752d05ed9`. The standalone speech disk has SHA-256 `f5184f7cf1d698e63d64f1930b0da6cbc893d9d42dd13d5a9ec9cbb8c5b17739`.

[pilot.cpp](pilot.cpp) reads guest symbols and schedules keys, mouse buttons and joystick bits through the stock Machine input API. It never writes guest memory. After boot and title settling at tick 100,000,000 it starts counting refreshes. The [45-event trace](blackout.events) also runs independently in the release CLI. At tick 778,800,000 its PPM matched the pilot's extraction frame byte for byte with SHA-256 `be175e5aae223a1154b498b7e185de69d4b196189a5802af6c54feafad25b833`.

| Trial | Outcome | Flips / refreshes | Peak sprites | Peak line cost / 1000 | Max speech delay |
| --- | --- | ---: | ---: | ---: | ---: |
| Five-sector campaign | Extracted, 117 kills | 11240 / 11240 | 45 | 555 | 7 frames |
| Menu and transitions | Loop, toggle, launch and restart | 1221 / 1221 | 25 | 542 | 5 frames |
| Blackout | Extracted, 17 kills | 1697 / 1697 | 38 | 551 | 5 frames |
| Seed 1 | Extracted, 18 kills | 1708 / 1708 | 39 | 555 | 8 frames |
| Seed 2 | Extracted, 18 kills | 1703 / 1703 | 39 | 555 | 5 frames |
| Idle | Shield depleted, retry passed | 1720 / 1720 | 22 | 510 | 5 frames |
| Wait at archive | Lockdown, retry passed | 2753 / 2753 | 31 | 539 | 5 frames |

The [full campaign trace](campaign.events) starts with seed 0, takes Rapid Fire between sectors, uses four shortcuts and clears both Warden encounters. The pilot verifies the ending caption and returns to the title. The result panel shows 178 seconds across the sectors, 34 hits, 117 kills and 28,340 points. Times exclude menus and the sealing animations. At tick 4,596,000,000 the stock CLI replay matched the pilot’s ending frame byte for byte with SHA-256 `3a4b711c5e1e06bb9b5d3ca3b72c5030506730f33d1c897fbd28d1084585b3ed`.

![Campaign ending](finale.png)

The music trial checks all four Clover envelopes, the lead tuning and reverb buffer, signed filter depth, loop counter, mute, gameplay patch restoration, speech and return to the title. It launches with music muted, then checks the gain changes with music enabled. The controls trial verifies that disabling speech leaves the lead available under subtitles. The Blackout run checks loop wrap. The later sectors check score offsets, voice reservations, audible lead and PCM activity, accelerated playback and a sequencer stop after extraction. It also jumps to Meltdown on seed 1, checks all eleven overlay choices against a 32-bit reference and retries. The menu trial peaked at 15,334 out of 32,768.

The pilot compares scanned caption pixels with the native font during the opening, pause, countdown and successful extraction. It checks the opening with speech enabled and muted, along with the simultaneous movement hint. The subtitle remains a transcript of the spoken countdown as the live timer advances.

The controls trial checked that J and K no longer trigger combat, left-button fire repeats during a right-click dash, releasing left stops fire, and another dash requires releasing and pressing right again. The pilot also checked pause, resume, dash, quick reset, options, title, return to FuryOS and a dash into the locked grid shutter. It saw no CPU fault, video or sound error, DMA failure, sampled overlap of voice reads and uploads, or missed pursuit deadline. The timer trial exercised all four spoken thresholds. In Blackout the pilot reached extraction in 26 game seconds with two hits, three caches and 19 seconds remaining. It knew the route in advance and fired continuously. **Human playtesting is still needed to judge first-time pacing and late-sector difficulty.**

## Performance

Each physical line the pilot reads Prism's remaining scan budget after the first tick and adds the consumed slot back. It samples CPU blocked state, stack registers, DMA and GPU activity once per 1,000 ticks. Estimated active slots include bus stalls and polling. These samples have 500 CPU slots of granularity per line. Flip counts, bus grants and guest ticks come directly from the emulator.

| Full campaign | Median | p95 | p99 | Max |
| --- | ---: | ---: | ---: | ---: |
| Core 0 active slots per 200,000 | 105,500 | 123,500 | 130,000 | 158,500 |
| Core 1 active slots per 200,000 | 0 | 2,000 | 155,000 | 200,000 |

The worker uses full frames in short synthesis bursts. The simulation never waits for an utterance. Over the campaign run, arbitration granted 66,881,293 DRAM requests, 12,313,882 VRAM requests and 409,744 ARAM requests. The busiest refresh sampled DMA 0 on six lines, DMA 3 on 14 and the GPU on 203, measured separately. The largest spoken segment in this run was 12,752 bytes. Speech delay measures frames from a busy job to Clover trigger. Campaign peak stereo sample magnitude was 16,557 out of 32,768. Desktop GUI speed, Windows, physical Pi performance and cross-host determinism are unverified.

## Machine ownership and memory

The executable occupies 882,688 bytes including 50,544 bytes of PRAM code. The normal loader locks it before the worker starts. All addresses below are hex. DRAM allocations include both full FuryCC frame areas. The remainder of banks 11 and 12 and most of bank 13 stay available.

| DRAM interval | Purpose |
| --- | --- |
| 100000–10001F | Display cursors |
| 100400–10081F | Two maps and at most 64 sprite descriptors |
| 101000–103FFF | Command staging |
| 104000–106B17 | Initialized tables, state, entities and job buffers |
| 108000–10BFFF | Core 1 near frames, descending from C000 |
| 10C000–10FFFF | Core 0 near frames, descending from FFFE |
| 110000–117FFF | Single signed PCM staging buffer |
| 120000–1297FF | Reserved for ROM file services |
| 13E000–13EFFF | Core 1 hardware stack |
| 13F000–13FBFF | Core 0 hardware stack |
| 13FC80–13FEFF | Reserved for FuryOS |

The lowest sampled near frame offsets in the campaign run were 62,896 and 48,450 decimal for cores 0 and 1. The hand-written drivers borrow R6 and are excluded. The lowest sampled stack offsets were 64,470 and 61,388. The executable uses the FuryCC frame guards. Samples are observations, not static bounds.

VRAM banks 0 and 1 alternate framebuffer pages. Bank 2 stores two 320×64 sky strips and the 96×64 light cone. Bank D stores three more strips. Bank 3 contains four font ramps, 4 the sprite atlas, 5 the alternating descriptors and synchronous list, and 6 the paired menu surfaces. During play, four 64×16 sprites reuse the menu space to display up to 21 characters of dialogue alongside the speaker label. They sit below the top status bar at priority 14 so the runner stays visible on high jumps. Pause and result screens use the vacant status row instead. The 386,560-byte tile atlas starts at bank 7. Bank E holds 15 background and 16 foreground maps in 2,048-byte slots, including the finale. Bank F holds inverse matrices and twelve 3,200-byte raster tables ending at offset FE00 exclusive. Each logical row has two identical physical rows. A separate 65,536-byte LUT remaps sky pixels under the moving searchlight. The full-room lighting transition uses palette banks. The HUD uses fixed inks and transparent gaps in both maps.

FuryOS loads the graphics, score and LUT directly from the v2 executable before entry. DMA 0 transfers descriptors and lists. The CPU waits for GPU completion before flipping and changes layer pointers in the top HUD strip. DMA 3 uploads completed speech to alternating 32 KiB ARAM regions starting at 0 and 8000. Core 0 alone writes Clover and Prism. Speech and AI each own one outstanding pipe token. AI samples relative positions every eight steps and commits seven steps later with a room generation check. Canceled voice jobs drain before reuse. One pending higher-priority line can replace a lower-priority line. The HUD owns the timer.

## Soundtrack

The SDK compiles the [tracker projects](README.md#assets-and-music) at 22,050 frames/s. MenuMusic takes 325,662 frames per loop. The sector loops take 613,566, 588,000, 564,480, 542,770 and 504,000 frames in order. Each loop includes both files’ final rests and repeats 65,535 times. Clover tempo starts at 256 and rises to 280 during extraction. The 39,152-byte MUSIC.SEQ begins at ARAM offset 0x10000 and ends at 0x198F0 exclusive. The last loaded sector ends at 0x19A00 exclusive. The title reverb occupies 0x1E000–0x1FFFF. The builder checks the sector-rounded score bank plus the largest effect workspace against 64 KiB. Neither region touches speech.

Clover program slots 0–3 store the game patches, 4–7 the menu and 8–22 the five sets of sector patches. A menu switch stops the sequencer, releases the voices and waits for a sample edge and inactive envelopes before patch recall. During gameplay, fixed events drive bass and percussion on voices 0 and 1. Voice 2 handles effects. The third tracker column uses allocated note-on/off events with logical ID 2. Reservation mask 7 allows only voice 3. Before synthesizing speech the game sets the mask to 15, releases any lead and restores the PCM patch. This also prevents sequenced note-offs from cutting off speech. Backing oscillator gains fall to a quarter over three refreshes. After speech jobs drain and the PCM envelope clears, the lead rejoins on its next attack and gains recover over twelve refreshes.

## Generation and synthesis

[rooms.py](rooms.py) compiles five deck records per room and 28-word object records for each overlay. Seed 0 fixes the original layout. Seeds 1–999 start from `0x1621F00D XOR seed XOR (zero-based sector << 10)` and advance xorshift32 with left 13, right 17 and left 5, truncating to 32 bits. Bit 18 selects one of two overlays per room. The guest implements the shifts with two 16-bit words. In later sectors one overlay can also substitute another corridor. Destroyed robots, taken caches and cut nodes are stored by route position. The build checks all 1,000 seed values per sector, including both branches at each link, using a bounded search over landing spans, ladders and objective flags, plus connector and anchor checks. Shutters can be waited out. The search abstracts away combat and hazard timing. Multiple seeds can share a layout.

[FurySpeak](../../sdk/furyspeak/speak.h) accepts bounded English text or direct phone IDs after @. It expands numbers up to 999, handles signed percentages and falls back to simple letter and digraph rules. Two phase accumulators synthesize decaying sinusoidal formants with a 16 ms midpoint glide between voiced targets. A separate shift register supplies frication. Signed 8-bit samples at approximately 8 kHz play at Q12 rate 1486 with interpolation. The standalone keyboard test matched the [integer reference](../../sdk/furyspeak/check.py) on all 6,280 bytes for QZ 42, 14,616 for -73% and 3,256 for direct phones @hEloU. All three one-shots ended. No host-generated speech goes on either disk.

The voice is deliberately rough. The small lexicon and spelling fallback can mispronounce unfamiliar text. The demo edits up to 47 characters and the renderer caps a single utterance at 31,000 samples. There is no long-form speech queue. Pause mutes the mixer while the hardware clock continues, so a line in progress may finish silently.
