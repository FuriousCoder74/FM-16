# FM-16 OS for Raspberry Pi

FM-16 OS turns a Raspberry Pi into a dedicated FM-16. It boots from a microSD card straight into the emulator, with a disk library of every FM-16 program on the card. There is no desktop, shell or package manager.

| Model | Status |
|---|---|
| Raspberry Pi 5, 500, CM5 | Recommended. |
| Raspberry Pi 4, 400, CM4 | Boots and runs. Heavier programs may run below full speed. Enable **show_speed** to check. |
| Raspberry Pi 3, 3+, Zero 2 W | Boots and runs, well below full speed. |

32-bit-only boards (Pi 1, Pi 2, Zero, Zero W) are not supported.

## Flash a card

Step-by-step build, flashing and troubleshooting instructions are in [INSTALL.md](INSTALL.md).

Build the image (below), or use `build-pi/FM-16-OS-RaspberryPi.zip` from a previous build. Write `FM-16-OS-RaspberryPi.img` to a microSD card of 2 GB or more with [Raspberry Pi Imager](https://www.raspberrypi.com/software/) (**Choose OS → Use custom**) or balenaEtcher. Then insert the card, connect HDMI and a USB keyboard, and power on.

On a Mac you can also write it from Terminal. Find the card with `diskutil list` and **double-check the disk number**, because this erases the whole disk:

```sh
diskutil unmountDisk /dev/diskN
sudo dd if=build-pi/FM-16-OS-RaspberryPi.img of=/dev/rdiskN bs=4m
diskutil eject /dev/diskN
```

## Use

The disk library appears after about five seconds. Choose a disk and press **Return**. Library disks run from working copies in `FM16/Saves`, so progress persists and the originals in `FM16/Disks` stay untouched. Press **R** in the library to erase a disk's progress.

| Input | Action |
|---|---|
| Ctrl+Q | Quit the program: save its disk, unmount it and return to the disk library |
| Ctrl+O | Disk library, leaving the program running until you pick another disk (Esc returns to it) |
| Menu key, gamepad Guide, or Start+Select | FM-16 menu: quit to disk library, swap disk, reboot, unmount, blank disk, pause, FuryLink hardware, settings, restart, shut down |
| Ctrl+R / Ctrl+E / Ctrl+N / Ctrl+P | Reboot FM-16, unmount, new blank disk, pause (as on Windows) |
| Ctrl+Alt+Del | Restart the Raspberry Pi |
| Pi 5 power button | Save and power off |

Gamepads map to FM-16 joysticks 1 and 2. The D-pad and left stick steer, and the bottom, right, left and top face buttons are A, B, X and Y. Xbox, PlayStation, Switch Pro and generic USB HID pads are supported. Bluetooth is not.

Shut down from the menu before unplugging. As a safeguard, FM-16 OS also writes changed disk blocks to the card about two seconds after the guest stops writing.

Put your own 32 MiB FuryDisks in `FM16/Disks`. Edit `FM16/fm16.txt` to choose the start-up disk, audio output (HDMI, 3.5 mm or USB), volume, scaling, video mode and mouse speed. When something fails, `FM16/Logs` holds the start-up log, the emulator log and the kernel log.

## How it works

The Raspberry Pi firmware loads the Raspberry Pi Foundation's Linux kernel (`kernel8.img` on Pi 3 and 4, `kernel_2712.img` on Pi 5) and an initramfs containing a single static program, `fm16os`. Nothing else runs.

- **init** (`src/init.cpp`) runs as PID 1. It mounts `/proc`, `/sys` and `/dev` and loads the 32 kernel modules for display, sound and gamepads (resolved by `tools/modules.py`). It then finds the FAT partition holding `FM16/` and supervises the emulator. It handles power-off, restart and Ctrl+Alt+Del, and restarts the emulator if it fails.
- **Display driver** (`src/display.cpp`) uses DRM/KMS ioctls directly. The 640×400 RGB565 image is placed on a vc4 hardware overlay plane, so the display controller scales it to the TV with no CPU cost. The driver falls back to software scaling, then to Linux fbdev.
- **Audio driver** (`src/audio.cpp`) programs ALSA PCM devices through raw ioctls. It resamples Clover's 22,050 Hz stereo to the device rate with a drift-correcting resampler. For vc4 HDMI it encodes IEC 60958 subframes itself, because that hardware accepts nothing else.
- **Input driver** (`src/input.cpp`) reads evdev keyboards, mice, touch panels and gamepads. It hotplugs them through inotify and grabs them so the Linux console never sees the keys. Key codes match the Windows and macOS frontends (`src/keymap.hpp`).
- **Emulator** (`src/main.cpp`) shares the C++ core with the desktop apps and mirrors the Windows frontend: the same restart, mount, FuryLink and sampler behavior. Menus use the FuryOS ROM font (`tools/font.py` reads it from `firmware/resources.py`).

The core is compiled for AArch64 Linux with zig and musl. `selftest = yes` in `fm16.txt` hashes the full machine state after running every disk for three seconds. Compare the result with the desktop reference:

```sh
c++ -O2 -std=c++20 -Ibuild -Icore -Ipi/src pi/tools/selftest.cpp build/libmachine.a -o build-pi/selftest
(cd build-pi/card/FM16/Disks && ../../../selftest ../../../../build/furyos.bin $(ls *.f32 | sort -f))
```

All 17 disks and the diskless boot match the macOS build exactly.

## Build

On macOS with the [desktop prerequisites](../BUILDING.md#build-and-launch-on-macos):

```sh
brew install zig mtools
python3 pi/build.py
```

The script builds the host tools, ROM and disks with the release preset, fetches the pinned Raspberry Pi firmware and kernel modules (about 70 MB, cached in `build-pi/cache`), cross-compiles `fm16os` and writes `build-pi/FM-16-OS-RaspberryPi.img`, a `.zip` copy and a SHA-256 file.

The image includes the 13 desktop release disks, Firefly and Undertow (FuryStudio songs as CloverTracker disks), Benchmark and Reef. Build Reef first with LLVM Clang 21.1.8 as described in [Reef's README](../demos/reef/README.md#build), or run `CLANG=/path/to/clang python3 pi/build.py --reef`. Without `build/Reef.f32` the image omits Reef and says so.

## Test in QEMU

QEMU's Raspberry Pi 3 model runs the real image: kernel, init, modules, SD card, fbdev display, USB keyboard and mouse, and the emulator. It has no vc4 display or Pi audio, so those drivers need real hardware.

```sh
python3 pi/qemu.py --fresh                                   # boot to the library, screenshot
python3 pi/qemu.py --fresh --keys "down*8 ret" --wait 40     # launch Orbit
python3 pi/qemu.py --fresh --set autoboot=none --keys "h i shot compose shot"
```

Screenshots and the card image go to `build-pi/qemu/`. Read the card's logs with `mtype -i build-pi/qemu/sd.img@@4M ::/FM16/Logs/fm16.log`. QEMU emulates the CPU in software, so its speed meter says nothing about real hardware.

## Limits

- Not yet run on physical hardware. QEMU verified boot, storage, saves, input, menus, shutdown and bit-exact emulation on the Pi 3 and Pi 4 models. The vc4 display path, HDMI/3.5 mm/USB audio, gamepads and Pi 5 boot need a real board.
- Emulation is single-threaded and cycle-accurate. This port made the shared core 1.3–1.5× faster with bit-identical results. On an Apple M4 Pro, Splashdown went from 3.9× to 5.2× real time and Orbit from 4.3× to 5.7×. From typical single-core ratios, expect roughly 1.2–1.8× on a Pi 5 and below 1× for heavy programs on a Pi 4.
- FuryStudio's native Mac editors are not included. PrismPaint and CloverTracker run as FuryOS disks instead.
- FuryLink camera and scanner have no image source, as on Windows. The sampler hears a 440 Hz tone.
- There is no real-time clock, networking or Bluetooth.
