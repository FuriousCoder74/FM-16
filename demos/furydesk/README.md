# FuryDesk 0.3

FuryDesk boots into a native 640 × 400 desktop on FuryOS 2.1. Double-click a drive to browse its files. With the keyboard, use Tab to select a drive and Return to open it.

![FuryDesk displaying the SYSTEM volume with ART selected on the FM-16](../../docs/furydesk/desktop-03.png)

## Browse a disk

Each physical drive has one folder window. Open a folder in place, then use **Parent** to return to the previous page and selection. Click [**List**](../../docs/furydesk/list-03.png) for file types, exact byte lengths and read-only flags. **Icons** switches back. Both views show up to eight entries in disk order. The footer shows the page number and information about the selected entry.

Selecting a drive once shows its label, physical path, format, capacity and access. **Files** opens the selected drive at its root. Use **Window** to raise an existing folder without changing its location. If you replace a disk, FuryDesk clears that drive’s listing. Open the drive again to inspect the new disk, even if it has the same label.

The browser is read-only. Opening a file shows its details. Editing files and launching programs from the desktop are later milestones.

Click a window to bring it forward. The active title is teal. Drag the title to move or the lower-right grip to resize. Release to apply the outline. The overlapping squares in the upper-right corner send the front window to the back or raise a covered window. Closing and reopening a window preserves its position and size for the session.

## Start from floppy

[Build the release](../../BUILDING.md) and mount `build/FuryDesk.f32` in the internal drive. Read-only is fine. Restart with internal boot enabled, or type `DISKLOAD` at READY. Hold Shift during restart to skip automatic startup.

| Action | Mouse | Keyboard |
|---|---|---|
| Inspect a drive | Select its icon | Tab cycles drives |
| Show the current drive | Drives | D |
| Browse the selected drive from its root | Double-click the drive, Open or Files | F, or Return in Drive information |
| Select an entry | Click an icon or list row | Arrow keys |
| Enter a folder or show file details | Double-click an entry | Return |
| Return to the enclosing folder | Parent | Backspace |
| Previous or next page | Prev or Next | P or N |
| Switch between icons and list | List or Icons | V |
| Show version and display information | About or the FuryDesk mark | A |
| Cycle window focus | Window → Next window | W |
| Reset window positions and sizes | Window → Reset layout | L |
| Refresh the focused folder or rescan drives | Refresh in Drive information rescans drives | R |
| Dismiss the Window menu or cancel a drag | Click outside the menu to dismiss it | Esc |
| Close a window | Upper-left square or Close | Esc closes the front window |
| Exit to FuryOS | Quit to READY | Q, or Esc with no windows open |

After quitting, type `RUN` to reload FuryDesk if the original medium is still mounted. To run another disk, insert it and type `DISKLOAD`. An unlabeled floppy shows **DISK** on the desktop and **Untitled** in Drive information. Duplicate labels use physical names so both drives can be identified.

## Start from HD

An HD keeps the floppy drive available. The release build also produces `build/FuryDesk.exe`, the FM-16 executable used on the disk. From the repository root, create a fresh system HD using unused output names.

```sh
python3 sdk/furydisk.py create-hd build/FuryDesk-blank.f256 --label SYSTEM
python3 sdk/furydisk.py add build/FuryDesk-blank.f256 BOOT.EXE build/FuryDesk.exe build/FuryDesk-0.3.f256
python3 sdk/furydisk.py check build/FuryDesk-0.3.f256
```

Install a FuryDrive HD-256 in FuryLink 2, attach the new image and enable that slot in **Hardware → Startup Order**. Leave the internal drive first to boot a game whenever a game disk is inserted. Restart with the floppy drive empty to start FuryDesk. From READY, use `RUN LINK2:/BOOT.EXE`. See [startup and recovery](../../docs/FuryOS.md#startup-and-recovery) for other configurations.

## Implementation and verification

- [main.asm](main.asm) runs on Core 0. The ROM cursor tracks the mouse independently. [drives.inc](drives.inc) watches media generations and presence, then reads metadata through INT 3 selector 11. The icon list always includes the internal drive.
- [directory.inc](directory.inc) uses INT 3 selector 14 with one 528-byte request at DRAM offset `0x400`. The five views at `0x4000` each keep 512 bytes for geometry, path, selection and eight copied entries. An additional 256 bytes per view at `0x4A00` remember the selection in each ancestor. Hardware identity changes cancel the affected listing.
- The ROM supports one continuation. Forward paging can reuse it. Previous pages and listings that lost the cursor replay from the start, skipping visible rows. A lookahead skips hidden entries and the parent record before enabling Next. Long or fragmented directories can take longer. The desktop draws a reading notice and polls input between synchronous ROM calls.
- [browser.inc](browser.inc) handles navigation and measures the 18-frame double-click interval with the sample clock. It shares cell geometry with [folder_draw.inc](folder_draw.inc). Long paths retain the physical prefix and the tail. A path over 127 bytes leaves the current folder intact.
- [windows.inc](windows.inc) keeps stacking order separate from window geometry. Hit testing walks front to back. A drag captures the pointer and updates a temporary rectangle. Only release commits the geometry. A keyboard overflow cancels the gesture.
- [frames.inc](frames.inc) draws the windows back to front using shared controls and repeating 64-pixel borders. The minimum dimensions are 360 × 202 for folders, 360 × 124 for Drive information and 288 × 124 for About. The menu strip and four-pixel shadow stay on screen.
- [render.inc](render.inc) sends Prism commands via DMA 2. Each page remembers its previous window bounds, menu and drag outline. After the first full background copy, a scene update restores those bounds and the icon area before redrawing. During a drag, a clean page needs only the old and new outline edges. Prism XOR toggles the high bit of each affected pixel to select a contrasting color. A second pass restores the original indices.
- [build.py](build.py) packs code, state, palette, layout tables and two VRAM segments into one FM16 v2 executable. The coastal wallpaper, font and icons are original FM-16 artwork. See the [project licenses and credits](../../THIRD_PARTY_NOTICES.md#fm-16).

| Allocation | Bytes |
|---|---:|
| PRAM code | 8,256 |
| Preloaded DRAM state and tables | 5,432 |
| Cached background at VRAM offset `0x80000` | 256,000 |
| Window, icon and glyph tiles at `0xC0000` | 122,534 |
| Complete executable with header and padding | 393,216 |

Pages A and B start at VRAM offsets `0` and `0x40000`. The command list is staged at DRAM offset `0x5000` and uploaded to VRAM offset `0xE0000`, leaving 8,538 bytes free after the graphics tiles. The Core 0 stack descends from `0x13F000`. The executable stores no page buffers.

Run `ctest --preset release -R furydesk_native -V` after building. The native test observed the first flipped page by 68,410,000 ticks from floppy and 49,610,000 ticks from HD, including startup. That is about 2.85 and 2.07 seconds respectively at 24 MHz. The first page of a fragmented, two-cluster HD directory took 5,200,000 ticks (0.22 seconds), including the reading notice and final repaint. The test compares incremental updates with a full repaint and checks the outline pixels on alternating pages. It also exercises seven overlapping windows, pagination on both filesystems, duplicate labels, nested paths, a disk replacement during a listing, repeat launch and Shift recovery.

The [FuryDesk plan](../../docs/FuryDesk_Plan.md) covers terminals, file operations and application launching in later milestones.
