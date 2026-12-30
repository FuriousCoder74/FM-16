# FM-16

FM-16 is a fantasy computer with two Gemini-16 processors, a graphics chip called Prism and a four-voice synthesizer called Clover. Boot FuryOS, play a game or build a bootable disk of your own. The emulator, firmware, SDK and creative tools live here together.

[Build guide](BUILDING.md) · [Programmer’s guide](docs/system/FM-16.pdf) · [SDK](docs/FurySDK.md) · [Contribute](CONTRIBUTING.md)

| [Reef](demos/reef/README.md) | [Tidepool](docs/FurySDK.md) | [CloverTracker](docs/FuryStudio.md) |
|:---:|:---:|:---:|
| ![Sailing in Reef](docs/reef/wake.png) | ![Tidepool on Prism](docs/tidepool.png) | ![Native music tracker](docs/clovertracker-native.png) |

Race in [Apex Circuit](demos/apex/README.md), a pseudo-3D racer drawn by Prism's per-line matrices: `build/Apex.f32`.

Adventure in [Sunstone](demos/sunstone/README.md), a top-down quest through an overworld and five dungeons to mend a broken sun: `build/Sunstone.f32`.

## FuryOS 2.1 storage and startup

[FuryDesk 0.9](demos/furydesk/README.md) boots from either `FuryDesk.f256` (HD) or `FuryDesk.f32` (floppy). Both images are in [the system kit](docs/FuryDesk_Install.md) at `build/FuryDeskSystem.zip`. Press **F6** for Quick Help and a shortcut to the system disk.

