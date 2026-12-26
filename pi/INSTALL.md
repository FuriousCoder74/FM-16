# Build and install FM-16 OS on a microSD card

This guide builds the FM-16 OS image on a Mac and writes it to a microSD card for a Raspberry Pi. See [README.md](README.md) for supported models, controls, settings and how the system works.

## What you need

- A Mac with the [desktop prerequisites](../BUILDING.md#build-and-launch-on-macos) installed.
- A microSD card of 2 GB or more. **Writing the image erases everything on it.**
- A 64-bit Raspberry Pi: a Pi 5 (verified on hardware, full speed), Pi 4 or Pi 3 (tested only in QEMU). See [Supported boards](README.md#supported-boards).
- An HDMI display and a USB keyboard. A mouse and a gamepad are optional. Bluetooth controllers, keyboards and mice, such as Xbox and PlayStation controllers, pair from the FM-16 menu under **Bluetooth devices** (see [the README](README.md#bluetooth-devices)).

## 1. Build the image

From the repository root:

```sh
brew install zig mtools
python3 pi/build.py
```

The script builds the ROM and disks, downloads the pinned Raspberry Pi firmware and kernel (about 70 MB, cached in `build-pi/cache`), and cross-compiles FM-16 OS. It writes three files to `build-pi/`:

- `FM-16-OS-RaspberryPi.img`: the card image (2 GB)
- `FM-16-OS-RaspberryPi.zip`: a compressed copy, easier to share
- `FM-16-OS-RaspberryPi.img.sha256`: a checksum

Options:

- `--skip-host` reuses the existing desktop build in `build/`. Use it when only files in `pi/` changed.
- `--no-zip` skips the compressed copy.
- `--skip-scripted` reuses the existing Reef, LOW VISIBILITY, Hostile System and FurySpeak disks instead of rebuilding them.

The build rebuilds those four disks through `tools/disks.py`. They need Clang with the MSP430 target (set `CLANG` to choose one; Apple Clang 21 and LLVM 21 work). If one fails to build, the image keeps the previous copy in `build/`, or leaves that disk out and says so.

## 2. Write the image to the card

### Raspberry Pi Imager (easiest)

1. Install it with `brew install --cask raspberry-pi-imager`, or download it from [raspberrypi.com](https://www.raspberrypi.com/software/).
2. For **Device**, pick your Pi model. For **Operating System**, scroll down to **Use custom** and choose `build-pi/FM-16-OS-RaspberryPi.img` (the `.zip` also works).
3. For **Storage**, choose the microSD card, then click **Next**.
4. If it asks whether to apply OS customisation settings, choose **No**. FM-16 OS doesn't use them.

balenaEtcher works the same way.

### Terminal

```sh
diskutil list                          # find the card, e.g. /dev/disk4; check its size
diskutil unmountDisk /dev/disk4
sudo dd if=build-pi/FM-16-OS-RaspberryPi.img of=/dev/rdisk4 bs=4m status=progress
diskutil eject /dev/disk4
```

**Make sure the disk number is the microSD card.** `dd` erases whatever disk you name.

## 3. Boot the Pi

1. Put the card in the Pi. Connect HDMI (on a Pi 4 or 5, use the port next to the power jack) and a USB keyboard.
2. Power it on. After a few seconds FM-16 shows the FuryOS READY prompt. Press **Ctrl+O** (or the **Menu** key, or **Guide** on a gamepad) for the disk library, pick a disk with the arrow keys and press **Enter**.
3. To leave a program, press **Ctrl+Q**, or open the menu and choose **Quit to disk library**. Its progress is saved first.
4. To turn the Pi off, open the menu (**Menu** key, or **Guide** or **Start+Select** on a gamepad) and choose **Shut down**, or press the power button on a Pi 5. This makes sure saves are written before power is cut.

## Settings, extra disks and logs

Put the card back in your Mac and it shows up as a drive named **FM16**:

- `FM16/fm16.txt` holds the settings: volume, audio output, video mode, `show_speed = yes` and more.
- Copy extra `.f32` disks into `FM16/Disks`.
- Saved progress is in `FM16/Saves`. Delete a file there, or press **R** on the disk in the library, to start that disk fresh.
- If something goes wrong, `FM16/Logs` has `boot.log`, `fm16.log` and `kernel.log`.

## Troubleshooting

- **The screen stays on "FM-16 OS starting".** FM-16 OS has no display. Power off, put the card in your Mac, and check `FM16/Logs/fm16.log` for `video:` and `no display found`, and `kernel.log` for `vc4` errors. Try the other HDMI port, or set `video_mode = 1280x720` in `fm16.txt`.
- **"The emulator keeps failing" appears.** The emulator crashed five times in a minute. `FM16/Logs/fm16.log` and `kernel-after-failure.log` show why.
- **No sound.** Set `audio = hdmi`, `audio = headphones` or `audio = usb` in `fm16.txt`. **Settings** in the menu shows which output is in use.
- **Programs run slowly.** Set `show_speed = yes` to see the real speed. A Pi 5 runs at full speed. A Pi 4 may run heavier programs below full speed.
- **"NOT SAVED" appears, or a Save failed screen.** The card rejected a write. FM-16 OS keeps your progress in memory and retries. Choose **Retry save**, or shut down and check the card on a computer. `FM16/Logs/fm16.log` names the error. Replace cards that keep failing.
