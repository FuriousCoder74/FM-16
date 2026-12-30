# FM-16 OS for Raspberry Pi

FM-16 OS turns a Raspberry Pi into a dedicated FM-16. It boots from a microSD card straight to the FuryOS READY prompt, and a keystroke brings up a library of every FM-16 program on the card. There is no desktop, shell or package manager.

## Supported boards

FM-16 OS is a 64-bit (AArch64) system. It needs a Raspberry Pi with a 64-bit Arm CPU. It does not support every Raspberry Pi ever made: the 32-bit-only Pi 1, Pi 2 (v1.1), Zero and Zero W cannot run it.

Each level below includes the ones before it. "QEMU" means verified only in QEMU's emulated Pi model, not on that physical board.

| Board | Boots | Runs games | Full emulated speed | Fully tested and supported |
|---|---|---|---|---|
| Raspberry Pi 5 | Yes, on hardware | Yes, on hardware | Yes, on hardware | Not yet: gamepads untested |
| Raspberry Pi 500, CM5 | Expected (same SoC as Pi 5) | Expected | Expected | No |
| Raspberry Pi 4, 400, CM4 | QEMU only | QEMU only | Unlikely for heavier programs | No |
| Raspberry Pi 3, 3+, Zero 2 W | QEMU only | QEMU only | No | No |

Verified on a physical Raspberry Pi 5: boot over HDMI, the disk library, running programs at full emulated speed, sound, and a wired Xbox controller over USB. Not yet verified on any physical board: other USB gamepads, Bluetooth devices, the 3.5 mm jack, USB audio and the Pi 5 power button. "Fully tested and supported" means every row of the hardware checklist below has passed on that board.

