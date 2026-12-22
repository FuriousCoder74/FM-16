# FM-16 — FurySDK, FuryStudio and Native Software Roadmap

**Document version:** 0.1  
**Project:** Furio Systems FM-16  
**Companion specification:** `FM-16_Hardware_and_Emulator_Specification.md`  
**Project owner:** Paul Furio  
**Audience:** FM-16 developers

## 1. Objective

Build the software ecosystem needed to develop, package, debug, distribute and run original software on the FM-16 fantasy computer.

This is an implementation roadmap, not a second hardware specification. Read the hardware specification and the current emulator repository before implementing any task. The emulator may already have working versions of several utilities. Reuse or extend them rather than creating duplicates. Honor the project's architecture decisions and versioned format definitions; if the original specification differs from the current implementation, document the discrepancy and resolve it through the existing architecture decision process. Do not silently invent a new incompatible ISA, filesystem, image format or hardware limit.

The software ecosystem has three distinct parts:

1. **FurySDK:** Command-line tools and reusable libraries that run on the development Mac, later also Windows/Linux.
2. **FuryStudio:** Optional host graphical editing/debugging tools built on the same libraries.
3. **Native FuryOS software:** Programs compiled or assembled for Gemini-16 that execute entirely inside the virtual FM-16 and use its actual hardware and firmware interfaces.

The target is not merely a host-based retro game engine. Native applications must run real guest instructions, use real memory regions, issue legitimate DMA/device requests, and be distributable as native FuryDisk 32 images.

## 2. Architecture constraints relevant to every tool

- Gemini-16: two in-order 16-bit cores at 12 MHz, 24-bit byte addressing, little-endian encodings, register pairs for wide addresses, hardware pipes, atomic operations and event waits.
- PRAM 256 KiB; DRAM 256 KiB; VRAM 1 MiB; ARAM 128 KiB; dedicated Prism color LUT 64 KiB; ROM 32 KiB. Preserve the architecture's protected program memory and distinct CPU data and peripheral access paths.
- Prism: 320×200 and 640×400 video modes, indexed 4-/8-bit colors and RGB565; primary mode 640×400 indexed 8-bit. One shared 256-entry RGB565 palette, sprites, tilemaps, blitter, affine transformations, dedicated indexed-color combiner.
- Clover: four total voices, each dual-oscillator synthesizer or PCM player. Mono signed 8-bit PCM assets at nominal 22,050 Hz, 12-bit internal sample stages with wider intermediate arithmetic and signed 12-bit stereo output; native music sequencing, instrument settings and effect memory.
- FuryDisk 32: 32 MiB removable disk, 512-byte sectors, writable files and savegames; bootable segmented executables with direct disk-to-memory DMA.
- No host-native game logic as a replacement for guest implementation. Keep memory budgets and cycle limits intact.

The current emulator repository's canonical ISA, MMIO, executable, disk and asset definitions supersede provisional examples below. Where no canonical format exists yet, version and freeze it jointly with the emulator/firmware before shipping a tool that produces it.

## 3. Host build and engineering conventions

Mac mini (Apple Silicon): initial development using Visual Studio Code, C++20 or newer, CMake, Ninja, SDL3 for interactive frontend applications. Python may be used for portable build scripts or format prototypes when appropriate. Prefer a headless, portable C++ core and command-line tools that do not require the graphical emulator to run. Keep Windows and Linux support practical.

The shared SDK library should expose:

- Instruction encoding/decoding, symbol tables, relocations and disassembly.
- Canonical hardware types, constants, addressing and MMIO definitions, timing parameters and capability/version discovery.
- Safe binary parsers/writers for executable, object, disk, graphics, PCM, sequence and patch formats.
- Palette conversion, quantization, pixel combiner generation, sample conversion and other asset transformations.
- Optional reuse of the deterministic Prism/Clover emulation cores for faithful preview, validation and unit tests.

Avoid duplicate format parsers or parallel definitions of opcodes/addresses. Generate documentation, assembly definitions and C/C++ headers from the same canonical specification registry if feasible. Keep host resource APIs separate from the guest.

