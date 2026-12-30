# Building FM-16

Run commands from the repository root. Source assets are included in ordinary Git. Use a fresh build directory when changing generators.

## Windows x64

Install Visual Studio 2022 or newer with Desktop development with C++, the Windows SDK and C++ CMake tools for Windows. Use an x64 Native Tools Command Prompt with Python 3.9+, CMake 3.20+ and Ninja on PATH. If CMake or Ninja is missing, run `python -m pip install cmake ninja` in a virtual environment.

```bat
cmake --preset windows
cmake --build --preset windows --parallel 4
ctest --preset windows -j4
build\FM-16.exe
```

Keep `furyos.bin` beside `FM-16.exe`. The Win32 app supports keyboard, mouse, video, stereo output and four virtual FuryLink devices. Native FuryStudio, host capture and the graphical debugger remain Mac-only.

| Shortcut | Action |
|---|---|
| Ctrl+O | Mount Disk (read-only) |
| Ctrl+Shift+O | Mount Disk (Writable) |
| Ctrl+N | Create and mount a blank 32 MiB FuryFS disk without restarting |
| Ctrl+E | Unmount Disk |
| Ctrl+R | Reboot with the current disk and write permission |
| Ctrl+P | Pause or resume |

Mounting or unmounting a disk leaves the current program and pause state intact. To start a mounted boot disk, type `DISKLOAD` at the FuryOS prompt and press Enter, or choose **Reboot**. A disk present during startup follows the normal boot sequence.

Choose **Hardware → FuryLink 1–4** to install, replace or remove a [virtual device](docs/peripherals.md). Each slot works independently. Hot-plugging leaves the machine running. Reboot keeps the installed devices and lets FuryOS count them again. For a quick test, select **Ethernet** in any slot, mount `build\FuryNet.f32` and press **Ctrl+R** to run the offline echo test.

