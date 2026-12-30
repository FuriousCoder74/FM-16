# FuryDesk 0.9

Use the updated FM-16 emulator and its bundled FuryOS 2.1 ROM for file changes. Earlier 2.1 ROMs support read-only use. Boot the [floppy](#start-from-floppy) or a [system HD](#start-from-hd), then click **Terminal** to open a prompt. The desktop supports eight windows in total, including up to four terminals.

![FuryDesk running two native terminals, one on LINK2 in ART and one at the floppy root](../../docs/furydesk/terminals-05.png)

## Quick help

Press **F6** or click **?** to see the system drive, its current write access and how programs return. Press Return to open the system root or Esc to go back. The shortcut is disabled if the ROM cannot identify the boot disk or if you exchange it. See [installation and recovery](../../docs/FuryDesk_Install.md) for startup choices, upgrades and troubleshooting.

![Quick Help showing the system HD and the Open system disk button](../../docs/furydesk/help-09.png)

## Try the calculator

Choose **Calc** or press **F5**. Enter `255*16` and press Return. The result is 4080 in decimal and 0FF0 in hex. Each gold square represents a set bit, starting with the most significant bit on the left. Press **Esc** to return to the previous window with your draft intact.

![FuryDesk showing the decimal, hexadecimal and binary forms of A55A](../../docs/furydesk/calc-08.png)

Press **N** for decimal or **H** for hexadecimal entry. Typing A–F also selects hex. **K** clears the calculator. Backspace removes the last digit. Arithmetic runs left to right on unsigned 16-bit words and wraps at 65,536. Division rounds down. Use the AND, OR, XOR and NOT buttons for bitwise calculations. Tab moves keyboard focus and Return activates the focused button.

The [SDK](../../sdk/furydesk/README.md) builds the same client as `build/DeskCalc.exe` and `build/DeskCalc.f32`. To compare the two launch paths, boot the system HD and enter `RUN LINK2:/APPS/DESKCALC.EXE` in a terminal. Confirm the launch. The standalone program owns the display. Esc starts a fresh desktop.

## Launch a program

Double-click an `.EXE` file, press Return on it or type `RUN path.EXE` in a terminal. Check the physical path in the review strip. **Cancel** starts selected. Click **Run** or press Tab then Return to launch. Esc cancels.

![Review a launch from the SYSTEM drive](../../docs/furydesk/launch-06.png)

**On Mac**, use `build/FM-16.app`. It keeps its own hardware settings. If you used the separate 0.6 preview, quit it before opening the same writable disk in the main app. For a first test with the sample HD, install a FuryDrive HD-256 in **Hardware → FuryLink 2**, insert a working copy of `FuryDesk-0.9.f256` from the [system kit](#start-from-hd), move that slot to the top of **Startup Order** and restart. Open **SYSTEM → APPS → SQUARE.EXE**. This short example uses both cores and exits immediately.

For an interactive round trip, leave the system HD mounted. Mount the original `PrismPaint.f32` in the internal floppy drive. Enter `RUN DISK:/BOOT.EXE` in a terminal, approve the launch and press Esc in PrismPaint to return. CloverTracker exits with F12. Orbit requires Restart. Use the original floppies for applications that read fixed sectors or companion resources.

**Returning starts a fresh desktop.** The child replaces FuryDesk in memory. Unsaved layout changes, terminal history and unsent commands disappear. Saved preferences are restored. A normal Core 0 exit reloads the original system disk’s root `BOOT.EXE`. A missing or changed disk or an invalid executable can leave you at READY. Restart after a halt or crash. Hold Shift for recovery.

**Earlier ROMs without INT 5.** The [review strip](../../docs/furydesk/ready-06.png) shows the command to type at READY. Choose **Quit**, then type the displayed command. When the child exits, use `RUN LINK2:/BOOT.EXE` for a desktop on slot 2 or `DISKLOAD` for a desktop floppy. Bare `RUN` repeats the last successful program.

## Desktop preferences

Arrange your windows, then click **Prefs** or press **F4**. Click an illustration or press **1** for Coast, **2** for Aurora or **3** for Ember to preview a theme on the desktop.

![FuryDesk showing three illustrated theme choices with Aurora selected](../../docs/furydesk/preferences-07.png)

- **Use** (Return) keeps the theme for this session, even on a read-only disk.
- **Save** (S) writes the theme and current window sizes and positions to `BOOT:/DESK.CFG`. Wait for the confirmation, then press Return. Use a [writable working copy](#use-free-space-on-a-mounted-disk) of the disk that started FuryDesk. An emulator rebuild can replace the generated floppy.
- **Cancel** (Esc) restores the theme in effect when you opened Prefs or last saved. **Window → Reset layout** restores factory geometry. Save again to keep it.

Only Drive information opens at startup. About, each of the four terminals and each drive’s folder use their saved geometry when opened. FuryDesk never saves window contents, paths, terminal drafts or pending commands. Emulator hardware settings and boot order remain separate.

If the system disk is removed or replaced, restart FuryDesk from the desired image before saving. If both saved copies are unreadable, FuryDesk starts with defaults. Rename the damaged file before saving a fresh one.

## Use free space on a mounted disk

The badge beside a folder path shows the disk’s current access. **RO** means read-only and **RW** allows writes. Choose **Disk → Make Disk Writable** for the internal floppy. For a FuryDrive F32 or HD-256, open its **Hardware → FuryLink** slot and choose **Make Image Writable**. Switch back with **Make Disk Read-Only** or **Make Image Read-Only** to save pending edits and protect the disk. Use a working copy because writes change the image itself.

The badge and Drive information refresh in place. Your folder, selection and terminal draft stay open. If you were reviewing a file action, start the action again. Individual protected files, root `BOOT.EXE` and the older ROM’s read-only limits still apply. See [write protection](../../docs/FuryOS.md#switch-write-protection) for startup behavior.

## Try two terminals

1. With the supplied floppy mounted, select **DISK**, click **Terminal** and enter `TYPE GUIDE.TXT`. Press Space for the next page or Esc to stop.
2. Start typing `DIR`, then press F2. The second prompt inherits the first terminal’s directory. Enter `VOLUMES` to see the physical drives, labels and access modes.
3. If an HD is mounted in slot 2, try `CD LINK2:/` followed by `DIR`. Click the first terminal. Its draft and caret are where you left them.

In a browser, select a directory and click **Terminal here** to start inside it. Selecting a file starts the terminal in the enclosing folder. From Drive information, **Terminal** opens the selected drive’s root. Replacing a disk cancels its pending reads and clears affected drafts. The prompt returns to the physical root if its current disk changed.

| Command | Effect |
|---|---|
| `HELP` | Show commands and shortcuts |
| `CLS` | Clear this transcript and retain command history |
| `PWD` | Print the full current path |
| `CD path` | Change directory. Use `..` for Parent or `/` for the current root |
| `DIR [path]` | List the current or specified folder in disk order |
| `VOLUMES` | Show mounted and empty slots |
| `TYPE file` | Read text a page at a time. Control bytes and non-ASCII data are sanitized |
| `MD path` | Create a directory |
| `REN path name` | Rename a file or folder in place. The new name must be a basename |
| `COPY from to` | Copy a file to an unused path. End the destination with `/` to retain the filename |
| `DEL file` | Review permanent deletion of one file. `DEL file YES` is explicit confirmation and skips review |
| `RUN path.EXE` | Review a standalone program for launch or show its READY command |
| `EXIT` | Close only this terminal |

Paths use physical names such as `DISK:/` and `LINK2:/`. Relative paths resolve against the active terminal. Use up to 12 characters per name and 127 bytes for the normalized path. Use **Quit** to reach READY for standalone programs.

While a prompt has focus, letter keys enter text. Left and Right move the caret. Backspace removes the preceding character. Up and Down browse 12 commands and restore the original draft. Lines hold up to 260 characters. A full line must be shortened or cleared after an overflow.

Use **Older** and **Newer** (F1 and F3) to page through 128 rows of output, **<** and **>** to pan and **Live** to return to the latest output. Resize to at least 500 pixels wide for all 80 columns. Tab cycles windows from a terminal. F2 opens another terminal. Esc stops output, clears a draft or closes an idle terminal. At a page break, Space, Return or **More** continues and **Stop** cancels.

## Browse a disk

Double-click a drive to browse it. With the keyboard, use Tab to select a drive and Return to open it.

Each physical drive has one folder window. Open a folder in place, then use **Parent** to return to the previous page and selection. Click [**List**](../../docs/furydesk/list-03.png) for file types, exact byte lengths and read-only flags. **Icons** switches back. Both views show up to eight entries in disk order. The footer shows the page number and information about the selected entry.

Selecting a drive once shows its label, physical path, format, capacity and access. **Files** opens the selected drive at its root. Use **Window** to raise an existing folder without changing its location. If you replace a disk, FuryDesk clears that drive’s listing. Open the drive again to inspect the new disk, even if it has the same label.

Opening an executable shows the launch review. Other files open in detail view.

Click a window to bring it forward. The active title is teal. Drag the title to move or the lower-right grip to resize. Release to apply the outline. The overlapping squares in the upper-right corner send the front window to the back or raise a covered window. Closing and reopening a window preserves its position and size for the session.

## Manage files

Open a folder and choose **Actions** or press **Space**. The letters on the buttons are shortcuts when that folder has focus. Use a writable working disk. Keep backups of important files.

![Native Actions strip with Copy, Paste, New dir, Rename and Delete](../../docs/furydesk/actions-05.png)

| Key | Action |
|---|---|
| C | Remember the selected file and its original disk |
| B | Paste into the current folder |
| M | Create a folder |
| E | Rename the selected entry |
| X | Delete the selected file permanently |

Drag a file onto a folder icon, another folder window or a drive on the shelf. A drive opens at its root. Dropping on blank space in the same folder does nothing. The dashed preview occupies a free slot when one is visible. It creates no entry. The original file stays in place.

![Native preview of GUIDE.TXT being copied to WORK with Cancel initially selected](../../docs/furydesk/copy-05.png)

**Cancel** starts selected. Click the operation button or press **Tab** and **Return** to approve. **Esc** cancels before the write starts. For a new name, type up to 12 characters, then choose **Review**. Spaces, slash, backslash, colon and the names `.` and `..` are invalid. Root `BOOT.EXE` is protected from renaming and deletion. You cannot overwrite entries, copy or delete a directory, or rename a folder in use by an open window.

Try these commands from the root of a writable copy of the supplied floppy. Each line opens its own review.

```text
MD WORK
COPY GUIDE.TXT WORK/
REN WORK/GUIDE.TXT NOTES.TXT
DEL WORK/NOTES.TXT
```

Keep both disks mounted while the busy message is visible. The ROM performs one synchronous operation at a time. After a failed write, inspect the destination before retrying. To check an unmounted working image, run `python3 sdk/furydisk.py check --tree image.f32` or `python3 sdk/furydisk.py check image.f256`. A power loss or interruption can require recovery. Internal floppy saves use the emulator's normal write and save controls.

## Start from floppy

[Build the release](../../BUILDING.md) and mount `build/FuryDesk.f32` in the internal drive. Read-only is fine. Restart with internal boot enabled, or type `DISKLOAD` at READY. Hold Shift during restart to skip automatic startup.

| Action | Mouse | Keyboard |
|---|---|---|
| Choose a theme or save the layout | Prefs | F4 |
| Show Quick Help | ? | F6 |
| Open the calculator | Calc | F5 |
| Open a terminal | Terminal or Terminal here | T outside a terminal, or F2 |
| Inspect a drive | Select its icon | Tab cycles drives |
| Show the current drive | Drives | D |
| Browse the selected drive from its root | Double-click the drive, Open or Files | F, or Return in Drive information |
| Select an entry | Click an icon or list row | Arrow keys |
| Enter a folder, review a program or show file details | Double-click an entry | Return |
| Return to the enclosing folder | Parent | Backspace |
| Previous or next page | Prev or Next | P or N |
| Switch between icons and list | List or Icons | V |
| Show version and display information | About or the FuryDesk mark | A |
| Cycle window focus | Window → Next window | W |
| Reset window positions and sizes | Window → Reset layout | L |
| Refresh the focused folder or rescan drives | Refresh in Drive information rescans drives | R |
| Dismiss the Window menu or cancel a drag | Click outside the menu to dismiss it | Esc |
| Close a window | Upper-left square or Close | Esc closes the front window |
| Exit to FuryOS | Quit | Q outside terminals, or Esc with no windows open |

After quitting, type `RUN` to reload FuryDesk if the original medium is still mounted. To run another disk, insert it and type `DISKLOAD`. An unlabeled floppy shows **DISK** on the desktop and **Untitled** in Drive information. Duplicate labels use physical names so both drives can be identified.

## Start from HD

An HD keeps the internal floppy available. Extract [the system kit](../../docs/FuryDesk_Install.md) into a fresh folder, or create a working HD from source with an unused output name.

```sh
cmake --build --preset release --target furydesk_system --parallel 4
python3 demos/furydesk/system.py build --install MyDesk.f256
```

The build regenerates `build/FuryDeskSystem.zip`. The installer checks the HD and refuses to overwrite an existing file. Install a FuryDrive HD-256 in FuryLink 2, attach the working image and select that slot under **Hardware → Startup Order → Try First**. Restart. Drive information should identify SYSTEM as the system disk even with a game floppy inserted.

The HD includes DeskCalc, two executable examples, the coastal artwork, a WORK directory and `DOCS/RECOVERY.TXT`. The kit also contains a clean FuryDesk floppy. Keep the ZIP for recovery and store the working disk outside the build directory.

## Implementation and verification

- [main.asm](main.asm) runs on Core 0. The ROM cursor tracks the mouse independently. [drives.inc](drives.inc) watches media generations and presence, then reads metadata through INT 3 selector 11. The icon list always includes the internal drive.
- [terminal.inc](terminal.inc) keeps four 896-byte records at DRAM offset `0x1200`. Each owns a 16 KiB arena in bank 17 for transcript rows, styles, history and pager state. Bank 18 stays reserved for the ROM. [editor.inc](editor.inc) routes text to the focused terminal and suppresses key repeats that cross a focus change.
- [shell.inc](shell.inc) parses typed commands and resolves paths. [term_io.inc](term_io.inc) schedules one directory batch or up to 512 bytes of text per step. TYPE opens, seeks, reads and closes before returning to the event loop. A paused reader holds no ROM handle. A terminal listing takes the single continuation, so the browser restarts on its next cache miss.
- [term_draw.inc](term_draw.inc) keeps the prompt visible while browsing the transcript. [damage.inc](damage.inc) tracks pending repairs and visible line numbers on each display page. Typing normally repaints only the prompt band. New output scrolls surviving rows with a single Prism COPY within the inactive page. Panning or paging back redraws the text. A front folder can update independently too. Changes to the stack or a covering menu take precedence.
- [file_paths.inc](file_paths.inc) shares the shell path resolver. [file_input.inc](file_input.inc) handles folder actions and drags. [file_draw.inc](file_draw.inc) draws review, busy and error strips over the active window. [file_service.inc](file_service.inc) checks records and media before and after review, then submits one [guarded mutation](../../docs/FuryOS.md#guarded-file-management-request-v2). The request and clipboard workspace begins at `0x4F00`.
- [directory.inc](directory.inc) uses INT 3 selector 14 with one 528-byte request at DRAM offset `0x400`. The five views at `0x4000` each keep 512 bytes for geometry, path, selection and eight copied entries. An additional 256 bytes per view at `0x4A00` remember the selection in each ancestor. Hardware identity changes cancel the affected listing.
- The ROM supports one continuation. Forward paging can reuse it. Previous pages and listings that lost the cursor replay from the start, skipping visible rows. A lookahead skips hidden entries and the parent record before enabling Next. Long or fragmented directories can take longer. The desktop draws a reading notice and polls input between synchronous ROM calls.
- [browser.inc](browser.inc) handles navigation and measures the 18-frame double-click interval with the sample clock. It shares cell geometry with [folder_draw.inc](folder_draw.inc). Long paths retain the physical prefix and the tail. A path over 127 bytes leaves the current folder intact.
- [windows.inc](windows.inc) keeps stacking order separate from window geometry. Hit testing walks front to back. A drag captures the pointer and updates a temporary rectangle. Only release commits the geometry. A keyboard overflow cancels the gesture.
- [frames.inc](frames.inc) draws the windows back to front using shared controls and repeating 64-pixel borders. The minimum dimensions are 360 × 202 for folders, 360 × 124 for terminals and Drive information and 288 × 124 for About. The menu strip and four-pixel shadow stay on screen.
- [render.inc](render.inc) uses the [SDK canvas](../../sdk/furydesk/canvas.inc) to send Prism commands via DMA 2. Each page remembers its previous window bounds, menu and drag outline. [occlusion.inc](occlusion.inc) subtracts opaque window rectangles from background repairs and client fills. A window can be skipped entirely when a higher one also covers its shadow. While Prism paints a frame, Core 0 prepares the next batch of text. It waits before reusing the VRAM list or flipping the display. During a drag, a clean page needs only the old and new outline edges. Prism XOR toggles the high bit of each affected pixel to select a contrasting color. A second pass restores the original indices.
- [help.inc](help.inc) uses the original boot drive and media generation to offer a shortcut to the system root.
- [calculator.inc](calculator.inc) routes the desktop’s modal input and drawing to [DeskCalc](../deskcalc/calculator.inc). The calculator and Prefs share [button drawing and hit testing](../../sdk/furydesk/widgets.inc).
- [prefs.inc](prefs.inc) allocates two 1,024-byte slots on first Save. Each has six little-endian words (magic `0x4446`, version 1, wrapping sequence, payload end offset 100, theme and count 11), then eleven rectangles of four words each in `cfg_windows` order. A rotate-left-and-add checksum at byte 1,022 covers the preceding 511 words including zero padding. The guest validates bounds before using the newest valid record. It updates the other slot, closes to sync external media, then reopens and compares all 1,024 bytes. Internal floppy persistence still follows the emulator’s normal save policy. This protects against some interrupted writes. Keep backups.
- [build.py](build.py) packs code, state, palette, layout tables and three VRAM segments into one FM16 v2 executable. The coastal wallpaper, font and icons are original FM-16 artwork. See the [project licenses and credits](../../THIRD_PARTY_NOTICES.md#fm-16).

| Allocation | Bytes |
|---|---:|
| PRAM code | 25,088 |
| Preloaded DRAM state and tables | 13,209 |
| Cached background at VRAM offset `0x80000` | 256,000 |
| Window, icon and glyph tiles at `0xC0000` | 196,134 |
| Preferences, calculator and Help artwork at `0xFA000` | 24,532 |
| Complete executable with header and padding | 515,584 |

Pages A and B start at VRAM offsets `0` and `0x40000`. The command list is staged at DRAM offset `0x6800` and uploaded to VRAM offset `0xF0000`, using at most 38 KiB below the preferences artwork. Dense screens submit multiple batches to the same back page before flipping. The Core 0 stack descends from `0x13F000`. The executable stores no page buffers.

Run `ctest --preset release -R furydesk_native -V` after building. The native test observed the first flipped page by 76,410,000 ticks from floppy and 53,610,000 ticks from HD, including startup. That is about 3.18 and 2.23 seconds respectively at 24 MHz. The first page of a fragmented, two-cluster HD directory took 4,400,000 ticks (0.18 seconds), including the reading notice and final repaint. The test compares incremental updates with a full repaint and checks the outline pixels on alternating pages. It also exercises eight overlapping windows, pagination on both filesystems, duplicate labels, nested paths, a disk replacement during a listing, repeat launch and Shift recovery. Terminal checks cover focus changes during key repeat, editing, history wraparound, long and binary output, stopping TYPE and removing a disk at a page break.

The file tests run folder and terminal actions on disposable writable media and check the output trees and copied bytes with both SDK filesystem readers. They exercise a changed source record, full, corrupt and read-only media, and disk replacement during confirmation, just before INT 3 and at the final controller store. The replacement images must be byte-for-byte unchanged.

The [system test](../../tests/furydesk_system.py) extracts the shipping kit, boots a disposable copy, checks startup priority and recovery, then verifies saved preferences and the original files offline.

The [SDK test](../../tests/furydesk_sdk.py) unpacks `build/FuryDeskSDK.zip` and rebuilds the example with isolated Python imports. [Native checks](../../tests/furydesk_sdk.inc) compare panel pixels across the two adapters, verify calculations and key transitions, and check terminal focus after dismissal.

The [launch tests](../../tests/furydesk_launch.py) check the bundled ROM and a temporary compatibility fixture with INT 5 disabled. The [preference checks](../../tests/furydesk_prefs.inc) exercise both filesystems, sequence wrap, invalid geometry, corruption, read-only operation and a disk swap during creation. Use `ctest --preset release -R furydesk_launch -V` after building the release.

## GUI timing

Run `cmake --build build --target furydesk_benchmark` from the repository root after configuring the release build. The [benchmark](../../tests/furydesk_bench.cpp) boots a [temporary SYSTEM HD](../../tests/furydesk_bench.py) with three files in ART. It warms both display pages, measures a fourth `DIR`, types `HELP` and opens another terminal. The last pass also changes focus, opens the Window menu and moves a window.

These are emulated milliseconds from input to the final flip and return to input wait at 24 MHz and 60 Hz. Times include frame alignment. The benchmark samples ROM execution and Prism activity every 1,000 ticks. Those counters can overlap.

| Action with four terminals | 0.4 | 0.4.1 |
|---|---:|---:|
| Open fourth terminal | 83.33 | 33.33 |
| `DIR` including the reading notice | 216.67 | 83.33 |
| First key after `DIR` | 83.33 | 16.67 |
| Next key | 16.67 | 16.67 |
| Execute `HELP` | 83.38 | 16.71 |
| Cycle focus | 83.33 | 33.33 |
| Open Window menu | 83.29 | 33.29 |
| First drag outline | 83.29 | 33.29 |
| Next drag outline | 16.67 | 16.67 |
| Drop window | 83.33 | 33.33 |

In 0.4.1 the same listing took 83.33 ms with one, two, three or four terminals open. With four terminals, Prism time for the listing fell from about 125 ms to 9 ms. ROM time stayed near 44 ms. Disk layout, directory size and media type still affect the result.

A prototype alternated two 20 KiB DRAM buffers and sent each buffer address and length to Core 1. The worker handled DMA 2, submitted the list to Prism and acknowledged completion. It matched the single-core pipeline on every measured action. FuryDesk keeps Core 1 parked while the desktop is active.

The [FuryDesk plan](../../docs/FuryDesk_Plan.md) covers the [launch contract](../../docs/FuryDesk_Plan.md#int-5-version-1) and the [proposed FuryOS 3.0 startup experience](../../docs/FuryDesk_Plan.md#what-boots-in-furyos-30).