All utilities should support `--help`, clear validation/error reporting, nonzero failure status, and deterministic output for identical inputs/settings. Add machine-readable JSON reports where particularly useful (inspectors, budgets, profiling and automated builds). Reject malformed or incompatible input, bounds violations and unsupported format versions. Never silently truncate oversized assets or alter source files. Use reproducible fixture files and automated round-trip/integration tests. Pin/version external dependencies and document licenses.

Example repository layout (adapt to the current repo rather than replacing it):

```text
fm16/
  docs/
  spec/                 canonical machine-readable definitions
  core/                 existing emulator, reusable Prism/Clover
  firmware/             FuryOS and ROM resources
  sdk/
    common/             shared formats, ISA, asset libraries
    assembler/
    linker/
    compiler/           frontend/backend integration and target runtime
    include/fm16/       native headers / generated hardware definitions
    assets/             image, palette, tile, audio and sequence tools
    disk/               FuryDisk and executable utilities
    build/              project manifest, orchestration, reporting
  tools/
    debugger/
    profiler/
    studio/
  native/
    diagnostics/
    applications/
    demos/
  tests/
  examples/
```

## 4. FurySDK: native programming toolchain

| Tool | Function | Priority |
|---|---|---|
| furyasm | Gemini-16 assembler with symbols, sections, includes and diagnostics | P0 |
| furydis | Decoder/disassembler from the identical opcode registry | P0 |
| furylink (or furyld) | Object linker, symbol resolution, relocation, section placements | P0 |
| furypack | Segmented loader-compatible boot executable generator | P0 |
| furydump | Inspect headers, segments, symbols, disassembly and resource usage | P1 |
| furycc / furyc++ | Cross-compile C and freestanding C++ for Gemini-16 | P2, investigate early |
| furydbg | Headless/interactive emulator debugging and tracing | P1 |
| furyprof | Profile guest workload and hardware contention | P2 |

The linker command may use `furyld` to avoid confusion with the FuryLink expansion bus; naming is a proposed convention, not a hardware change.

### 4.1 Assembler, disassembler and linker

- Assemble all implemented Gemini-16 instructions, including extension words and multicore instructions. Match the current instruction registry exactly. Generate meaningful location diagnostics for invalid addresses, registers, alignment, immediate ranges, branch distances and opcodes.
- Support labels, constants, expressions, data directives, includes and named sections. Emit either an initial flat/segmented format or relocatable object format; version the latter before linking separately compiled modules.
- Link symbols/relocations into region-specific sections, detect overlap/size/address violations, check entrypoint/stack, retain symbol map and source-level line information if feasible.
- Support code and read-only constants in PRAM, initialized/uninitialized working data in DRAM, and initial assets preloaded directly into VRAM, ARAM or LUT. Distinguish zero-fill/uninitialized regions so disk images do not waste payload.
- Pack native executable format from link output, using exactly the FuryOS loader's canonical validation rules. Preserve boot segment layout and inspect it with furydump.
- Test assembly → disassembly → assembly byte equivalence for canonical encodings, all ISA opcodes and malformed encodings; link two modules with external references. Boot the produced image inside the emulator.

### 4.2 C/C++ cross-compiler

This is a substantial, separately managed project. Do not make development of the emulator, native ROM, diagnostics or initial demos depend on it. Investigate Clang/LLVM with a custom Gemini-16 backend first; compare against simpler targetable C compiler for an early milestone if it makes sense, but preserve the goal of a real freestanding C++ compiler. Do not transpile native applications into host calls.

Establish and document the ABI before building an optimizer:

