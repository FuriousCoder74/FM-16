# FuryDesk 0.9 · Installation and recovery

The system kit contains a 256 MiB FuryFS2 system HD (`FuryDesk.f256`), a 32 MiB bootable floppy (`FuryDesk.f32`) and this guide. Use the current FM-16 emulator with its bundled FuryOS 2.1 ROM. The emulator stores the hardware setup. FuryDesk loads from the chosen drive and saves its preferences on that drive.

## Start on Mac or Windows

1. Extract the kit into a **new** folder. Keep the ZIP as a clean backup. Put your working `FuryDesk.f256` somewhere permanent outside the build directory. Allow at least 288 MiB for both images.
2. In **Hardware → FuryLink 2**, select a **FuryDrive HD-256**. Insert the working HD image read-only to try it. If the slot already holds a disk, use a spare slot or eject the old disk after saving your work.
3. Choose **Hardware → Startup Order → Try First** and select FuryLink 2. Restart. The desktop should select the SYSTEM volume. Press **F6** or click **?** to check its physical location and access.
4. In Quick Help, click **Open system disk**. Double-click **APPS**, then **DESKCALC.EXE**. The launch panel starts on Cancel. Select **Run** or press Tab then Return. Esc exits DeskCalc and reloads FuryDesk.
5. To save changes, choose **Make Image Writable** in the drive menu. Press **F4**, select a theme and click Save. Wait for confirmation. The HD normally reconnects read-only on a cold start. Use the drive's remember-with-write-access option only for an image you intend to edit.

The procedures use slot 2. Substitute your own slot in paths and menu choices. Moving an image to a new Mac or PC requires attaching it and choosing its boot priority there. Never open the same writable image in two running emulators.

### Choose what starts

| Goal | Setup |
|---|---|
| Start at the desktop with a game disk available | Try the system HD first. Leave the floppy in the internal drive |
| Play a game directly when one is inserted | Try Internal first and enable the system HD second. Eject the floppy to start FuryDesk |
| Run without an HD | Mount a copy of `FuryDesk.f32` internally and try Internal first. Keep the floppy inserted for preferences and program return |
| Enter the command monitor | Hold Shift while restarting. Choose **Always Start at READY** for persistent monitor startup |

An unconfigured emulator tries the internal floppy. Installing the kit does not change this setting. The ROM skips empty drives and valid disks without a boot file. A damaged boot image can stop the search at READY.

## Raspberry Pi

Extract the kit on a computer. A new Pi image includes `FM16/FuryDeskSystem.zip`. With the Pi powered off, put a working copy of the HD at `FM16/LINK2.F256` on the SD card. Preserve any existing file first. For USB, configure `usb_hd_port = 2` in `FM16/fm16.txt` and put the HD at `FURYHD.F256` on a single FAT32 partition.

Choose HD-256 in **FuryLink Hardware**. Press R to mount, Enter to toggle reconnect and W for write approval if needed. In **Settings → Startup Order**, press Right on the drive to try it first. Restart. A game selected from the Pi library gets priority for that launch. The library also includes the FuryDesk and DeskCalc floppies.

## Everyday controls

| Key | Action |
|---|---|
| F2 | Open a terminal. Try `TYPE GUIDE.TXT` at the system root |
| F4 | Choose a theme and save window geometry |
| F5 | Use the built-in calculator. Esc closes it and preserves your work |
| F6 | Show system status and shortcuts. Return opens the system root if available |
| Space in a folder | Review copy, paste, rename, directory creation or deletion |
| Esc | Cancel a dialog or close the front window |

Standalone programs replace the desktop. Save your work first. Terminal drafts, scrollback and open windows disappear. A normal Core 0 exit reloads the original system disk's root `BOOT.EXE` and saved settings. Keep the system disk attached. Some programs require Restart. Games that read fixed sectors need their original floppy.

## Recovery

| Symptom | What to do |
|---|---|
| READY appears after startup | Check that the HD is attached, enabled and first. Try `RUN LINK2:/BOOT.EXE`. For an internal recovery floppy, enter `DISKLOAD` |
| A program hangs, halts or cannot return | Restart. Hold Shift for READY. Reattach the system disk before trying the explicit command. Bare `RUN` can repeat the child |
| Launch offers Quit instead of Run | On older ROMs, choose Quit, type the displayed command at READY and explicitly run the desktop again. Use the current emulator for direct launch and guarded writes |
| Replaced disk or disabled Save | Reboot from the intended disk. Check access with F6. Re-enable writes only on a working copy |
| Windows are misplaced | Choose **Window → Reset layout**. Select Coast in Prefs and Save to keep factory positions and colors |
| Preferences cannot be read | FuryDesk uses the newest valid copy in `DESK.CFG`, then defaults if both fail. Back up the file and rename it to an unused name before saving fresh settings |
| Suspected filesystem damage | Stop writing. Eject and copy the image before inspection. Extract a clean kit to another directory and boot the recovery floppy or the new HD. Copy readable documents to a clean working disk |

### Upgrade an existing HD

Back up the ejected HD. The safest approach is to start a fresh system image and copy your documents across from the old image mounted read-only in a second slot. To preserve an existing FuryDesk installation, the source-tree SDK can update just the desktop on a new output image. Run from the repository root after building 0.9.

```sh
python3 sdk/furydisk.py check MyOld.f256
python3 sdk/furydisk.py replace MyOld.f256 BOOT.EXE build/FuryDesk.exe MyNew.f256
python3 sdk/furydisk.py check MyNew.f256
```

Use unused output names. This preserves the old disk, installed apps, guide and valid 0.7 or 0.8 preferences. It does not add new apps or refresh the old guide. Attach the new image and verify startup before enabling writes. For routine backups, eject the working disk before copying its host file.