Keep writable copies outside `build\`. A guest can overwrite any sector. Use an unused filename for a blank disk. Wait for guest saves to finish. Completed writes are saved through a temporary file on eject, disk replacement, restart and normal close. If saving fails, the disk stays mounted for a retry. Avoid editing a mounted disk elsewhere or forcing the app to quit.

For [Reef](demos/reef/README.md#build), run `python demos/reef/windows.py --check` with Python 3.14. Windows CI includes Reef in the downloadable ZIP.

Use `build\furydbg.exe` for debugging. For a headless boot check, run

```bat
build\fm16.exe build\furyos.bin 48000000 --disk build\Diagnostics.f32
```

Look for Core 0 R7 equal to `600d` and zero faults on both cores. CTest also runs `windows_boot`, which creates a hidden Win32 window, boots Diagnostics, draws to a bitmap and checks keyboard input, blank disks, Orbit score persistence and save retries. It does not test physical audio output. For SDK commands below use `python` in place of `python3` if needed.

## Build and launch on macOS

Install CMake 3.20 or later, Python 3.9 or later and a C++20 compiler. On macOS use Apple command line tools with a modern SDK. The standard build uses the Python standard library.

```sh
cmake --preset release
cmake --build --preset release --parallel 4
ctest --preset release
open build/FM-16.app
```

Use the repository's `build/` directory for all current outputs. The release preset updates the emulator, FuryOS ROM, guest disks, CLI binaries and both Mac apps together. After editing source, rerun the build command. For checks that need an isolated CMake cache or sanitizer flags, use a temporary subdirectory inside `build/` and remove it after verification. Keep personal recordings and writable disks outside the build tree.

The last command is Mac-only. The bundle includes the ROM. The Orbit, CloverTracker and CloverSampler disks are in `build/`. The native window shows only the guest display. Use the menu bar for host controls.

## Raspberry Pi image

`python3 pi/build.py` builds FM-16 OS, a bootable microSD image for Raspberry Pi 3, 4 and 5. It needs `brew install zig mtools` in addition to the macOS prerequisites. See [FM-16 OS](pi/README.md#build).

## Optional components

The compiler test is enabled when Clang can emit MSP430 LLVM IR. See [FuryCC](docs/FuryCC.md). [Reef](demos/reef/README.md#build) is a separate build that also requires Pillow and NumPy. It is absent from the default disk set.

[PRISM — Beyond the Horizon](demos/prism3d/README.md) builds with the emulator. [LOW VISIBILITY](demos/low_visibility/README.md) uses Python 3.10+ and a Clang with MSP430 LLVM IR support. Run `python3 demos/low_visibility/build.py` and `python3 demos/low_visibility/checks.py`. On Windows use `python` and set `CLANG` to the path to clang.exe. If you built Reef with the Windows helper, you can reuse `build\llvm\bin\clang.exe`. Both GitHub Actions builds include the two disks.

## First boot and controls

After building, choose **Disk → Mount FuryDisk…** (⌘O) and select a `.f32` image from `build/`. The Disk menu shows the mounted filename. For saves, first copy the image outside `build/`, then mount that copy with **Allow guest writes to this image** enabled. Press **⌘R** to boot and **⌘E** to unmount.

**[FuryDesk](demos/furydesk/README.md)** boots from `build/FuryDesk.f32`. Use the current emulator and `build/furyos.bin` for confirmed writes. Earlier FuryOS 2.1 ROMs keep FuryDesk read-only. Open **Terminal** and type `TYPE GUIDE.TXT` for the on-disk guide. The release target `furydesk_system` packages `FuryDesk.f256` and `FuryDesk.f32` in [the system and recovery kit](docs/FuryDesk_Install.md) at `build/FuryDeskSystem.zip`. Run `python3 demos/furydesk/system.py build --install MyDesk.f256` to create a checked working HD at an unused path. The bundled ROM supports [direct launch and return](demos/furydesk/README.md#launch-a-program). Press F4 to save desktop preferences on a writable system disk. Press F5 for the calculator and F6 for Quick Help.

**[FuryDesk SDK](sdk/furydesk/README.md)** ships as `build/FuryDeskSDK.zip`. The release build also produces `build/DeskCalc.exe` and the standalone `build/DeskCalc.f32`. Use `cmake --build --preset release --target furydesk_sdk deskcalc furydesk` to rebuild these targets.

**[Splashdown](docs/Splashdown.md)** runs the original text adventure on Gemini-16. Boot a writable copy of `build/Splashdown.f32`. The title includes the illustrated manual. Use `SAVE` and `RESTORE` for four game slots.

**PrismPaint** runs in FuryStudio (Command-0) and on the FM-16. Boot a writable copy of `build/PrismPaint.f32`. Press H for help or Esc to reach FuryOS. Enter `RUN STUDIO.EXE` for animation, maps and LUT editing or `RUN SYSTEM.EXE` for disk, memory and timing tools. [Painting](docs/studio/11-PrismPaint.md) · [Native tools](docs/studio/12-Native.md)

**[FuryCC and FuryC++](docs/FuryCC.md)** compile a freestanding subset of C and C++ into native Gemini-16 programs. Try the [examples](demos/compiler/).

**FuryStudio for Mac** includes palette, sprite, tile map, lookup table, PCM and disk tools alongside CloverTracker, a visual debugger and a profiler. Open `build/FuryStudio.app` and use the **Tools** menu. See the [illustrated user guide](docs/studio/FuryStudio.pdf) or [individual tool guides](docs/FuryStudio.md).

[CloverTracker](docs/FuryStudio.md) runs on the Mac and under FuryOS. Run `open build/FuryStudio.app` or boot `build/CloverTracker.f32` in FM-16. Hold **N** to audition A4. Press **Tab** to write notes or **Space** to hear the bundled [Moonrise](docs/audio/moonrise.wav) project.

For sampled audio and per-voice effects, choose **File → Open Undertow Sampler Demo** in FuryStudio and press **Space**. [Hear the guest render](docs/audio/undertow.wav) or [load your own sample](docs/FuryStudio.md#play-a-sample).

Try **File → Open Firefly Demo** to hear [Firefly](docs/audio/firefly.wav) with a looped pluck, filter envelope and pulse-width modulation. Clover mixes to a 12-bit stereo DAC at 22,050 Hz. Emulator and tracker WAV captures preserve the filtered signal in 16-bit stereo. Select the filter in **Hardware → Clover Output Filter**. [Measurements and register details](docs/Clover.md) cover the default 8 kHz filter and bypass.

[CloverSampler](docs/audio/CloverSampler.md) records a selected Mac input through a plug-in FuryLink Mono Sampler. Boot `build/CloverSampler.f32` read-only, then choose **Hardware → FuryLink 1 → Install Mono Sampler…**. Watch the live input meter. **M** toggles monitoring, **R** records and **Space** finishes. Trim with **Q/W** and **A/D**, preview with **P**, then choose **Disk → Mount Empty Disk…** without restarting. Press **S**, type a name and press **Return** to save a new PCM file.

[FuryLink peripherals](docs/peripherals.md) include five boot disks in `build/`.
Dial ATDT1 in FuryTerminal, print from FuryEdit with F1, preview a scan
in FuryScan, take a still or record a two-second clip in FuryCamera,
or check the offline LAN with FuryNet. Install cards under Hardware →
FuryLink 1–4. Use a writable copy of a disk outside the build directory
for anything you want to keep.

**Disk → Mount Empty Disk…** creates a new 32 MiB FuryFS image and mounts it writable. Choose a new filename outside `build/`. Type `HELP` at the FuryOS prompt for the full command list.

**Keyboard → F1** through **F12** sends a single function-key press and release to the FM-16. Use this menu when macOS uses the top row for system controls. In FuryEdit, choose **F1** to print, **F2** to save as a new file or **F3** to open one.

At power-on, FuryOS counts 1,664 KiB alongside the fanfare. It spot-checks one word in each 16 KiB block of program, data, video and audio RAM. Press Esc to finish without waiting for the animation. Hold Shift at restart to stay at the prompt even with a boot disk mounted.

1. Mount `build/Orbit.f32` with **Disk → Mount FuryDisk…**. Type `DISKLOAD` and press Return at the prompt, or use **FM-16 → Restart FM-16** (⌘R). Insertion alone leaves the monitor running.
2. Fly the cyan square over either star and hold fire. Each capture switches the sky and moves the stars. Move with WASD or keypad 1–9 around 5. Keypad 0, 5, decimal and Enter map to actions A–D. Space fires. Holding a mouse button positions the square at the cursor and fires.
3. To save a high score, copy `build/Orbit.f32` outside the build tree, choose **Disk → Mount FuryDisk…** (⌘O) and enable guest writes for that copy. Use a trusted image. A guest can write any sector on writable media. Completed sectors stay in memory until unmount, replacement or normal shutdown, when the app writes the image atomically. A forced quit can lose changes.
4. Choose **Disk → Unmount Disk** (⌘E) and restart to return to the monitor. **Hardware → FuryLink 1–4** installs or removes [virtual devices](docs/peripherals.md). The next boot reports the installed count. **FM-16 → Shut Down FM-16** (⌘Q) exits.
5. Mount `build/Diagnostics.f32` and restart for a native hardware check. The guest prints its result via INT 0 and exits through INT 1. Type `RUN` to repeat it without restarting.
6. Mount `build/Tidepool.f32` and restart. Move the skiff with A/D, the left and right arrow keys or keypad 4/6. [Hear the guest audio](docs/audio/tidepool.wav).
7. Mount `build/benchmark/disk.f32` for [FuryBenchmark](docs/benchmark.png). The numbers are elapsed Clover sample intervals at 22,050 Hz.

See the [FuryOS monitor and programming reference](docs/FuryOS.md). Use `RUN NAME` to launch a file, `RUN` to reload the last program from the same disk, and `HELP FILES` for directory and file commands. Its uppercase ASCII console scrolls the whole screen, including the spectrum bar, up one text row when output reaches the bottom. The app maps the pointer to the 640×400 screen at any window size and delivers relative motion to the guest. When the automatic hardware cursor is enabled, the Mac pointer is hidden only over the active display. Command shortcuts stay with macOS.

During DISKLOAD, look in the bottom right for the [rotating disk](docs/prism-disk.gif). Orbit takes about 129 ms to load, barely one 125 ms animation step. The ROM keeps the indicator on across all segments and clears it immediately at handoff.

[Preview all 15 Prism animations in ROM](docs/prism-indicators.gif). IDs 1–D select the standard icons. E has artwork but remains reserved and invisible. F starts with a twinkling star that guests can replace. ID 0 disables the indicator.

Try `DIR` with no disk mounted to hear the [ring-modulated error cue](firmware/buzz.inc). A normal start without a disk plays only the fanfare.

The [startup fanfare](firmware/chime.inc) plays F major, G major and C major through Clover. The [decision log](docs/Decisions.md#013--three-chord-startup-fanfare) records its timing and ROM cost.

## Headless development

```sh
python3 sdk/furyasm.py tests/basic.asm build/example.bin
python3 sdk/furyasm.py -d build/example.bin 0xf00000
build/fm16 build/example.bin 1000 --trace build/basic.trace
python3 sdk/disk.py demos/diagnostic.asm build/check.f32
build/fm16 build/furyos.bin 48000000 --disk build/check.f32
build/fm16 build/furyos.bin 54400000 --disk build/Orbit.f32 --replay demos/orbit.events --frame build/orbit.ppm
```

The first binary argument is always a ROM. Boot PRAM applications from a disk. The CLI mounts read-only by default. Use `--save-copy new.f32` to export guest writes to a separate file. Ticks are 24 MHz, 400000 per frame. Register output is hex. The trace uses decimal tick, operation, core or channel, address and value. The last two columns for vector events are PC and vector index. Trace files grow quickly.

Replay rows are whitespace-separated decimal values in tick order. Use `tick key code pressed`, `tick mouse dx dy buttons`, `tick joy port bits` or `tick link slot attached`. See [Orbit input](demos/orbit.events). A value copy of Machine captures current controller state and queued input for in-process tests. Keep tracing disabled when copying to avoid sharing an output stream.

FuryASM has comma-separated operands, labels, expressions, relative branches, .S signed operations, .equ, .include, .incbin, .org, .byte, .word and .string. Strings do not append NUL. Use .section ROM for firmware and PRAM for applications. The flat assembler emits a binary and symbol map for one section. The disk builder combines PRAM, DRAM, VRAM, ARAM and LUT sections into an executable. Optional NAME=source.asm arguments and repeatable `--raw NAME=file` options add contiguous resource files. See [the build rules](CMakeLists.txt) for Orbit's layout.

The [registry](spec/contract.py) drives FuryASM, disassembly, C++ opcode formats, MMIO symbols, [generated reference](docs/Reference.md) and opcode coverage. After a deliberate registry change build the contract target and copy build/Reference.md to docs/Reference.md. Regenerate the ROM artwork with `python3 firmware/resources.py firmware/assets.inc`. Record changes in the [decision log](docs/Decisions.md).

## Pack and inspect a native program

The original one-step disk command still works. To inspect the intermediate executable or reuse it in a disk build, run these commands from the project root after building.

```sh
python3 sdk/furypack.py pack demos/diagnostic.asm build/BOOT.EXE
python3 sdk/furypack.py inspect build/BOOT.EXE
python3 sdk/disk.py --exe build/BOOT.EXE build/check.f32
python3 sdk/furypack.py inspect --disk --json build/check.f32
build/fm16 build/furyos.bin 48000000 --disk build/check.f32
```

A successful diagnostic leaves Core 0 R7 at `600d`. Both fault fields should be zero. The inspector reports executable-relative byte offsets, global DMA addresses and padded resident sizes. Disk inspection covers the superblock, root and boot FAT links, first directory entry and executable. Add `--budget` to check all flat resource allocations and report preload capacity. The packer and disk builder replace their output after validation. Choose a fresh path to preserve an existing disk or save.

## SDK verification

```sh
python3 sdk/furybuild.py test demos/diagnostic.json -o build/my-check
python3 sdk/furybuild.py test demos/benchmark/project.json -o build/my-benchmark
python3 sdk/furydisk.py list build/Tidepool.f32
python3 sdk/furypack.py inspect --disk --budget build/Tidepool.f32
build/furydbg --help
```

See the [roadmap inventory](docs/FM-16_Software_and_SDK_Roadmap.md#14-implementation-inventory--2026-12-20) for milestone coverage and remaining work.

## Verification and limits

The guest and device suites exercise arithmetic and traps, nested INT, FIFO blocking and interrupt restart, shared RAM publication, contended CAS, four asynchronous transfers, scanout and drawing, all 65536 LUT addresses, clock and audio repeatability, replay across a mid-DMA machine copy, disk protection and boot, game saves and hot removal. On a logged-in Mac run `cmake --build build --target mac-smoke` to capture build/boot.png, drive native menus and keypad events and test saving through a temporary image.

This is an early prototype. The following work remains before baseline acceptance.

- **Machine and tools** — The Mac Debug menu includes the machine inspector, pause, core stepping and control recording. FuryDbg supports persistent snapshots and register conditions. Cross-host comparison and stable SDK packaging remain open.
- **FuryOS and storage** — The ROM supports chained files and directories, native writes, partial sectors, zero-fill and nonzero entries. The [file ABI](docs/FuryOS.md) has one handle and a 127-sector executable limit. Host editing commands still target the flat SDK profile.
- **Prism** — Six display modes are available. Drawing commands address bytes. The 15 activity animations occupy 7.5 KiB of system ROM. Boot [Prism.f32](tests/prism.asm) to see affine sprites, a banked tilemap and per-line palette and matrix commands. See [decision 033](docs/Decisions.md#033--prism-scanout-layers-and-drawing-extensions).
- **Clover** — The boot sequence and four voices run in the guest machine. The [extended voice and sequencer controls](docs/Clover.md) include a 128-slot program bank. Clover reserves ARAM bursts and commits effect writes in individual slots. Subjective listening tests remain open.
- **FuryLink and host** — Loopback, Mono Sampler, serial modem, printer, scanner, camera and Ethernet are available. IRQ masks and DMA controls are per port. The Hardware menu can route the keypad to joystick 2. Physical controller and capture testing, signing and validation on other operating systems remain open.

## Local macOS release candidates

From a committed checkout run `python3 tools/release.py 0.1.0-alpha.1`. The disk pack holds every disk listed in [tools/disks.py](tools/disks.py), the same set the [Raspberry Pi image](pi/README.md) carries. Reef, LOW VISIBILITY, Hostile System and FurySpeak are built by their own scripts and need Clang with the MSP430 target (set `CLANG` to choose one; Apple Clang 21 and LLVM 21 work); `--no-scripted` leaves them out.

### Shipping a new disk

Add the disk's name to `CMAKE` in [tools/disks.py](tools/disks.py) if CMakeLists.txt builds it into `build/`, or add a `Scripted` entry if it has its own build script. Both the desktop release and the Pi image then include it. `python3 tools/disks.py` lists the shipped disks and flags any disk in `build/` that is not listed, `python3 tools/disks.py build` builds the scripted ones, and `python3 tools/disks.py check` fails unless every shipped disk is built and valid.

The script packages HEAD, excluding local edits and personal disks. It builds and tests a temporary source tree and writes two Mac app ZIPs, a disk pack, documentation, the SDK with the full source tree, the revision and SHA-256 checksums under `build/releases/<version>/`. Each version needs an unused output directory. From there run `shasum -a 256 -c SHA256SUMS`.

These are local test packages. FuryStudio uses an installed Python 3 interpreter. Test both apps on another Mac before distribution. The script does not perform Developer ID signing, notarization, publication or Windows packaging.