- Integer type widths, alignment, endian behavior and memory model.
- Mapping 24-bit addresses to register pairs: recommended 32-bit pointer representation with upper 8 bits reserved/zero, pending ABI validation.
- Separate representations/access conventions for function pointers, program constants, DRAM pointers and peripheral asset offsets. Account for the distinction between LPM program reads, data RAM loads and DMA/device access. Do not generate ordinary CPU loads to VRAM/ARAM/combiner SRAM.
- 32-bit arithmetic and wider arithmetic helpers, stack and calling conventions, register preservation, aggregate returns, varargs policy and interrupt entry/exit.
- Relocations/branch expansion and fixed-point math support. Audit emitted instructions for legality and code-size efficiency.
- Multi-core memory ordering and atomic compare/exchange semantics. Intrinsics must carry appropriate optimizer memory effects, release/acquire semantics and compiler barriers in addition to issuing the correct guest opcode.

Initial language scope: freestanding C++ supporting structs/classes, references, pointers, templates, constructors/destructors, virtual functions where practical and manual allocation. Start without exceptions, RTTI, hosted OS APIs, standard threads or a full standard library. Target runtime supplies needed arithmetic helpers, memcpy/memmove/memset and startup initialization; implement any additional compiler-generated functions as required. Define small native C/C++ libraries for FuryOS calls, allocation, fixed-point math, timers, input, graphics, audio, disk and DMA. Constructors, static data initialization and zero-fill must be tested explicitly.

Suggested developer-facing API (illustrative, not final intrinsic signatures):

```cpp
#include <fm16/cpu.h>

uint16_t this_core = fm16::core_id();
fm16::send(CMD_UPDATE_PHYSICS);
uint16_t result = fm16::receive();
fm16::wait(FM16_EVENT_VBLANK);
```

Expose COREID, SEND, RECV, TRYSEND, TRYRECV, PIPESTAT, SIGNAL, WAIT, XCHG and CAS, plus interrupt controls as appropriate. Try-receive should distinguish success from the value zero. Atomic compare-exchange API must document expected-value update and ordering. Provide safe wrappers for passing shared DRAM pointers and waiting for DMA to finish before publishing a completed buffer.

Optional section annotations such as:
```cpp
[[fm16::vram]] const uint8_t boat_sprite[] = { /* asset bytes */ };
[[fm16::aram]] const int8_t explosion_pcm[] = { /* sample bytes */ };
```
are shorthand for link placement/preload, not a promise that guest C++ can directly dereference peripheral memory. Compiler or linker can initially accomplish this with section directives/embedded binaries. Freeze a supported syntax later.

**Acceptance:** C program and freestanding C++ class-based program boot from a disk; verify 16-/32-bit arithmetic, function calls and pointer access, constant/program reads, initialized/uninitialized data, global constructors as supported, and dual-core producer/consumer behavior in both optimized and debug builds. Compare optimized code/intrinsics with assembly reference tests. Regression-test ABI and pointer boundaries.

## 5. FurySDK: graphics assets

| Tool | Capability |
|---|---|
| furyimg | Decode PNG/BMP and optionally other input formats; convert to 4-bit indexed, 8-bit indexed, RGB565 |
| furypal | Extract/optimize shared RGB565 palettes; lock reserved entries and export palette tables |
| furysprite | Slice sprite sheets, crop/normalize frames, package native pixel data and sprite descriptors |
| furytile | Extract unique 8×8/16×16 tiles; detect duplicates and flipped equivalents; build tile atlas/map |
| furylut | Generate exactly 65,536-byte indexed-color pixel combiner tables |
| furyfont | Build fixed-size native bitmap fonts/glyph maps |
| furyanim | Package animation frames, timing, loops and frame references |

Image options: crop, resize, one transparent index where supported, palette remapping, palette reuse and locking, deterministic quantization, optional ordered Bayer dithering/Floyd–Steinberg/no dither. Convert to the canonical native packed pixel ordering and RGB565 endianness. Preview the actual limited palette, not an RGB approximation. Do not create a separate palette for every sprite in a shared-palette scene unless intentionally supported.

Example commands (proposed CLI syntax):

```sh
furypal assets/reef.png --colors 256 --output reef.pal
furyimg assets/reef.png --format indexed8 --palette reef.pal --dither bayer4 --output reef.img
furytile assets/islands.png --tile 16x16 --palette reef.pal --dedup-flips --output islands.tiles
furylut --palette reef.pal --operation alpha --opacity 0.5 --output translucent.lut
```

