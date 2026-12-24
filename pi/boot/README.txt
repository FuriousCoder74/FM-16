FM-16 OS for Raspberry Pi
=========================

This card boots a Raspberry Pi straight into the FM-16 fantasy computer.
It needs a 64-bit Raspberry Pi (Pi 5, 500, 4, 400, 3, 3+ or Zero 2 W).
Verified on a Raspberry Pi 5 at full speed; the Pi 4 and Pi 3 have been
tested only in an emulator. The 32-bit Pi 1, Pi 2, Zero and Zero W can't run it.

Connect HDMI, a USB keyboard (and a mouse or gamepad if you like), then power on.
FM-16 starts at the FuryOS READY prompt. Press Ctrl+O for the disk library,
pick a disk with the arrow keys and press Enter.

Keys
----
  Ctrl+Q              Quit the program and return to the disk library
  Ctrl+O              Disk library (Esc goes back to the running program)
  Menu key            FM-16 menu (also gamepad Guide, or Start+Select);
                      "Quit to disk library" is the second item
  Ctrl+R              Reboot FM-16 with the current disk
  Ctrl+E              Unmount the disk
  Ctrl+N              Create and mount a new blank disk
  Ctrl+P              Pause
  Ctrl+Alt+Del        Restart the Raspberry Pi
  Power button (Pi 5) Save and shut down

Bluetooth devices
-----------------
Bluetooth controllers, keyboards and mice (Xbox, PlayStation and Switch Pro
controllers, Apple Magic Keyboard and Mouse, and most others) pair with the
Pi's built-in radio, over classic Bluetooth or Bluetooth LE.
Open the FM-16 menu, choose "Bluetooth devices", then "Pair a new device",
and put the device in pairing mode. On an Xbox controller, hold the small
pair button next to the USB port until the Xbox button flashes quickly.
Devices in pairing mode appear in the list as they are found: choose yours
and press Return to pair it. If a keyboard asks for a code, type the six digits shown on screen
and press Return. Paired devices reconnect when you turn them on. Select one
in that screen to forget it.

Always shut down from the FM-16 menu (or the Pi 5 power button) before
unplugging, so the last save reaches the card. FM-16 also saves a disk a
couple of seconds after the program running on it stops writing.

Files on this card
------------------
  FM16/Disks/     Original disks. Add your own 32 MiB .f32 FuryDisks here.
  FM16/Saves/     Working copies with your progress, plus blank disks you create.
                  Delete a file here (or press R in the library) to start over.
  FM16/fm16.txt   Settings: start-up disk, audio output, volume, picture scaling.
  FM16/bluetooth.txt  Paired Bluetooth devices. Delete it to forget them all.
  FM16/Docs/      Programmer's guide, Splashdown manual and other documentation.
  FM16/Logs/      Start-up and kernel logs, useful when something does not work.
  FM16/furyos.bin Optional. Put a ROM here to replace the built-in FuryOS.

Software on this card was made by Paul Furio and the FM-16 contributors.
Code is MIT licensed; documentation and creative assets are CC BY 4.0. See
FM16/LICENSE and FM16/THIRD_PARTY_NOTICES.md. The Raspberry Pi firmware and Linux
kernel files at the top of the card are from github.com/raspberrypi/firmware
(see LICENCE.broadcom and COPYING.linux). The Bluetooth radio firmware inside
fm16os.cpio.gz is from github.com/RPi-Distro/bluez-firmware (see
FM16/LICENSE.bluetooth-firmware.txt).