Hardware checklist for promoting a board: boots to READY over HDMI; Orbit, Splashdown and Reef run with `show_speed = yes` at 100%; sound over HDMI, 3.5 mm (where present) and USB; keyboard, mouse and a USB gamepad; hot-unplugging each without stuck input; progress kept after shutdown from the menu; and `selftest = quick` matching the desktop (see [Determinism](#determinism)).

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

After the Raspberry Pi's own firmware screen, FM-16 OS shows the FM-16 logo while it starts (about two seconds on a Pi 5), then the FuryOS READY prompt with no disk, as the desktop apps do. Set `logo = no` in `fm16.txt` to go straight to READY once the emulator is up. The logo is `pi/logo/FM-16 retro startup wordmark-3.png`, converted at build time by `tools/logo.py`. Press **Ctrl+O** (or the **Menu** key, or **Guide** on a gamepad) to open the disk library, choose a disk and press **Return**. Library disks run from working copies in `FM16/Saves`, so progress persists and the originals in `FM16/Disks` stay untouched. Press **R** in the library to erase a disk's progress. Set `autoboot = library` in `fm16.txt` to start in the library instead, or `autoboot = Orbit.f32` to start a disk.

| Input | Action |
|---|---|
| Ctrl+O | Disk library. The running program keeps its state until you pick another disk; Esc returns to it |
| Ctrl+Q | Quit the program: save its disk, unmount it and return to the disk library |
| Menu key, gamepad Guide, or Start+Select | FM-16 menu: quit to disk library, swap disk, reboot, unmount, blank disk, pause, FuryLink hardware, Bluetooth devices, settings, restart, shut down |
| Ctrl+R / Ctrl+E / Ctrl+N / Ctrl+P | Reboot FM-16, unmount, new blank disk, pause (as on Windows) |
| Ctrl+Alt+Del | Restart the Raspberry Pi |
| Pi 5 power button | Save and power off |

Gamepads map to FM-16 joysticks 1 and 2. The D-pad and left stick steer, and the bottom, right, left and top face buttons are A, B, X and Y. The right stick moves the mouse pointer, faster the further it is pushed; RB (or pressing the right stick in) is the left mouse button and LB the right one. Set `pad_mouse = no` in `fm16.txt` to turn that off. Xbox, PlayStation, Switch Pro and generic USB HID pads are supported over USB, and Bluetooth controllers pair over the Pi's built-in radio (below). Unplugging a keyboard, mouse or gamepad releases everything it was holding, so no key, button or joystick direction stays stuck in the guest.

### Bluetooth devices

FM-16 OS pairs Bluetooth game controllers, keyboards and mice with the Pi's built-in radio (Pi 5, 500, 4, 400, 3+, 3 and Zero 2 W), over both Bluetooth Low Energy and classic Bluetooth. LE covers Xbox Wireless Controllers (Series X|S, and Elite Series 2 and Xbox One controllers on current firmware) and most current keyboards and mice, such as Logitech's MX and Keys lines. Classic covers the PlayStation DualShock 4 and DualSense, the Switch Pro Controller, Apple's Magic Keyboard and Magic Mouse, Xbox controllers on older firmware, and older keyboards and mice. Wii remotes and the PlayStation 3 controller pair differently and are not supported.

1. Open the FM-16 menu and choose **Bluetooth devices**, then **Pair a new device**.
2. Put the device in pairing mode. On an Xbox controller, turn it on and hold the small pair button on top, next to the USB port, until the Xbox button flashes quickly. On a keyboard or mouse, see its manual; it is often a button held for a few seconds until a light blinks.
3. Devices in pairing mode appear in the list as they are found, with their type, for up to a minute. Choose yours and press Return. Nothing pairs until you choose it, so another device left in pairing mode nearby is not picked by mistake.
4. If a keyboard asks for a code, the screen shows six digits: type them on the keyboard and press Return.
5. The screen shows **Pairing**, then **Paired**, and the device appears as **Connected**. A controller becomes the next free joystick, like a USB pad; a keyboard and mouse work like USB ones.

Paired devices reconnect by themselves: turn one on (press the Xbox or PS button on a controller, or any key on a keyboard). The list in **Bluetooth devices** shows which are connected. Select one to forget it. Pairings are stored in `FM16/bluetooth.txt`; delete that file to forget them all. Set `bluetooth = no` in `fm16.txt` to turn Bluetooth off.

The Xbox button opens the FM-16 menu, View is Select and Menu is Start, as on USB. FM-16 OS has no rumble.

Put your own 32 MiB FuryDisks in `FM16/Disks`. Edit `FM16/fm16.txt` to choose the start-up behavior, audio output (HDMI, 3.5 mm or USB), volume, scaling, video mode and mouse speed. When something fails, `FM16/Logs` holds the start-up log, the emulator log and the kernel log.

### Saving

FM-16 OS writes changed 4 KiB blocks of the disk to the card in the background, about two seconds after the guest stops writing, and fsyncs them. A save counts as done only once the write and fsync succeed.

If the card rejects a save, FM-16 OS keeps the changes in memory, shows **NOT SAVED** in the corner and retries with backoff (2 s, doubling to a minute). Quitting, swapping or unmounting the disk, restarting and shutting down all try to save first. If that fails, a **Save failed** screen offers to retry, to go back with the changes still in memory, or to continue without saving. It never claims success: after a failed final save the shutdown screen says **PROGRESS NOT SAVED** instead of **IT IS NOW SAFE TO UNPLUG**. Pressing the power button again on the Save failed screen powers off without the changes.

`test_fail_saves = N` in `fm16.txt` makes the next N saves fail after writing part of the data, to try this out.

## How it works

The Raspberry Pi firmware loads the Raspberry Pi Foundation's Linux kernel (`kernel8.img` on Pi 3 and 4, `kernel_2712.img` on Pi 5) and an initramfs containing a single static program, `fm16os`. Nothing else runs.

- **init** (`src/init.cpp`) runs as PID 1. It mounts `/proc`, `/sys` and `/dev` and loads the 51 kernel modules for display, sound, gamepads, Bluetooth, the Pi 5 fan and the HDMI I²C buses (resolved by `tools/modules.py`). The initramfs also carries the Broadcom Bluetooth firmware patches from Raspberry Pi's `bluez-firmware` package, which the `hci_uart` driver loads into the radio. It then finds the FAT partition holding `FM16/` and supervises the emulator. It handles power-off, restart and Ctrl+Alt+Del, and restarts the emulator if it fails.
- **Display driver** (`src/display.cpp`) uses DRM/KMS ioctls directly. The 640×400 RGB565 image is placed on a vc4 hardware overlay plane, so the display controller scales it to the TV with no CPU cost. The driver falls back to software scaling, then to Linux fbdev.
- **Audio driver** (`src/audio.cpp`) programs ALSA PCM devices through raw ioctls. It resamples Clover's 22,050 Hz stereo to the device rate with a drift-correcting resampler. For vc4 HDMI it encodes IEC 60958 subframes itself, because that hardware accepts nothing else.
- **Input driver** (`src/input.cpp`) reads evdev keyboards, mice, touch panels and gamepads. It hotplugs them through inotify and grabs them so the Linux console never sees the keys. `src/held.hpp` tracks what each device holds and reports the union across devices. It releases a device's keys and buttons when the device disappears, and resynchronizes with the kernel after `SYN_DROPPED`. Key codes match the Windows and macOS frontends (`src/keymap.hpp`).
- **Bluetooth** (`src/bluetooth.cpp`, `src/btproto.hpp`) replaces BlueZ with one thread. It drives the kernel's Bluetooth management interface to power the adapter for classic and LE, search (inquiry and LE scanning together), pair with Secure Connections (Just Works, or passkey entry for a keyboard that asks, with the code shown on screen) and keep bonded devices on the kernel's auto-connect list. It loads the stored keys at start. A listening ATT socket receives each device's link. After encryption, a small GATT client finds the HID service, reads the report map, report references and PnP ID, and enables notifications. Then `/dev/uhid` creates a HID device that the kernel turns into an evdev gamepad, keyboard or mouse for the input driver. Xbox controllers over Bluetooth use the kernel's generic HID mapping, so the input driver swaps X and Y back and treats the Xbox button (AC Home) as Guide. For a classic device, it reads the HID record over SDP once when the device pairs and stores it with the link key. It then opens the HID control and interrupt channels and hands them to the kernel's HIDP driver. A bonded classic device reconnects by opening both channels to listening sockets; only bonded devices are on the kernel's accept list, so the Pi is not connectable to anything else. `tests/bluetooth.cpp` runs the protocol code against a simulated Xbox controller, keyboard and SDP server on the desktop.
- **Saver** (`src/saver.hpp`) persists the mounted disk on a worker thread. All state shared with the emulator thread is behind one mutex, and saves are tracked by generation: submitted, persisted, failed.
- **Emulator** (`src/main.cpp`) shares the C++ core with the desktop apps and mirrors the Windows frontend: the same restart, mount, FuryLink and sampler behavior. Menus use the FuryOS ROM font (`tools/font.py` reads it from `firmware/resources.py`).

The core is compiled for AArch64 Linux with zig and musl.

## Build

On macOS with the [desktop prerequisites](../BUILDING.md#build-and-launch-on-macos):

```sh
brew install zig mtools
python3 pi/build.py
```

The script builds the host tools, ROM and disks with the release preset, fetches the pinned Raspberry Pi firmware and kernel modules (about 70 MB, cached in `build-pi/cache`), cross-compiles `fm16os` and writes `build-pi/FM-16-OS-RaspberryPi.img`, a `.zip` copy and a SHA-256 file.

The image includes every disk the desktop release ships, as listed in [tools/disks.py](../tools/disks.py): 20 disks, including Apex Circuit, Sunstone, PRISM, LOW VISIBILITY, Hostile System, FurySpeak and Reef. It also carries Firefly and Undertow (FuryStudio songs as CloverTracker disks) and Benchmark. Reef, LOW VISIBILITY, Hostile System and FurySpeak are rebuilt by their own scripts and need Clang with the MSP430 target (set `CLANG` to choose one). If one fails to build, the image keeps the previous copy or leaves it out and says so. To add a disk to both the desktop release and the card, list it in `tools/disks.py`.

## Tests

`ctest --preset release` includes two host tests for FM-16 OS:

- `pi_saver` (`tests/saver.cpp`) drives the saver with simulated SD card failures: errors at open, mid-write (a torn save) and at fsync; repeated failures then recovery; a vanished file; and snapshots queued behind a failing write. It checks that nothing is reported saved until it is, and that a retry rewrites every changed block. It also passes under ThreadSanitizer: `c++ -std=c++20 -fsanitize=thread -Ipi/src pi/tests/saver.cpp -o build-pi/saver_tsan && build-pi/saver_tsan`.
- `pi_input` (`tests/held.cpp`) checks that unplugging, resynchronizing or sharing a key across devices never leaves a key or button held.

### FuryOS startup order

For a desktop boot, extract `FM16/FuryDeskSystem.zip` on a computer.
With the Pi powered off, back up any existing `FM16/LINK2.F256` and
place a working copy of the extracted HD there. The kit also includes
a recovery floppy. See [installation and recovery](../docs/FuryDesk_Install.md#raspberry-pi)
for SD and USB setup.

Install a FuryDrive HD-256 and insert a bootable image under **FuryLink
Hardware**. In **Settings → Startup Order**, press Enter to toggle a drive
or Right to try it first. The numbered order survives power cycles. Choose **Restart to READY Once** or hold Shift on reboot
to bypass the order. A library selection launches the chosen disk once
without changing that order. See [the bootable HD example](../docs/FuryOS.md#make-a-bootable-hd).

In **FuryLink Hardware**, press **R** to insert an HD. It stays attached
across restarts and reconnects read-only on the next cold boot by default.
Press **R** again to eject and clear the saved attachment. **Enter** toggles
whether to reconnect it without ejecting. **W** asks for separate write
approval for a writable mount. Existing
`furydrive_writes`, slot filenames and USB selection still apply. A
missing HD or unverifiable file identity leaves the slot empty.
The `fm16_setup` line in `FM16/fm16.txt` stores slots, bindings, order,
volume, speed display and keypad choice. Other settings, including
`autoboot`, remain separate. Set `start_with_defaults = yes` to bypass
the saved setup temporarily or use **Settings → Reset Saved Setup** to
remove it. Remove the bypass line to resume saving changes.

## Determinism

`tests/determinism.suite` lists 38 scenarios (16 in the quick tier). Each one hashes the complete machine state (CPUs, memory, pipes, DMA, video, Clover, FuryLink and, for writable disks, the disk image) and every audio sample at regular checkpoints. Together they cover:

- multicore pipe messaging and blocking,
- four simultaneous DMA channels under CPU bus contention,
- Prism LUT, shape and blitter work,
- raster interrupts and frame boundaries,
- FuryLink devices, Clover playback and effects,
- disk writes,
- Reef's recorded play, including its full campaign,
- every library disk under a reproducible generated player.

```sh
python3 pi/tools/determinism.py --against origin/main           # this core against an older one
python3 pi/tools/determinism.py --tier quick --qemu             # the Pi image in QEMU against the desktop
python3 pi/tools/determinism.py --log /Volumes/FM16/FM16/Logs/fm16.log   # a real Pi against the desktop
python3 pi/tools/determinism.py --x86_64                        # arm64 against x86_64 (Rosetta)
```

On a Pi, `selftest = quick` (or `full`) in `fm16.txt` runs the same suite at start-up and logs the same lines to `FM16/Logs/fm16.log`. The script reports the first checkpoint where any scenario differs.

## Test in QEMU

QEMU's Raspberry Pi 3 model runs the real image: kernel, init, modules, SD card, fbdev display, USB keyboard and mouse, and the emulator. It has no vc4 display or Pi audio, so those drivers need real hardware.

```sh
python3 pi/qemu.py --fresh                                        # boot to READY, screenshot
python3 pi/qemu.py --fresh --keys "ctrl-o down*10 ret" --wait 40  # launch Orbit from the library
python3 pi/qemu.py --fresh --set log_keys=yes --keys "hold:a:20000 pause:2 unplug pause:3 shot"
python3 pi/qemu.py --fresh --set autoboot=Orbit.f32 --set test_fail_saves=1000 --keys "..."
```

Screenshots and the card image go to `build-pi/qemu/`. Read the card's logs with `mtype -i build-pi/qemu/sd.img@@4M ::/FM16/Logs/fm16.log`. QEMU emulates the CPU in software, so its speed meter says nothing about real hardware.

## Limits

- Emulation is single-threaded and cycle-accurate. This port made the shared core 1.3–1.5× faster with bit-identical results (see [Determinism](#determinism)). A Raspberry Pi 5 runs programs at full emulated speed. On a Pi 4, heavier programs are expected to run below full speed.
- FuryStudio's native Mac editors are not included. PrismPaint and CloverTracker run as FuryOS disks instead.
- FuryLink camera and scanner have no image source, as on Windows. The sampler hears a 440 Hz tone.
- There is no real-time clock or networking.

## Optional FuryDrive media

In the FuryLink menu select an F32 or HD-256 with left/right. Press R to
insert or eject its image. For SD backing, put a working copy at
`FM16/LINK1.F32` or `FM16/LINK2.F256`, replacing the number with the
chosen port. The original internal library and saves remain separate.

For USB, set `usb_hd_port = 2` in `FM16/fm16.txt` and install an HD-256 on
port 2. Connect a single USB FAT32 partition with a 256 MiB
`FURYHD.F256` at its root. Press R to mount it. Use
[the SDK](../docs/FurySDK.md#furydrive-images) to create the image on
a computer before copying it onto the device. Extra partitions are
rejected. The guest sees only the image. The host excludes the boot disk
and mounts USB with noexec, nodev and nosuid.

Expansion images default to read-only. `furydrive_writes = yes` allows
direct writes to working copies. Eject with R and wait for successful
ejection before unplugging. For a guest EJECT wait for the USB unmount
message. Unexpected removal can lose writes. These expansion paths have
been cross-compiled. Physical USB and board performance remain unverified.