The LUT tool should generate a complete table at index `(source_index << 8) | destination_index` where each result is an 8-bit palette index. Support alpha, add, multiply, shadow, fog, desaturation, palette remap, saturating arithmetic, explicit table values and safe custom expressions later. For palette-aware operations, map computed color to the closest available RGB565 palette entry with documented consistent distance/tie-break. Handle transparent keys in coordination with the actual combiner/blitter. Outputs must be exactly 64 KiB, directly DMA-loadable. Run golden tests for every source/destination pair for identity and arithmetic effects.

Reports include output size, palette usage, transparency and VRAM estimate. Tile tool reports unique tile count and savings. All assets support a raw hardware-ready representation plus optional versioned metadata container/sidecar for width, stride, format, frame, palette and offsets; toolchain resolves metadata to native descriptors rather than requiring an unnecessary runtime parser.

**Acceptance:** round-trip known pixel colors and nibble ordering, atlas and flipped tile tests, all LUT entries verified, preview exposed through shared Prism core, native display demo using tool-generated art. For REEF, test a reef tile atlas, animated boat sprite, fish/shark sprites and water/lighting LUTs.

## 6. FurySDK: audio and music

| Tool | Capability |
|---|---|
| furyaudio | Convert WAV/AIFF initially; optional FLAC/OGG/MP3 input later |
| furymidi | Translate MIDI timing, notes, supported controllers and patch mapping into native Clover sequence events |
| cloverpatch | Build/validate/inspect native instrument definitions |
| cloverplay | Headless/interactive host preview using the same deterministic Clover engine as emulator |
| clovertrack / CloverTracker | Host tracker/patch editor later; native tracker is a separate FM-16 application |

### PCM converter

Convert source audio to mono, signed 8-bit PCM at 22,050 Hz (one byte per sample, 22,050 bytes per second). Use a documented channel fold-down, anti-alias filtering for resampling, optional DC removal, silence trim, normalization with peak/headroom choice, optional deterministic quantization dither and intentional crushing. Do not normalize or trim unless explicitly requested or clearly documented defaults. Preserve original input. Loop points defined in destination sample offsets; convert metadata after resampling, validate start < end <= length. Raw PCM can DMA directly into ARAM; optional sidecar/container stores sample tuning, rate, length and loop metadata. Distinguish PCM asset quantization from Clover's output DAC quantization.

```sh
furyaudio assets/explosion.wav --rate 22050 --channels mono --bits 8 --normalize --dither --output explosion.pcm
furyaudio assets/music.aiff --rate 22050 --channels mono --bits 8 --output music.pcm
```

Report raw bytes, duration and percentage of total ARAM and chosen sample workspace. Do not make a long sample inaccessible simply to fit 128 KiB: provide optional chunked/stream-ready assets and warn when a full sample exceeds the allocated resident region. Preserve boundary continuity.

### Musical toolchain

- Native sequence converter maps tempo and delta times into Clover sample ticks; document rounding and unsupported controllers, pitch ranges, four-voice allocation and optional per-voice reservations for sound effects. Never pretend arbitrary General MIDI arrangements can play unchanged with four voices.
- Patch tool handles oscillator waveforms/tuning/mix, ring modulation, hard sync, resonant filter, ADSR/LFO, drive/downsampling, pan and one effect slot. Match actual emulated register/patch formats.
- Host preview must reuse the core Clover implementation or precisely identical fixed-point algorithm/limits. Avoid an unrelated host synthesizer that sounds different from guest playback. Preview can export rendered WAV (host listening/reference output, not original guest PCM asset).
- Host CloverTracker exposes four tracks/voices, instrument editor, sample/loop editor, note/pattern/sequence editing, mixer/effect usage and ARAM budget. Later consider standalone AU/VST integration as optional creative project, not SDK prerequisite.

