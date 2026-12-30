# FurySDK • Mac CLI guide

Run these examples from the repository root after the [standard build](../README.md#build-and-launch). The tools use Python 3.9+ and the C++20 emulator. Each CLI has `--help`. The current ROM, region IDs and loader limits are documented in the [registry reference](Reference.md) and [decisions](Decisions.md).

For the experimental Gemini-16 C and C++ cross-compilers, see [FuryCC](FuryCC.md).

For CPU instructions, hardware registers and runnable programs, see the [FM-16 system and Gemini-16 guide](system/FM-16.pdf) and its [FuryASM examples](system/examples/).

## Graphical applications

The [FuryDesk SDK](../sdk/furydesk/README.md) packages native button controls, a Prism drawing library and a single-tasking input loop. The release build creates `build/FuryDeskSDK.zip` with the sources and a working example. Try `build/DeskCalc.f32` directly or launch `DeskCalc.exe` from FuryDesk. The built-in **Calc** uses the same client code.

## Larger executables

FuryOS 2.1 adds [FM16 v2](FuryOS.md#image-layout-and-tools). Request it
explicitly for a new build. For example, to build a v2 copy of Diagnostics
and inspect its allocation, run the following from the repository root.

```sh
python3 sdk/furypack.py pack --exe-version 2 demos/diagnostic.asm build/diagnostic-v2.exe
python3 sdk/disk.py --exe build/diagnostic-v2.exe build/diagnostic-v2.f32
python3 sdk/furypack.py inspect --disk --budget build/diagnostic-v2.f32
```

The same `--exe-version 2` option works with assembly input to `disk.py`,
`furyld.py` and `furycc.py`. An already packed executable carries its own
version. For a FuryBuild project, keep `"version": 1` and add
`"exe_version": 2`. Python callers can pass `version=2` to `boot.pack` or
`boot.pack_segments`. Omitting the option preserves v1 packaging.

The flat disk builder starts BOOT.EXE at cluster 3. Resources start at
`max(35, 3 + ceil(boot_bytes / 2048))`. A 65,536-byte file still leaves
the first resource at sector 200. A 66,048-byte file moves it to sector
204. Check the reported LBA before using fixed-sector reads. Studio
refuses to expand a boot file into an existing resource. Rebuild a fresh
image with named resources if more space is needed.

To cross banks beyond signed PC-relative reach, load the low and high
halves of a target into an even register pair and use `CALLR` or `JMPR`.
The linker continues to reject out-of-range relative branches. The C and
C++ compilers keep their existing near pointers and static data limits.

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

**Working with files.** [INT 3 selectors 13–18](FuryOS.md#file-management-request-v1) use a 528-byte request in low DRAM to read metadata, page through a directory, create folders, rename entries, copy files across volumes and confirm deletion. Close any open file first. The [guest test](../tests/management.py) builds example requests for both filesystems.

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

For repeated eight-byte artwork rows, put `.packrows N` before a label followed by exactly `4*N` literal unsigned `.word` values. The label points to N one-byte offsets followed by up to 32 distinct rows. For row i, read the byte at `label+i`, then copy eight bytes at `label+N+offset`. The [ROM font](../firmware/assets.inc) uses this format while leaving the source pixels available to disk builders.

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

Commands return JSON lines. Use decimal, 0x-prefixed hex or exact map names. `until` stops before instruction fetch. `step` advances the entire machine to the selected core's next retirement. `watch` stops when a byte changes. All three accept a master tick limit. A step that times out on WAIT, SEND or RECV reports `blocked`. Other timeouts report `limit`. `run N` advances exactly N ticks. `peek` reads up to 4096 bytes in one memory region and rejects MMIO. No command writes guest memory.

Use `when 0 7 0x600d 50000000` to stop on a diagnostic result. Use `save PATH` with a new filename, `restore PATH` to resume a trusted local snapshot, and `hash` to compare deterministic state. Double-quote paths that contain spaces. Use the same ROM and disk. The profile's buses array lists request counts, grants and reserved ticks with pending requests in order of PRAM, DRAM, VRAM, ARAM, LUT, ROM, FuryLink, disk, Prism and Clover apertures.

On Mac, Debug → Restart and Record Controls starts a new session. Stop and Save Controls writes a new file. Use the same starting disk, filter and media permissions for replay. Live microphone data and disk swaps stay outside the log. The headless command `fm16 ROM TICKS --replay input.txt --record new.txt` records delivered inputs. In addition to the [basic rows](../README.md), use `0 clock LOW HIGH` for initial RTC seconds, `TICK sampler SLOT 1` to install a synthetic sampler and `TICK pcm SLOT BYTE` to supply a sample. Slots start at zero. Automatic key repeats are regenerated by the machine.

State includes outgoing FIFO words, pending events, masks, registers, DMA progress, disk activity, display and voice state. Stage numbers follow `Stage` in [machine.hpp](../core/machine.hpp), starting with 0 stopped and 1 fetch. Profile counters sample activity before each master tick. A full pipe is an occupancy observation. A bus-stage tick can represent normal service or contention. Intervals can overlap. Compare identical guest inputs and tick windows when measuring changes.

### Debug assembly by source line

Build the normal boot disk and a separate source map from the same assembly pass. These commands use the two-core [square example](system/examples/square.asm). They work from the repository root after a release build.

~~~sh
mkdir -p build/assembly-debug
python3 sdk/disk.py docs/system/examples/square.asm build/assembly-debug/square.f32 \
  --debug-map build/assembly-debug/square.fmdebug.json --rom build/furyos.bin
build/furydbg build/furyos.bin --disk build/assembly-debug/square.f32 \
  --debug-map build/assembly-debug/square.fmdebug.json <<'END'
break add 1 WORKER
continue 50000000
disasm WORKER 4
step 1
cursor 0 SHOW 10000
regs 0
quit
END
~~~

The first stop is Core 1 at byte address 0x56, just before `RECV R0`. Step receives 12. Core 0 reaches SHOW with 144 in R7. To debug [Hello](system/examples/hello.asm), substitute hello.asm, hello.f32 and hello.fmdebug.json in the build and launch commands, then use `break source hello.asm:2 0` and `continue 50000000`. This stops at the first PRAM instruction, byte address zero.

**On Mac** open FM-16.app, mount square.f32 with guest writes off and choose **Debug → Assembly Debugger** (⌘D). Press **Reset** to pause at startup. Choose **Load Map…** and select square.fmdebug.json. Select Core 1, enter WORKER and press **Break**, then **Run / Pause**. **Show** navigates without executing. **Run To** runs to the selected core's next matching fetch. **Both** changes the scope of new breakpoints. **Step**, **Over**, **Out** and **Tick** run the same scheduler as FuryDbg. Each desktop step has a 400,000-tick budget. Switching the selected core leaves time unchanged.

The listing shows both PC markers, breakpoint dots, raw words, labels, disassembly and the original lines. Use the lower menu for stack, symbols and device state. In **Memory**, enter a global byte address or label and press Return. **Words** switches to aligned little-endian pairs. Use the watch controls to select a range, direction and actor, then **Add Watch**. Select a breakpoint or watch in the upper menu and press **Remove** to delete it. To test a rebuild, unmount the old disk, repack, mount the new image, reset and load the new map. Changing media or loading a different map clears the previous stops. Reset retains configured stops for the same executable.

### Source map contract

The optional `--debug-map` flag applies to flat assembly input to disk.py, including .include and .incbin. A prepacked executable lacks that assembly pass. Existing disk images and legacy address maps remain usable. The JSON sidecar contains the original source lines and paths relative to the main source, so treat it as source code when sharing artifacts. The debugger displays the build's text even if the working file changes. It never opens paths embedded in the map.

The v1 reader consumes the field order emitted by disk.py. Keep the file as generated. It checks the contract digest, segment layout, instruction boundaries and stable 64-bit FNV-1a identifiers for BOOT.EXE and the optional zero-padded ROM. Changes outside the boot file, such as game saves, do not change the boot identifier. Mapped disassembly previews the packed PRAM bytes before launch. The debugger checks the loaded PRAM before using mapped fetch stops. The older `--map` option supplies names only and cannot detect stale builds, embedded data or extension words.

### FuryDbg commands

Run `build/furydbg --help` for the full syntax. The shell executes one command at a time and waits with the whole machine paused between commands. Command errors return a JSON error object and set a nonzero exit status. The session remains available for corrections. Use decimal, 0x hex, exact uppercase labels or a source path and one-based line number. Addresses and watch lengths count bytes.

| Example | Effect |
| --- | --- |
| `capabilities` | Report protocol version, map schema and core count |
| `symbols load app.fmdebug.json` | Validate and replace source metadata. `symbols list` shows named locations |
| `break add both SHOW if R7==144` | Stop on either core only when R7 equals 144 |
| `break source square.asm:27 1` | Match every instruction emitted by this exact source line. Data, blank lines and extensions are rejected |
| `break list` / `break del 1` | Inspect and remove persistent breakpoints by ID |
| `continue 50000000` / `tick` / `reset` | Run to a stop or tick limit, advance a master tick, or restart |
| `step 0` / `next 0` / `out 0` | Retire one instruction, step over CALL or CALLR, or follow returns out of the current frame |
| `cursor 0 SHOW 10000` | Temporary pre-fetch stop, also stopping on faults and other breakpoints |
| `regs 1` / `disasm WORKER 4` | Inspect registers, stack, flags and wait state, or decode instructions |
| `words 0x100000 4` / `peek 0x100000 8` | Read the same eight bytes as four words or individual bytes, including bank and offset |
| `watch add write 0x200001 1 dma` | Stop even if a DMA write leaves the value unchanged. A word at 0x200000 overlaps the watched byte |
| `watch list` / `watch del 2` | Inspect and remove typed watchpoints by ID |
| `device prism` | Read system, pipes, dma, prism, clover, disk, input or link state without MMIO side effects |
| `trace start cpu1 256` / `trace read` / `trace stop` | Capture up to 256 events, inspect the ring, or stop and retrieve it |

Conditions accept one unsigned comparison with a 16-bit constant using `==`, `!=`, `<`, `<=`, `>` or `>=`. The left side can be R0 through R15, Z, N, C, V, IE, `byte[0x100000]` or `word[0x100000]`. Use no spaces within the comparison. Memory operands exclude MMIO. There are at most 256 breakpoints and 256 watchpoints.

`continue`, `step 0`, `next 0`, `out 0` and `cursor` default to 50 million ticks. A blocked step reports `blocked` with the wait mnemonic and elapsed ticks. An invalid initial stack can produce `uncertain-stack`. The peer, DMA and peripherals advance normally. Resuming skips only the breakpoint that just fired for that fetch. A bus grant can retire an instruction before the same tick's fetch. `pending_step` indicates this boundary. Resuming completes the tick once. Fixed-duration `run` and `profile` always advance the requested interval, ignoring debugger stops. Use `continue` for persistent stops.

Typed watches accept read, write or access. Actor filters are all, cpu, cpu0, cpu1, dma, dma0 through dma3, prism and clover. They cover CPU data and stack transactions, successful DMA transfers, Prism command rendering, and Clover score, PCM and effect accesses. Instruction fetches and display scanout are outside data watches. A hit reports the transaction tick, ID, actor, bus address, width and transferred value. The old value for a port may be null because probing it can consume data. Trace uses the same actors, reports overwritten events as `lost` and records vector entries, retirement PCs and register changes. Its default size is 1,024 events and maximum is 65,536.

Use `--replay controls.txt` at launch to schedule the same input file as fm16. A checkpoint includes undelivered events. Saving at a pending fetch uses snapshot v4. Ordinary saves stay at v3 and the reader accepts v1 through v4. Reset and restore clear trace history. Keep snapshots local because they include guest memory and disk contents. Control recordings omit disk swaps and live microphone input.

### Verification

Before the debugger changes, the existing CLI supported bounded step, until, changed-byte watch, when, peek, state, profile, save, restore and hash. The Mac inspector provided pause and single-core stepping. Source mapping, persistent breakpoints, transaction watches and the shared run controls are new. On the release build used for this change, Diagnostics reached PRAM zero at tick 44,743,195. Running and profiling 1,000,000 ticks from that checkpoint both produced state hash `80492adf616813ab`. The same values held after the debugger changes.

~~~sh
ctest --test-dir build -R 'debug|replay' --output-on-failure
cmake --build build --target mac-smoke
~~~

The second command runs the native application smoke test on macOS, including the square disk, source lookup, core selection, stepping and media changes.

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
