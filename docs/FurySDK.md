# FurySDK • Mac CLI guide

Run these examples from the repository root after the [standard build](../README.md#build-and-launch). The tools use Python 3.9+ and the C++20 emulator. Each CLI has `--help`. The current ROM, region IDs and loader limits are documented in the [registry reference](Reference.md) and [decisions](Decisions.md).

For the experimental Gemini-16 C and C++ cross-compilers, see [FuryCC](FuryCC.md).

For CPU instructions, hardware registers and runnable programs, see the [FM-16 system and Gemini-16 guide](system/FM-16.pdf) and its [FuryASM examples](system/examples/).

## FuryDrive images

```sh
python3 sdk/furydisk.py create-hd Archive.f256 --label ARCHIVE
python3 sdk/furydisk.py mkdir Archive.f256 TOOLS Work.f256
python3 sdk/furydisk.py copy build/Diagnostics.f32 BOOT.EXE Work.f256 TOOLS/DEMO.EXE Ready.f256
python3 sdk/furydisk.py check --tree Ready.f256
python3 sdk/furydisk.py list Ready.f256
python3 sdk/furydisk.py extract Ready.f256 TOOLS/DEMO.EXE Demo.exe
build/fm16 build/furyos.bin 48000000 --link1 build/Orbit.f32 --link2-rw Ready.f256
```

Use `--link1` through `--link4` to insert read-only images by size. The
`-rw` suffix **writes directly to that working image**. Keep personal disks
outside build outputs. The internal `--disk` and `--save-copy` remain separate.

Image edits take a fresh output path. Use `add IMAGE NAME FILE OUTPUT`,
`replace IMAGE NAME FILE OUTPUT`, `rename IMAGE PATH NEW_BASENAME OUTPUT`,
`delete IMAGE PATH OUTPUT` or `label IMAGE LABEL OUTPUT`. For non-flat F32
images supply `--tree` to add, replace, delete, check, list and extract.
F32 labels are set in the monitor only. HD creation takes an optional
nonzero 32-bit `--serial`, default 1. Create on a filesystem supporting hard
links, then copy the finished image onto FAT32 for Pi use.

## Native disks to try

Mount the image using **Disk → Mount FuryDisk…** in the Mac app and restart. Use writable copies outside `build/` for programs that save. To run headless, use the ROM as the first argument and the disk as media.

| Disk | What to look for |
|---|---|
| `build/Prism3D.f32` | [Beyond the Horizon](../demos/prism3d/README.md) demonstrates the [Prism3D library](../sdk/prism3d/README.md), perspective grids and LUT effects. |
| `build/LOWVIS.f32` | [LOW VISIBILITY](../demos/low_visibility/README.md) uses the same library for first-person combat and exploration. Build separately and mount a writable copy to save. |
| `build/Splashdown.f32` | [Splashdown](Splashdown.md) with a native Version 5 interpreter, four saves and a zoomable manual. |
| `build/Diagnostics.f32` | [Guest hardware report](diagnostics.png). Core 0 returns to READY. Type `RUN` to repeat. Core 0 R7 is 0x600D on success or 0xDEAD on failure. R6 bits 0–3 indicate tested loopbacks and bit 8 indicates a skipped slot. |
| `build/benchmark/disk.f32` | [FuryBenchmark results](benchmark.png). Six elapsed intervals measured with the Clover sample counter. Results appear above the next prompt. |
| `build/CloverTracker.f32` | [Native four-channel tracker](FuryStudio.md#native-clovertracker-on-fm-16). Hold a piano key to audition the patch. Press Tab to enable note entry. |
| `build/CloverSampler.f32` | [Native recorder](audio/CloverSampler.md) for the FuryLink Mono Sampler. M toggles monitoring, R records, Space finishes, P previews and S saves the selection to a writable copy. |
| `build/PrismPaint.f32` | [Paint](studio/11-PrismPaint.md) and [native Studio programs](studio/12-Native.md). Use a writable copy. |
| `build/Tidepool.f32` | Move the skiff with **A/D**, **←/→** or keypad **4/6**. The music plays once. The water and skiff continue moving. [Listen to the six-second guest capture](audio/tidepool.wav), including the startup chime. |
| `build/Apex.f32` | [Apex Circuit](../demos/apex/README.md), a pseudo-3D racer. Steer with the arrows, Up accelerates, Space shifts gear. Qualify, then race three laps. The road is tilemap 0 with one inverse matrix per line. |
| `build/Sunstone.f32` | [Sunstone](../demos/sunstone/README.md), a top-down action adventure. Explore an overworld of 48 screens, clear five dungeons and recover the four shards of the Sunstone. Arrows move, Space swings the sword, X uses the chosen item, Enter opens the inventory. Use a writable copy to save. |

![Tidepool rendered by the emulated Prism display](tidepool.png)

```sh
build/fm16 build/furyos.bin 48000000 --disk build/Diagnostics.f32 --replay tests/links.events
build/fm16 build/furyos.bin 72000000 --disk build/benchmark/disk.f32
build/fm16 build/furyos.bin 144000000 --disk build/Tidepool.f32 --frame build/tide.ppm --audio build/Tidepool.wav
```

**Returning to the monitor.** End a Core 0 application with `int 1`. Enter `RUN` at the prompt to reload it. See [FuryOS](FuryOS.md) for file calls, IRQ registration, device helpers and memory reservations.

**Diagnostics** checks arithmetic, core IDs, shared DRAM, CAS, XCHG, pipe replies, a disk read through VRAM, DMA readback, VBLANK, sample progression, timer events and empty ID 1 loopbacks. Absence is normal. The disk leaves the IRQ vector with FuryOS. The separate [interrupt ROM test](../tests/interrupt.asm) verifies IRQ delivery and return. Ejection during the guest read must reach the disk failure path.

**FuryBenchmark** stores the last readings in Core 0 registers. Divide each value by 22,050 for seconds. Each interval includes loop and measurement overhead, excludes console output and is quantized to a sample. The timer is independent of host wall time. The two modules use a private convention documented in their [source](../demos/benchmark/worker.asm).

| Register | Measured operation |
|---|---|
| R3 | 16,384 dependent multiplies and loop control |
| R4 | 4,096 Core 0 → Core 1 → Core 0 word exchanges with verification |
| R5 | 256 KiB DRAM to offscreen VRAM through DMA 3 |
| R1 | Prism fill of a 320 × 200 byte rectangle |
| R6 | 128-sector read including a nonsequential seek |
| R2 | Sequence start to end event with a 2,205-sample hold |

**Tidepool** uses a 320 × 200 indexed8 framebuffer at VRAM offset 65536. The boot executable contains code, palette, voice settings, DRAM audio staging and VRAM art. The guest streams a 64 KiB LUT at LBA 200 and 64,000 background bytes at LBA 328. It submits a COMBINE command, uploads the palette and switches the display. DMA 3 moves audio to ARAM after the startup fanfare releases. On VBLANK Core 0 sends input to Core 1, which updates the skiff and wave descriptors in DRAM and replies with a frame number. Core 0 checks the reply, starts DMA 2 and waits for completion before sending more input. The [CMake rules](../demos/tidepool/CMakeLists.txt) show each conversion. The [guest](../demos/tidepool/main.asm) owns rendering, playback and controls.

## Build and test a project

```sh
python3 sdk/furybuild.py test demos/diagnostic.json -o build/my-check
python3 sdk/furybuild.py test demos/benchmark/project.json -o build/my-benchmark
python3 sdk/furybuild.py build demos/orbit.json -o build/my-orbit
```

The [version 1 JSON manifest](Decisions.md#023--assembly-project-manifests) accepts one flat assembly source or ordered modules and an entry export. Use a dedicated output directory. Paths in the manifest are relative to the manifest. Resources are assembled or raw files in placement order. Declare the expected LBA for any file the guest accesses by fixed sector. Use CMake for asset preprocessing. The wrapper emits `BOOT.EXE`, `BOOT.map`, `disk.f32` and `report.json`, skips identical writes and refuses to replace an externally modified disk. Keep writable saves outside build trees.

The test command boots a temporary candidate before writing outputs, checks both fault fields, verifies Core 0 fetched from PRAM even if it has since exited and compares the declared Core 0 registers at the requested tick. Override the default `build/fm16` and `build/furyos.bin` with `--emulator` and `--rom`. A passing register check covers the declared program behavior only. The CTest suite also checks memory, display output, audio samples and media state.

### Assemble and link manually

```sh
python3 sdk/furyasm.py -c demos/benchmark/main.asm build/main.fmo
python3 sdk/furyasm.py -c demos/benchmark/worker.asm build/worker.fmo
python3 sdk/furyld.py build/main.fmo build/worker.fmo --entry benchmark_start -o build/bench.exe
python3 sdk/disk.py --exe build/bench.exe build/bench.f32
python3 sdk/furypack.py inspect --disk --budget build/bench.f32
python3 sdk/furypack.py inspect -d --map build/bench.map build/bench.exe
```

Use `.global` for exported labels and `.extern` for imports. Private labels are local to the object. Contributions begin at even offsets in argument order. An address in an LDI or .word can use NAME, NAME&65535 or NAME>>16. Relative jumps and calls use aligned PRAM labels. Object assembly supports constant .equ expressions and excludes .org. The [object contract](Decisions.md#020--furyasm-relocatable-objects-v1) describes the supported relocations.

For a flat program, use `python3 sdk/furypack.py pack demos/diagnostic.asm build/check.exe --map build/check.map`. For a single raw section use `furyasm.py source.asm output.bin`. Includes resolve relative to the containing file. Put `.incbin "asset.raw"` on a line of its own. This includes exact bytes with no header, alignment or conversion.

```sh
python3 sdk/furydis.py build/furyos.bin 0xf00000 --source > build/recovered.asm
python3 sdk/furyasm.py build/recovered.asm build/recovered.bin
cmp build/furyos.bin build/recovered.bin
```

Source mode accepts binaries beginning at PRAM or ROM base. Unknown words and trailing bytes are preserved as data. Use `--strict` for pure instruction streams. A linear sweep can decode data and padding as instructions. Maps are external files, so use the map from the same build. The budget shows sector-padded preloads. Available bytes are measured at handoff, before runtime allocations. For example, Tidepool's LUT is entirely available at handoff and entirely occupied after streaming.

## Debug without changing the guest

```sh
build/furydbg build/furyos.bin --disk build/Tidepool.f32 --map build/demos/tidepool/tide.map <<'END'
until 0 FRAME 60000000
peek DESCRIPTORS 32
step 0 100
watch 0x200004 8000000
profile 2400000
state
quit
END
```

Commands return JSON lines. Use decimal, 0x-prefixed hex or exact map names. `until` stops before instruction fetch. `step` advances the entire machine to the selected core's next retirement. `watch` stops when a byte changes. All three commands take a maximum number of master ticks and report `limit` on timeout. `run N` advances exactly N ticks. `peek` reads up to 4096 bytes in one memory region and rejects MMIO. No command writes guest memory.

Use `when 0 7 0x600d 50000000` to stop on a diagnostic result. Use `save PATH` with a new filename, `restore PATH` to resume a trusted local snapshot, and `hash` to compare deterministic state. Paths are single tokens. Use the same ROM and disk. The profile's buses array lists request counts, grants and reserved ticks with pending requests in order of PRAM, DRAM, VRAM, ARAM, LUT, ROM, FuryLink, disk, Prism and Clover apertures.

On Mac, Debug → Restart and Record Controls starts a new session. Stop and Save Controls writes a new file. Use the same starting disk, filter and media permissions for replay. Live microphone data and disk swaps stay outside the log. The headless command `fm16 ROM TICKS --replay input.txt --record new.txt` records delivered inputs. In addition to the [basic rows](../README.md), use `0 clock LOW HIGH` for initial RTC seconds, `TICK sampler SLOT 1` to install a synthetic sampler and `TICK pcm SLOT BYTE` to supply a sample. Slots start at zero. Automatic key repeats are regenerated by the machine.

State includes outgoing FIFO words, pending events, masks, registers, DMA progress, disk activity, display and voice state. Stage numbers follow `Stage` in [machine.hpp](../core/machine.hpp), starting with 0 stopped and 1 fetch. Profile counters sample activity before each master tick. A full pipe is an occupancy observation. A bus-stage tick can represent normal service or contention. Intervals can overlap. Compare identical guest inputs and tick windows when measuring changes.

## Inspect disk contents and preserve saves

```sh
python3 sdk/furydisk.py list build/Orbit.f32
python3 sdk/furydisk.py check --json build/Tidepool.f32
printf '46000000 mouse 244 200 1\n' > build/capture.events
build/fm16 build/furyos.bin 49500000 --disk build/Orbit.f32 --replay build/capture.events --save-copy build/played.f32
python3 sdk/furydisk.py extract build/played.f32 SCORE.DAT build/score.dat
python3 sdk/furydisk.py replace build/Orbit.f32 SCORE.DAT build/score.dat build/restored.f32
cmp build/played.f32 build/restored.f32
```

Choose new output paths for save copies, extractions and edits. The internal drive mounts read-only unless `--save-copy` is present. It refuses to export during an active write. The edit commands require a separate output. Only restore saves between compatible games. Replacement preserves length and position. Use `add IMAGE NAME FILE NEW_IMAGE` and `delete IMAGE NAME NEW_IMAGE` for nonboot resources. Use the builder for BOOT.EXE. Check and list validate the [flat SDK profile](Decisions.md#021--host-tools-for-contiguous-resource-files) including all FAT entries, directory slots, sizes and boot segments. Add `--tree` to check, list or extract native chains and subdirectories. See the [FuryOS reference](FuryOS.md) for details.

## Prepare assets

Use `a=build/demos/tidepool` in the same shell as these commands. The source fixtures come from [sources.py](../demos/tidepool/sources.py).

```sh
a=build/demos/tidepool
python3 sdk/furyimg.py "$a/sunset.bmp" --format indexed8 --palette "$a/sea.pal" -o build/bg.img
python3 sdk/furysprite.py "$a/boat.img" --width 32 --size 32 32 --offset 2104 --position 88 116 --priority 1 --art build/boat.art --descriptors build/boat.sprite
python3 sdk/furytile.py "$a/foam.img" --width 336 --dedup-flips --atlas build/foam.tiles --map build/waves.map
python3 sdk/furylut.py --operation alpha --palette "$a/sea.pal" --opacity 0.5 --key 0 -o build/light.lut
python3 sdk/furyaudio.py "$a/pluck.wav" -o build/pluck.pcm
python3 sdk/furymidi.py "$a/tide.mid" -o build/tide.seq
python3 sdk/cloverpatch.py demos/tidepool/lead.json -o build/lead.patch
python3 sdk/cloverplay.py --sequence build/tide.seq --patch build/lead.patch -o build/lead.wav
python3 sdk/cloverplay.py --pcm build/pluck.pcm -o build/pluck.wav
```

### Prism

[Prism.f32](../tests/prism.asm) builds a per-line palette and perspective grid table on Gemini-16, transfers it by DMA and overlays two RGB565 stars. Reproduce the test frame with `build/fm16 build/furyos.bin 54000000 --disk build/Prism.f32 --frame build/prism.ppm`. See the [generated command layouts](Reference.md) and [verification matrix](PrismTesting.md).

- Input supports uncompressed 24-bit BMP and non-interlaced 8-bit RGB or RGBA PNG. Alpha must be fully transparent or opaque. Use `--reserve-zero` for alpha. Dimensions must fit the chosen VRAM representation.
- RGB565 drops the low 3/2/3 bits and writes little-endian words. Indexed4 uses even-width rows with the left pixel in the high nibble. Indexed8 uses one byte per pixel. Generate a palette with `--palette-out`, then reuse it with `--palette` across the scene. Generated palettes use sorted unique colors or weighted median cut. Nearest colors minimize squared distance in (2R, G, 2B) component units with lowest-index ties.
- Sprite and tile sheets use row-major native pixels. Both converters accept `--format indexed8` (default), `indexed4` or `rgb565`. Widths are in pixels. Use `--bank 0..15` with indexed4. For tiles, set matching format bits in the map descriptor. For sprites, `--matrix OFFSET` points each record to a guest-supplied 24-byte inverse matrix in VRAM. Add `--wrap` for repeating samples or `--opaque` to disable keying. See [decision 033](Decisions.md#033--prism-scanout-layers-and-drawing-extensions). Each 16-byte descriptor includes a VRAM-relative source offset. Confirm the chosen offset against the final symbol map. Tile map entries use a word index and a word of flags. Flip deduplication tests original, horizontal, vertical and both orientations in order.
- LUT index is (source << 8) | destination. Index arithmetic supports source, destination, saturated add, normalized multiply and xor. Palette arithmetic supports alpha, saturated add and normalized multiply in RGB565 followed by nearest matching. A keyed source copies the destination unchanged. The 65,536-byte result exceeds the entire boot payload. Package it with `disk.py --raw NAME=file` and use disk DMA.

### Clover

- Integer PCM WAV and AIFF accept mono or stereo, 8/16/24/32-bit samples and integer rates from 1 to 192 kHz. Stereo uses the arithmetic mean. Conversion uses a Hann-windowed sinc filter for rate changes, nearest-even rounding and signed 8-bit saturation. Count rounds to the nearest destination frame with ties up. Unity rate skips filtering. There is no automatic trim, dither or normalization. Loop offsets in the JSON report are destination samples with exclusive end. `--stream` permits assets larger than ARAM and leaves chunking to the guest.
- MIDI formats 0 and 1 use PPQN timing. Channels 1–4 map to voices 0–3. Each channel is monophonic. Note-on velocity zero means off, other velocities trigger the selected patch. Timing integrates tempo changes before rounding absolute sample positions to nearest-even. Unsupported channel messages, overlapping notes, invalid pitches and unterminated notes fail conversion. At equal ticks, track order then file order determines processing.
- A [voice patch](Decisions.md#022--clover-voice-settings-for-the-sdk) contains 19 little-endian words in v1. [Version 2](Decisions.md#028--clovertracker-sampled-projects-and-editor-media) adds four effect words. [Version 3](Clover.md) adds 18 indexed controls for 82 bytes total. The preview initializes programs 0–3. The native score supports controllers, finite loops, tempo scaling, automatic note IDs and reserved voices. The MIDI importer still emits the fixed-channel subset. Use [CloverTracker](FuryStudio.md#play-a-sample) for sampled projects. Inspect with `cloverpatch.py --inspect FILE`. The preview guest plays one raw sample at unity rate or uses one patch for all four sequence voices. It reads the asset through disk DMA after the startup chime. The WAV starts after 60,000 emulated sample frames. Use `--frames` to override duration and `--disk-out` to retain the bootable disk. The full `fm16 --audio` capture includes startup.

## Verification notes

Run `ctest --test-dir build --output-on-failure` after building all targets. Use `-R` to select one of these groups.

| Tests | Evidence |
|---|---|
| `registry`, `encoding`, `roundtrip` | Generated reference, instruction forms, every first word, short extensions, mixed code/data and complete ROM byte equivalence |
| `packaging`, `linker`, `project` | Maximum contiguous executable, all five regions, failed relocations, real cross-module calls, LBA constraints and changed-disk protection |
| `diagnostic`, `diagnostic_links`, `diagnostic_media` | No loopbacks, four loopbacks, slots 2 and 4 only, and ejection during a guest read |
| `storage`, `replay` | Corruption checks, fixed-LBA Orbit save round trip and deterministic input |
| `graphics`, `audio`, `tidepool_native`, `preview` | Converter boundaries, complete LUT, all 640 × 400 output pixels, both cores, actual audio DMA, patch, sequence and preview captures |
| `debugger`, `benchmark_native` | Whole-machine stepping, nonmutating peeks, induced full FIFO, two-core graphics activity and repeatable virtual measurements |
| `guest`, `devices`, `indicator_rom`, `bundled_rom` | Existing low-level CPU, ROM, device and Mac bundle checks. The bundle comparison is Mac-only. |

The fastest manual review is to start with the three screenshots above, then run the debugger example while inspecting the [frame loop](../demos/tidepool/main.asm). For storage changes, run the Orbit save example in a fresh output folder. The system ROM and the original Orbit and Indicators disks do not need any new guest services.