**Acceptance:** deterministic known WAV/AIFF fixture conversion, clipping/mono/loop metadata tests, sample and sequence replay inside guest, same Clover canonical sample stream from preview and emulator for identical configuration/state. Include example instrument bank, startup chime patch and a short REEF soundtrack sketch/demo.

## 7. FuryDisk, executable packaging and project builds

| Tool | Capability |
|---|---|
| furydisk | Create/format, list, add/extract/delete, mkdir, inspect and build disk from directory |
| furypack | Write/inspect segmented executable, validate load and zero-fill regions |
| furycheck | Verify filesystem allocation chains, directories, bounds, executable consistency |
| furyboot | Set/verify boot file if filesystem supports configurable boot target |
| furysave | Export/import save files; preserve/merge writable overlays only through documented operations |

Follow the actual FuryFS and executable definitions. Raw disk image capacity exactly 32 MiB, sectors of 512 bytes. Do not invent a host FAT filesystem format if the guest uses FuryFS. Never pass a malformed image into boot by bypassing validation. Existing disk edits should use safe writes/atomic replacement where possible; avoid overwriting disk sources unexpectedly.

```sh
furydisk create reef.f32
furydisk mkdir reef.f32 /AUDIO
furydisk add reef.f32 boot.exe /BOOT.EXE
furydisk add reef.f32 music.seq /AUDIO/MUSIC.SEQ
furydisk list reef.f32
furydisk info reef.f32

# Reproducible image construction from host staging tree
furydisk build ./disk_contents reef.f32
furycheck reef.f32
```

Use canonical file ordering and timestamps (configurable reproducible epoch), report used/free disk bytes and verify boot image and segment destinations. Keep savegames separate from clean release builds; support extracting and restoring saves or configured emulator copy-on-write overlay. Test guest-write/host-read and host-build/guest-read round trips.

### furybuild

Provide a project manifest and one-command build wrapper for the SDK, after core tools work. Proposed TOML:

```toml
[project]
name = "REEF"
version = "1.0"

[program]
entry = "main"
sources = ["src/*.cpp"]

[graphics]
mode = "640x400-indexed"
palette = "assets/reef.pal"

[[asset]]
source = "assets/boat.png"
type = "sprite"
destination = "VRAM"

[[asset]]
source = "assets/waves.wav"
type = "pcm"
destination = "ARAM"

[[asset]]
source = "assets/lighting.lut"
type = "combiner"
destination = "LUT"

[disk]
output = "reef.f32"
boot = "BOOT.EXE"
```

Commands proposed: `furybuild build`, `furybuild clean`, `furybuild test`, `furybuild run`. Initial builds may call assembler without C++ compiler. Manifest distinguishes preload segments from streamed disk assets and writable save area. Build graph converts only changed inputs where practical, links, packages, budgets, builds disk image, and optionally boots emulator. Do not place every asset into memory just because it appears in the manifest. Build failures are actionable errors, no silent oversized assets.

## 8. Debugging, profiling and memory analysis

Implement `furybudget` as a static checker/report tool over executable, linker symbols, asset manifest and disk. Report region capacity, occupied ranges, gaps, zero-fill, configured stacks/heaps/framebuffers/effect workspace and streamed versus resident resources. Link and pack errors for real overlaps and out-of-bounds segments; estimates of runtime allocations must be labeled estimates. Separately report disk capacity and expected streaming data rates.

Example indicative report:
```text
REEF — resident memory budget
PRAM   180 / 256 KiB    76 KiB free
DRAM   160 / 256 KiB    96 KiB free
VRAM   884 / 1024 KiB  140 KiB free
ARAM   112 / 128 KiB    16 KiB free
LUT     64 / 64 KiB      0 KiB free
```

`furydbg`: inspect/step both cores, registers, symbolized disassembly, stacks, flags, interrupts, breakpoints/watchpoints, pipe FIFOs and waits, DMA descriptors/progress, separate memory regions, Prism framebuffers/palette/sprites/LUT, Clover voice state and sample output, disk activity. Stepping a selected core still advances whole machine including independent devices. Debugger peeks must not mutate guest I/O registers; log deliberate writes.