Browse floppy and HD directories and open up to four terminal windows. Choose **Actions** in a folder or enter `TYPE GUIDE.TXT` in a terminal. The updated 2.1 ROM supports confirmed file copies, renames, folder creation and file deletion. Earlier ROMs keep FuryDesk read-only. Double-click an executable or enter `RUN path.EXE` to [launch a program](demos/furydesk/README.md#launch-a-program). Use **Prefs** (F4) to save a theme and layout or **Calc** (F5) to open the built-in calculator. The [FuryDesk SDK](sdk/furydesk/README.md) builds the same calculator as a standalone program. See [the graphical boot plan](docs/FuryDesk_Plan.md#what-boots-in-furyos-30).

Open **Hardware → FuryLink 1** and install **FuryDrive F32**. In a second free slot install **FuryDrive HD-256**. Insert a 32 MiB `.f32` and a 256 MiB `.f256` through the respective slot menus. On Mac, **New FuryDrive Image…** creates a formatted working disk. Type `VOLUMES` at READY. The internal drive remains the default. To boot a hard drive containing a root `BOOT.EXE`, enable its slot under **Hardware → Startup Order** and restart. See [startup and recovery](docs/FuryOS.md#startup-and-recovery) for drive priority, one-time overrides and an HD example.

To use free space on a mounted image, choose **Disk → Make Disk Writable** for the internal floppy or **Hardware → FuryLink 1–4 → Make Image Writable** for a FuryDrive. The same menu switches it back to read-only. FuryDesk shows **RO** or **RW** beside the folder path. Changes go to the image itself, so use a working copy.

The emulator saves slot choices, attached HD-256 images and startup order. Restart keeps the current mount. Relaunch reconnects the HD read-only unless you approved future writes. Eject from the slot menu to disconnect it, or choose **Forget Startup HD** to keep it mounted only for this session. Hold Shift during restart to reach READY once.

See [FuryOS commands](docs/FuryOS.md#working-with-several-disks) for copying and running files and [image tools](docs/FurySDK.md#furydrive-images) for creating a hard drive on any platform.

## First boot on Windows

Use an x64 Visual Studio developer shell with CMake, Ninja and Python. See the [Windows setup](BUILDING.md#windows-x64).

```powershell
cmake --preset windows
cmake --build --preset windows --parallel 4
ctest --preset windows -j4
.\build\FM-16.exe
```

Press **Ctrl+O** to mount `build\Orbit.f32` read-only. Press **Ctrl+R** to reboot, or type `DISKLOAD` at the FuryOS prompt and press Enter. Fly with **WASD** and hold **Space** over a star.

For saves, copy a trusted disk outside `build\` and open the copy with **Ctrl+Shift+O**. **Ctrl+N** mounts a new blank FuryDisk without rebooting. Build and test [Reef](demos/reef/README.md#build) with `python demos/reef/windows.py --check` using Python 3.14.

Use **Hardware → FuryLink 1–4** to attach up to four [virtual peripherals](docs/peripherals.md). Each slot can be changed while the machine runs.

## First boot on macOS

Install the Xcode command line tools, CMake 3.20 or newer and Python 3.9 or newer. From a fresh checkout, run

```sh
cmake --preset release
cmake --build --preset release --parallel 4
ctest --preset release -j4
open build/FM-16.app
```

Press **⌘O**, choose `build/Orbit.f32` and press **⌘R** to boot. Fly with **WASD** and hold **Space** over a star. To keep saves, copy the disk outside `build/` and enable writes when mounting the copy.

The Windows and macOS emulators share the C++20 core and [headless CLI](BUILDING.md#headless-development). Native FuryStudio is macOS-only. Linux desktop support is unverified; [FM-16 OS](pi/README.md) runs the core on Linux on Raspberry Pi.

## Raspberry Pi

FM-16 OS boots a 64-bit Raspberry Pi from a microSD card straight to the FuryOS READY prompt, with every disk one keystroke away in an on-screen library. It is verified on a Raspberry Pi 5 at full speed; the Pi 4 and Pi 3 are tested only in QEMU (see [Supported boards](pi/README.md#supported-boards)). On macOS run

```sh
brew install zig mtools
python3 pi/build.py
```

Write `build-pi/FM-16-OS-RaspberryPi.img` to a card with Raspberry Pi Imager. See [Install FM-16 OS](pi/INSTALL.md) for step-by-step instructions and [FM-16 OS](pi/README.md) for controls, settings and how it works.

## Two ways to see Prism3D

| [PRISM — Beyond the Horizon](demos/prism3d/README.md) | [LOW VISIBILITY](demos/low_visibility/README.md) |
|:---:|:---:|
| ![Orbital station in the Prism3D demo](demos/prism3d/orbital.png) | ![Patrol in the fog](demos/low_visibility/preview.png) |
| Watch eight scenes with a Clover score. Use the arrow keys to change scenes. | Drive through eight sectors, follow radio signals and choose between two playable endings. |

Both demos use the [native Prism3D library](sdk/prism3d/README.md). The standard build produces `Prism3D.f32`. [Build LOWVIS.f32 separately](demos/low_visibility/README.md#build-and-boot) or download both disks from the [GitHub Actions artifacts](https://github.com/FuriousCoder74/FM-16/actions) for a successful build.

## Explore the machine

- **Write and debug assembly.** Read the [Assembly Language Programmer’s Reference (PDF)](docs/FM-16_Reference.pdf) or its [Markdown source](docs/FM-16_Assembly_Language_Programmers_Reference.md). Follow the [two-core debugger walkthrough](docs/FurySDK.md#debug-assembly-by-source-line) in FuryDbg or the Mac app.
- **Make a game.** Start with the [assembly examples](docs/system/examples/) or [FuryCC and FuryC++](docs/FuryCC.md). [Reef](demos/reef/README.md#build) has a separate asset build.
- **Make art and music.** Open `build/FuryStudio.app` for [PrismPaint and CloverTracker](docs/FuryStudio.md), or boot their disks in FuryOS. [Listen to Firefly](docs/audio/firefly.wav).
- **Play a text adventure.** Boot [Splashdown](docs/Splashdown.md) and explore its illustrated manual.
- **Change the hardware.** Read the [specification](docs/FM-16_Hardware_and_Emulator_Specification.md), [register map](docs/Reference.md) and [design decisions](docs/Decisions.md).

## Project status

FM-16 is in early development. See the [roadmap](ROADMAP.md), [change log](CHANGELOG.md) and [known limits](BUILDING.md#verification-and-limits).

Code is available under [MIT](LICENSE). Original documentation and creative assets are available under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). See [licensing and credits](THIRD_PARTY_NOTICES.md) for attribution and exceptions.