`furyprof`: per-core retired instructions/virtual cycles, stall reason and bus arbitration, pipe occupancy, DMA throughput/completion latency, Prism command/VRAM utilization and per-frame metrics, audio memory usage/underruns, disk seek/transfer time. Attribute to virtual timing rather than host CPU wall time. Export CSV/JSON trace or summary for native workload comparisons. Use deterministic event trace/replay and snapshot facilities from emulator, not independent CPU simulation.

**Acceptance:** demonstrate pipeline on a native game that uses both CPUs, asynchronous transfers and graphics; profiler correctly identifies an induced bus contention or full FIFO; deterministic trace replay, hardware capacity errors caught before disk packaging.

## 9. FuryStudio: optional graphical host suite

Build after the underlying command-line tools/libraries work. Desktop Mac first; portable UI preferred. Bundle native libraries and package self-contained macOS app for use on other Macs. Use the same formats and common code; no hidden proprietary asset format. The GUI should orchestrate the CLI or call its shared libraries, so automated builds can produce assets without interactive GUI.

| Editor/view | Capabilities |
|---|---|
| Palette | Lock/reorder/edit 256 RGB565 colors, preview conversions |
| Sprite/animation | Pixel drawing, frame playback, hotspots, transparent index, export |
| Tile/map | Atlas, tile placement, layer/scroll preview, deduplication |
| Combiner | Set LUT operation, preview source/destination blends, edit/export table |
| PCM | Waveform, crop, resample, loop points, ARAM cost |
| Clover | Patch editing, live identical emulation, four-voice patterns/sequences |
| Disk | Browse image, add/extract files, boot configuration, safety checks |
| CPU/Memory | Visual debugger, symbols, hardware registers and activity |
| Budget/Profiler | Region occupancy and measured virtual performance |

Prioritize palette/asset preview and Clover patch editor first if/when desired by project owner; graphical coverage is not a prerequisite for initial SDK. Optional host packaging/distribution signing separate from core build.

## 10. Native software running under FuryOS

All native utilities must be assembled or compiled into genuine FM-16 instructions, packaged into bootable or launchable executable files, and loaded through the existing native FuryOS ROM/file/segment interfaces. They use the actual Prism, Clover, Gemini-16, disk and FuryLink registers/services. They must not require host implementation shortcuts. Where native applications require filesystem or peripheral services not yet implemented, defer them until dependency is available.

| Application | Minimum viable functionality | Dependencies / priority |
|---|---|---|
| System Diagnostics | CPU, instruction/pipe, RAM, DMA, IRQ, Prism, Clover, disk and expansion tests; concise on-screen pass/fail; optional log to disk | Assembler + bootable disk; P0 |
| FuryBenchmark | Repeatable CPU/multicore/pipe and bus/graphics/audio/streaming tasks with timing reports | Virtual timers/profiler; P1 |
| Disk Manager | Mouse-driven or simple text file browse, copy, rename, delete with confirmation, properties, format with confirmation | FuryFS writes, input, font; P1 |
| FuryEdit | Plain-text editor with keyboard navigation, line numbers, open/save | Native filesystem and console; P2 |
| CloverTracker | Four-track pattern editor, synth patch parameters, import/play sample, sequence playback/save; optional note entry on keyboard | Full Clover + native input/FS; P2 |
| Prism Paint | Shared palette indexed bitmap drawing; pencil/line/fill, undo within budget, save/export native image | Prism mouse/UI, native image format; P2 |
| FuryTerminal | Serial/modem terminal, basic ANSI-style text, configurable baud and device state | FuryLink virtual serial/modem; P3 |
| FuryCalc | Integer/fixed-point calculator; scientific functions later | Native arithmetic/UI; P3 |
| FuryBASIC | Interactive language/program storage, basic graphics/sound, joystick input | Compiler optional, interpreter, FS; P3 |
| Native game demos | Animated sprite, sprite/tile/combiner demo, Clover music demo, dual-core simulation, disk streaming/save | Milestone-specific; P0–P1 |

Potential integration demonstration: REEF, an original tropical fishing adventure for FM-16. A tiny vertical slice (skiff movement, fish, one enemy, simple tilemap/island, Clover soundtrack and persistent high score) is sufficient. Do not let the complete game delay SDK validation. It is an original demonstration and must not copy existing games' assets, maps, text or interface.

Native apps should preserve system resource ownership; on exit use documented FuryOS return/reset behavior. Handle missing/wrong peripheral, disk full, read-only media, ejection and invalid input gracefully. For diagnostic/benchmark reports, distinguish unimplemented optional hardware from failed baseline feature. Destructive disk tests require a disposable test image or explicit confirmation. No host device or filesystem access beyond configured emulated interfaces.

## 11. Delivery order and dependency milestones

| Milestone | Work | Exit gate |
|---|---|---|
| M0 — Inventory & contracts | Inspect current emulator repo, consolidate ISA/MMIO/formats and shared SDK library, regression tests | One canonical definition; no duplicate tools |
| M1 — Assemble and boot | furyasm, furydis, linker/pack, basic image builder and native diagnostics | Native ROM/guest can load executable from FuryDisk and report results |
| M2 — Debug/storage | Debugger baseline, furydump, complete furydisk/furycheck, save persistence | Inspect trace/segments, build/read/write disk round-trip |
| M3 — Graphics pipeline | furyimg, furypal, furysprite/furytile, furylut, furyfont/animations | Native demo renders tool-generated assets and uses dedicated LUT |
| M4 — Clover pipeline | furyaudio, cloverpatch, furymidi, cloverplay | Mono 8-bit/22,050 Hz asset and native sequence play correctly and identically to preview |
| M5 — Native compiler | ABI design can start earlier in parallel; freestanding C/C++ backend/runtime, headers/intrinsics, linker integration | Optimized native C++ dual-core example boots, sends messages and uses devices |
| M6 — Build and profiling | furybuild, furybudget, furyprof, polished native diagnostic and benchmark suites | Reproducible project-to-disk build with capacity checks and measured virtual performance |
| M7 — Native applications | Disk Manager, FuryEdit, CloverTracker, Prism Paint and subsequent utilities | Each application boots from disk and saves/loads where applicable |
| M8 — FuryStudio/expansion | Graphical editor suite; later modem terminal and peripheral tools, BASIC, optional plugins | Shared SDK formats, host tools and native apps remain interoperable |

M0–M4 are initial priority; they can overlap compatible emulator milestones. Explore compiler backend feasibility early but do not block basic assembly-based development. M7 and M8 can proceed selectively when requested; no need to implement all native or graphical tools at once. Update milestones based on actual emulator progress rather than treating the list as a fixed schedule.

## 12. Development workflow

See [Contributing](../CONTRIBUTING.md) for native tests and compatibility checks.

## 13. Completion standard

The software ecosystem is successful when a developer can build an original FM-16 game using native C++ and/or assembly, prepare all graphics and Clover audio through command-line utilities, inspect the memory budget, produce a bootable FuryDisk image, run and debug it in the emulator, exercise both cores and asynchronous DMA, and persist a savegame to disk.

The more ambitious goal is that the machine also becomes a creative workstation in its own right: users can draw artwork in Prism Paint, compose music in native CloverTracker, edit files with FuryEdit, and reuse those assets within native software — all with the genuine constraints and personality of the FM-16.

## 14. Implementation inventory · 2026-12-20

See the [FurySDK guide](FurySDK.md) for runnable commands, controls and example outputs. Decisions 019–028 cover executable packaging, objects, contiguous resources, Clover patches, project files, shared address ranges and CloverTracker. Decisions 034–036 extend the [native loader and guest ABI](FuryOS.md), peripheral controls and debugging.

| Area | Implemented and exercised | Remaining scope |
|---|---|---|
| M0 contracts | The registry supplies opcodes, MMIO, memory ranges and boot IDs. Tests enumerate all 65,536 first words, reassemble legal forms and round-trip the complete ROM. | Independent cross-host checks and broader fault conformance. |
| M1 assemble and boot | FuryASM, FuryDis, FuryLD, FuryPack and the disk builder share the existing ISA and executable layout. Two linked modules boot through FuryOS. A maximum-size test loads all five regions. | Source-level line maps, richer relocations and any future general loader work. |
| M1 diagnostics | [Diagnostics](diagnostics.png) tests arithmetic, atomic DRAM operations, both cores, pipes, disk DMA, VRAM, Prism and Clover clocks, timer events and optional loopbacks. Ejection reaches a guest failure. The interrupt test ROM covers actual IRQ delivery. | INT 2 installs application handlers. Broader timing conformance remains ongoing. |
| M2 storage | The SDK checks the flat FAT and directory, builds contiguous multi-cluster resources and can list, extract, add, delete or replace files on copies. Orbit verifies guest write, host extract and restore. | Native services support directories, chains, timestamps and file operations. Host edits remain flat. |
| M2 debugging | FuryDbg supports symbol stops, bounded whole-machine stepping, change watches, non-MMIO peeks, device state and JSON counters. FuryPack provides PRAM listings and preload budgets. | Snapshots, register stops, bus counters and a Mac inspector are available. Source-level disassembly remains open. |
| M3 Prism | Image, palette, sprite, tile and LUT tools feed [Tidepool](tidepool.png). Tidepool streams all 65,536 LUT bytes and 64,000 scene bytes, submits COMBINE and coordinates both cores and DMA for animation. | Indexed PNG decoding, dithering, cropping, animation and font tools. |
| M4 Clover | WAV/AIFF conversion, [multimode filtering, modulation, programmable presets, allocation, loops and effects](Clover.md), four-channel monophonic MIDI translation, register patches, native preview and emulator WAV capture. The preview matches a separate boot sample for sample. | Broader controller support, loop metadata import, richer patch editing and compression formats. |
| M5 compiler | [FuryCC and FuryC++](FuryCC.md) boot C and C++17 examples via Clang IR, FuryASM and the experimental near ABI. Both optimization levels exercise startup, pointers, integer arithmetic, constructors and hardware pipes. A C demo drives Prism via DMA. | Far data, additional IR operations, wider arithmetic, library support, linking and atomic intrinsics. |
| M6 projects and measurements | FuryBuild builds and tests assembly manifests. CMake tracks Tidepool conversions. [FuryBenchmark](benchmark.png) measures six guest workloads. | General asset graph in FuryBuild, runtime allocation accounting, bus arbitration and frame-level metrics. |
| M7 native applications | [CloverSampler](audio/CloverSampler.md) monitors live FuryLink input, records up to two seconds, trims, previews and saves a selection. [CloverTracker under FuryOS](FuryStudio.md#native-clovertracker-on-fm-16) auditions and writes notes, edits oscillators, envelopes, modulation and effects, plays imported samples with loop markers, loops songs and saves to a writable copy. [PrismPaint, Art Studio and System Desk](studio/12-Native.md) cover painting, palette changes, animation, maps, LUT, root files, memory and timing. | Native pattern management, direct WAV import, larger maps and broader system inspection. |
| M8 FuryStudio tools | The [Mac suite](FuryStudio.md) includes PrismPaint, palette, sprite animation, two-layer tile maps, combiner, PCM, disk, CPU/memory and budget/profile views. Native asset exports are compared against Tidepool CLI fixtures. | Resizable maps, more pixel formats in the UI and editing hierarchical disk copies. |
| M8 FuryStudio | [CloverTracker](FuryStudio.md) on macOS edits four synth voices and up to eight patterns. It imports WAV/AIFF and CloverSampler disks, trims PCM, sets loop points, saves instruments, edits modulation and per-voice effects, offers live piano audition, exchanges editable disks with the guest and exports native sequences, patches, WAV and playback disks. | Visual score automation, MIDI import and distribution packaging. |

Guest file services now support named reads and writes. Keep fixed-LBA demos compatible. Host edits on hierarchical volumes and recovery from interrupted multi-file saves remain open.
