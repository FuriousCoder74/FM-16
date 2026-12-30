# FuryDesk · Architecture and design plan

**Design direction agreed · 29 December 2026 · FM-16 baseline `cc7dead`**

FuryDesk is a disk-loaded, single-tasking desktop for the FM-16. **FuryOS 2.1 stays in ROM.** Boot the desktop from a system HD or an internal F32. Keep direct game boot, Shift for recovery and the ordinary READY prompt. Use **FuryOS 3.0** as the eventual system release name and **FuryDesk** as the name users see on its desktop.

**Agreed direction.** Use the illustrated desktop and terminal designs below. Build the window manager, browser and terminals before file editing. Keep the desktop usable on the original FuryOS 2.1 ROM. The approved [guarded file service](FuryOS.md#guarded-file-management-request-v2) enables 0.5 writes on updated 2.1 systems. The reviewed [launch service](#launch-and-return) ships in the main emulator. Earlier ROMs retain the READY workflow.

**Implemented through 0.9.** [Boot instructions, native screenshots and memory measurements](../demos/furydesk/README.md) cover the desktop, four independent terminals and shared file operations. The illustrations below show the design targets. See the [native copy preview](furydesk/copy-05.png) for the 0.5 interaction.

## What boots in FuryOS 3.0?

**Keep the 32 KiB FuryOS 2.1 ROM.** It initializes the machine, follows startup order, loads programs and supplies the READY monitor, filesystem and launch services. The current 2.1 build already includes guarded writes and direct launch. Original 2.1 builds can still start the desktop with reduced functionality. No 3.0 ROM or new hardware is needed for a graphical boot.

**Proposed 3.0 installation default.** A fresh, explicitly configured FuryOS 3.0 system would start directly in FuryDesk. Install a trusted system HD with FuryDesk as its root `BOOT.EXE`, remember the HD attachment and put it first in Startup Order. The ROM then loads the desktop into program RAM on each start. Existing emulator setups keep their selected order. The unconfigured emulator currently tries the internal F32 only. Version 0.9 makes no change to startup defaults.

| Startup choice | User experience |
|---|---|
| System HD first | Start in FuryDesk even with a game floppy inserted. Launch a compatible game from the desktop |
| Internal F32 first, system HD second | A bootable floppy starts directly. With the drive empty, start in FuryDesk |
| FuryDesk floppy in the internal drive | Boot the GUI without an HD. Keep the floppy inserted to save preferences or return from another program |
| Hold Shift during startup, or choose Always Start at READY | Go directly to the command monitor for one boot or every boot, respectively |
| No eligible boot image | Reach READY. An invalid filesystem or failed load reports the failing device and stops the search |

To try the HD-first setup, attach a [system HD](FuryDesk_Install.md) and choose **Hardware → Startup Order → Try First** for its slot. Restart. Quit in FuryDesk returns to READY. For an HD in slot 2, `RUN LINK2:/BOOT.EXE` starts a new desktop. See [startup and recovery](FuryOS.md#startup-and-recovery) for platform controls and write access.

**What stays running?** Built-ins share the desktop process. Opening Calculator leaves terminal drafts and windows in memory. A standalone program replaces the desktop and can use the machine. A normal Core 0 exit reloads FuryDesk and its saved preferences. Open terminals and unsaved work do not survive this handoff.

## A session worth building first

1. Boot with an empty internal drive and a trusted system HD in FuryLink 2. Open SYSTEM. The window shows the physical drive and access mode alongside the volume label.
2. Select ART and choose **Open Terminal Here**. Run `DIR`. Open a second terminal on the internal disk after inserting a data floppy. Type half a command and switch windows. Both prompts, cursors, histories and scroll positions survive.
3. Drag a file from ART to the floppy. Check its proposed location in WORK, then choose **Copy here**. Both the folder view and the next terminal listing show the result. The original stays put.
4. Eject the floppy. Its windows say **Media removed**. Clear selections and cancel pending requests for the old disk. Opening the replacement starts at its root.
5. Choose **Desk → Quit to READY**. On this system HD, `RUN LINK2:/BOOT.EXE` starts a fresh desktop. Holding Shift on reboot still enters the monitor.

## Look and interaction

These original 640 × 400 mockups use illustrative files and at most 70 RGB565 colors per screen. The design borrows the spatial organization of early home-computer desktops. A small spectrum mark, a coastal dusk backdrop, warm gray window frames and dark indigo text give the FM-16 its own identity.

![FuryDesk with the SYSTEM folder and a terminal in its ART directory](furydesk/desktop.png)

### Desktop and folders

- A single menu strip carries **Desk**, **File**, **View** and **Window**. Reserve the right end for the hardware activity indicators. Desk opens terminals and preferences or quits. File acts on the focused selection. View switches between icons and details. Window lists every open window, including obscured ones.
- Drives line up along the right edge. Display both label and physical ID when labels collide. Show an empty internal drive as empty. Give missing media, write protection and errors distinct symbols and words. Hide empty external slots by default.
- A title bar has Close on the left and a depth control on the right. The depth control sends the front window to the back or brings a covered window forward. Click a window to raise and focus it. Use a solid title, a focus mark and a visible caret to distinguish the active window. Drag its title to move, its lower-right grip to resize. Clamp the title and recovery controls on screen. Escape cancels a drag.
- Single-click selects. Double-click or Return opens. Start with a 4-pixel drag threshold and an 18-frame double-click interval on the same item. Tab cycles controls, arrows navigate, Escape dismisses, and a Window menu command cycles focus. Make all essential actions available with one mouse button. Test keyboard shortcuts against Mac, Windows and Pi host bindings before freezing them.
- Start with a 20-pixel menu, 18-pixel title bands, 16-pixel controls, 32 × 24 icon drawings and a 6 × 12 text grid. Use a mixed-case bitmap font with distinct `0/O` and `1/I`. Allow all 12 filename characters. A resizable terminal can reach 80 columns in 480 content pixels. A plain backdrop remains available.

### Terminals are desktop windows

![Two independent terminal windows, one on each drive](furydesk/terminals.png)

Each window owns a prompt, canonical directory, media generation, editable line, history ring, scrollback, viewport and cursor. **Only the focused window receives typing.** All windows can be moved, raised and repainted between operations. No guest process, second CPU or copy of the ROM monitor is allocated per terminal.

- **First commands** — `HELP`, `CLS`, `PWD`, `CD`, `DIR`, `VOLUMES`, `TYPE` and `EXIT`. EXIT closes one terminal. Relative paths resolve against that terminal. Normalize `..` without walking above root. New Terminal Here inherits the selected folder. Use absolute physical paths for I/O. Show unsupported commands explicitly.
- **File commands** — Add `MD`, `REN`, `COPY` and `DEL` through the same validation and confirmation path as the file manager. Preserve monitor-style `DEL name YES` as explicit confirmation. Leave FORMAT, DISKCOPY and raw hardware control at READY. Use the same launch review for `RUN path.EXE` and opening an executable.
- **Text** — Keep 128 rows of 80 one-byte cells per terminal, row-level styling and 12 recent commands of up to 260 characters. Narrow windows pan long rows and keep the caret visible. Page through TYPE in bounded chunks. Sanitize control bytes and offer to stop binary output. Never pass file text to the command parser.
- **Responsiveness** — One foreground operation at a time. Drain input and service repaints between directory pages and text chunks. Synchronous ROM calls can block the entire desktop. Show busy feedback *before* entering a long call. Do not promise a progress percentage, a working Cancel during a synchronous copy, or background shells.

### Copy and error handling

![WORK shows a dashed DUSK.ART preview and an inline strip with the file size, source and destination folders, Cancel and Copy here](furydesk/copy.png)

**Proposed copy interaction.** Keep the source visible. On drop, activate the destination folder and draw a dashed preview in the next icon position or list row. Open a dark strip just above its status line using the terminal colors. Show the filename once in the strip, its size and the two folder paths joined by an arrow. Wrap long paths onto extra lines so both physical destinations remain identifiable. A drop on a drive icon opens its root first.

The preview has no disk entry and does not change the item count. **Cancel** has initial keyboard focus. Escape or closing the view dismisses the preview. Require a separate click or keyboard activation of **Copy here** to write. While the ROM is busy, show **Copying…** in the same strip. Refresh the directory on success and select the real entry. On failure, remove the preview and show the error there. A terminal copy uses the same confirmation rules within its own window.

Dragging between folders always proposes a copy, even on the same volume. A drop in the same folder has no effect. Keyboard Copy and Paste use a reference to the source. Reject overwrites, recursive operations and read-only destinations. Defer cross-folder moves, Trash and Undo until recovery semantics are defined. Rename stays within one directory. Delete is permanent and file-only, with a separate confirmation naming the target.

On a failed operation, dismiss the busy state, keep the source selection where valid, invalidate affected listings and explain the next safe step. Distinguish observed conditions such as a changed disk from the ROM's generic failure. Never infer “disk full” from status 1 alone. A power loss during metadata writes may still require an offline filesystem check.

## Software architecture

FuryDesk is one native FM16 v2 executable. Use modular FuryASM initially, with a small set of documented register conventions, fixed pools and explicit bank addresses. [FuryCC](FuryCC.md) near pointers address only the first DRAM bank. Evaluate C for isolated routines after the memory layout is proven. Keep the host frontends out of desktop rendering and guest file decisions.

| Component | Owns | Boundary |
|---|---|---|
| Startup and platform | Entry, stacks, Prism mode, cursor, input, timers, orderly exit | One place for MMIO, DMA, traps and register preservation |
| Event loop and window manager | Focus, stacking, pointer capture, modal state, timers, changed rectangles | Dispatch to modal dialog, captured control or frontmost hit. Send keys to focus only |
| Graphics and controls | Text, icons, menus, scrollbars, lists, dialogs, clipping | Views emit drawing requests within a clip. They never flip a page or touch disk |
| Shell and built-ins | Desktop, volume and folder views, terminals, preferences | Own view state. Send typed requests to one file service and consume results |
| File service | Paths, volume identities, directory cache, open handle, serialized jobs | Core 0 alone calls INT 3. Publish invalidations to all views after a change |
| Application handoff | Direct launch with READY fallback on older ROMs | No writes to protected PRAM or jumps into private ROM labels |

**0.8 source layout.** The [desktop](../demos/furydesk/main.asm) owns the loop, focus and window stack. Prefs and the built-in calculator use the same [static SDK](../sdk/furydesk/README.md) for controls and drawing. The [standalone example](../demos/deskcalc/build.py) links the same calculator source with its own event loop. The [SDK test](../tests/furydesk_sdk.py) rebuilds the application from the packaged sources in isolation, then checks both native adapters.

**Example request.** A terminal `COPY` and a folder drop both produce a request containing source and destination paths, physical drive IDs and media generations. The file service checks the source and destination, obtains confirmation, checks again and invokes selector 17 once. It publishes a directory change on success. Views refresh their own rows and keep independent selection and scroll state. A file that disappears before confirmation cancels the request.

**Loop.** On Core 0, drain KEY press/release events, sample MX/MY/BUTTONS, dispatch events, advance one bounded job step and compose changed regions. Sleep on input, frame or device events while idle. Recover from KEY_OVERFLOW by abandoning partial gestures and resampling held keys. The mouse exposes current button state. Do not synthesize a click from a blocked interval. After a modal operation wait for release before arming controls. Use automatic 16 × 16 hardware cursor tracking. Keep Core 1 parked initially. Reserve DMA 1 for ROM files and DMA 2 for display-list uploads.

**Initial limits.** Eight windows including at most four terminals, one modal dialog, one selection per view and one file operation. Report exhausted capacity without losing existing state. Keep window IDs stable while stacking order changes. Store model data sufficient to redraw every exposed region. A window never owns a full-screen bitmap.

### Display and performance

Use Prism mode 4, 640 × 400 indexed pixels, stride 640, 256 RGB565 entries. Give desktop controls a fixed palette range and keep the remainder for wallpaper, icon art and previews. Neither a foreground window nor a preview can replace another window's colors. The overlay cursor and drive indicators have their own palettes.

| VRAM offsets, end exclusive | Bytes | Use |
|---|---:|---|
| `00000–40000` | 262,144 | Page A, 256,000 visible |
| `40000–80000` | 262,144 | Page B, 256,000 visible |
| `80000–C0000` | 262,144 | Backdrop cache, 256,000 visible |
| `C0000–F0000` | 196,608 | Bitmap glyph sheets, icons, controls |
| `F0000–FA000` | 40,960 | Command batches up to 38 KiB, reused after GPU completion |
| `FA000–100000` | 24,576 | Preferences, calculator and Help artwork |

One frame is 400,000 master ticks at 60 Hz. These isolated measurements from the release emulator at `cc7dead` exclude building commands, uploading lists, waiting for a flip and running the desktop.

| Prism operation | Master ticks | Frames |
|---|---:|---:|
| Fill 640 × 400 | 406,502 | 1.02 |
| Copy 640 × 400 | 609,638 | 1.52 |
| Copy 384 × 160 | 146,438 | 0.37 |
| Copy 384 × 12 | 11,014 | 0.028 |
| Fill 32 × 32 | 1,734 | 0.004 |

**Rendering rule.** Keep separate invalid regions for each page. Add old and new bounds, including shadows, to both sets on every change. Rebuild only the back page's pending areas from the backdrop through windows in stacking order. Use clipped, byte-oriented Prism commands. Wait for successful GPU completion, then request FLIP and wait for the line-zero latch before reusing the old front page. Never clear both sets on one flip. Merge overlapping rectangles and fall back to a full repaint on overflow. A slow repaint can span several frames with the previous complete frame still visible.

Use a narrow outline during move and resize. Invalidate its four edges instead of its whole bounding box. Repaint the exposed area when released. Measure input-to-visible-change separately from render cost. Initial targets are a caret or selection update within two refreshes while idle, an outline tracking at 30 Hz or better and no stale pixels after alternating pages. Treat these as test targets.

<details>
<summary>Reproduce the Prism measurements</summary>

Build the release emulator and use a disposable guest patterned on [tests/prism.asm](../tests/prism.asm). Preload a single command plus END at VRAM offset 0, with layers and raster slots off. Use mode 4, LIST and LIST_H zero, WORDS 12. Each case runs independently from a cold internal boot.

```asm
; Change W and H per row. Use one command followed by END.
.word 2,10,0,4,W,H,640,0,8,640
; For FILL substitute .word 1,10,0,4,W,H,640,9,0,0
.word 0,2
```

Acknowledge and wait for VBLANK (128), then load R0 with 1. Use FuryDbg `until 0` to stop at the SUBMIT store, then at the success HALT. Between the stops poll GPU with LD, CMP and JZ while status is 1, then use LDI, CMP and JNZ to reject any status other than 2. Subtract the two tick values. The starting tick here was 44,800,007. See [scan scheduling](../core/machine.hpp), [Prism](../core/video.cpp) and [flip handling](../core/input.cpp).

</details>

### Program and data RAM

The table below is a planning budget. See the [0.9 implementation](../demos/furydesk/README.md#implementation-and-verification) for the current low-bank allocations. Keep the executable small for floppy startup. Aim for at most 128 KiB of stored PRAM at the first usable release, with 256 KiB as the architectural ceiling. Use `--exe-version 2` and explicit far calls where required. Generate the backdrop or load it separately. Avoid padding the boot image with empty framebuffers.

| DRAM address, end exclusive | KiB | Owner |
|---|---:|---|
| `100000–101000` | 4 | Aligned INT 3 request, path and volume buffers |
| `101000–105000` | 16 | Synchronous file data and text staging |
| `105000–10D000` | 32 | Window/control pools, input, paths, jobs and preferences |
| `10D000–110000` | 12 | Command staging, dirty regions and event queue |
| `110000–120000` | 64 | Four 16 KiB terminal arenas, initialized after load |
| `120000–130000` | 64 | Keep the whole bank free for firmware file workspace |
| `130000–138000` | 32 | Directory pages and view indexes |
| `138000–13C000` | 16 | Spare space and guard patterns |
| `13C000–13F000` | 12 | Descending Core 0 stack, initial SP `0x13F000` |
| `13F000–140000` | 4 | Leave untouched, includes ROM session and IRQ state |

Only the first 64 KiB of DRAM can be preloaded. Initialize higher arenas at runtime. Each terminal's 10,240 bytes of cells plus 12 × 261 bytes of command history leave 3,012 bytes for the current command, directory, row attributes and editing state. Check stack high-water marks under nested dialogs and file errors. Leave ARAM and the combiner LUT unallocated.

### Filesystem rules

Build one adapter over the [FuryOS 2.1 file ABI](FuryOS.md#int-3-files). Share the same code between prompts, dialogs, icons and keyboard commands.

| Need | ROM interface | Desktop responsibility |
|---|---|---|
| Discover and refresh drives | 11, volume info | Key views by physical ID, generation and absolute path. Check presence, valid header and writable flags. Use labels only for presentation |
| Inspect or list | 13 and 14 | One aligned 528-byte v1 block, eight records per page. Honor count and end flag, handle 12-byte names without a terminator, hide hidden entries by default, turn `..` into Parent |
| Read text or settings | 9, 1, 3, 4 | Open, read bounded chunks, seek if needed, close. Never interleave another file operation with an open handle |
| Make folder, rename, copy, delete | 19 then 15–18 v2 | Resolve qualified paths within 127 bytes. Validate unused names and permissions. For delete require confirmation and flags = 1. Protect the boot file and reject directories |
| Save settings | 9 or 10, then 3, 2, 4, 12 | Open an existing file or create and open a fixed-length file. Seek, write in bounds, close, flush and verify by reopening. Internal F32 persistence is host-managed |

Normalize typed paths before validating the byte limit. Each new basename must fit 1–12 ASCII bytes in the range 33–122, excluding colon, slash and backslash. Reserve `.` and `..` for navigation. Match the ROM's uppercase spelling and reject overlong input without truncation.

The ROM allows one active directory continuation. A paused view retains copied rows and a logical offset. When another listing takes ownership, discard its predecessor's token and restart from zero on a cache miss. Cap the row cache, page large folders in disk order and avoid global sorting of partial data. Selector 14 scans the directory chain on each call. Benchmark a fragmented, multi-cluster HD directory before adding continuous scrolling.

Revalidate generations after a prompt and before a mutation. An ordinary view, terminal or clipboard reference goes stale on swap. Never retarget it by volume label. A disposable v1 control changed a replacement floppy inserted immediately before the trap. [Decision 045](Decisions.md#045--bind-confirmed-file-changes-to-their-media) closes this gap for the desktop. Native tests cover swaps during confirmation, immediately before the trap and at the controller write.

On busy, wait for the current owner to release the handle. On failure, close or clean up as the ABI permits, refresh and avoid automatic mutation retries. If closing a stale handle cannot recover, show a recovery path to READY.

## Boot, storage and application lifecycle

**System media.** Build a self-contained `BOOT.EXE` at the root of `FuryDesk.f32` and install the same binary on a disposable FuryFS2 system HD for tests. Prefer an HD for everyday use so the internal drive stays available for application disks. The selected boot order decides priority. External F32s are data drives for cold startup. Use `BOOT:/` for system resources, including after a qualified launch. No user HD should be formatted or altered by installation tests.

**Preferences.** Start with built-in defaults. Keep desktop preferences on the guest system volume, separate from host hardware settings. Use two preallocated 1 KiB slots in `BOOT:/DESK.CFG` with version, sequence, length and checksum. Update the older slot, close, flush where supported and read it back before reporting success. Load the newest valid slot. Missing, invalid or read-only media must still boot. Keep changes in memory and indicate when they cannot be saved. This mitigates torn writes without guaranteeing power-loss safety. Persist theme and window geometry first. Never persist terminal contents, pending commands, open handles or unconfirmed operations.

**Three execution paths**

| Action | What happens |
|---|---|
| Open a built-in | Dispatch a view in the current executable. Terminals, folders and preferences can coexist |
| Run a program with the original 2.1 ROM | Offer the exact qualified monitor command and a deliberate Quit to READY. Use `INT 1`. The user issues `RUN LINK2:/APPS/HELLO.EXE` or `DISKLOAD`. Return with the explicit desktop path. Bare RUN repeats the last program |
| Double-click a standalone program with the current ROM | Probe for an agreed service version first. Enable direct launch only when the ROM explicitly supports it |

The [trap table](FuryOS.md#calling-convention) and [exit code](../firmware/exit.inc) explain the boundary. INT 0 writes to the monitor's global display and INT 1 returns to the monitor unless the desktop armed a one-shot return. The monitor parser is not a reentrant terminal backend. An external executable can replace all PRAM and most working memory. Keeping a window manager alive on Core 1 does not solve that problem.

### Launch and return

**0.6 review complete.** The launch service is part of the standard FuryOS 2.1 ROM. Use the regular FM-16 app. It retains its own hardware configuration, mounted HD and startup order. Settings from the former preview app remain separate.

![FuryDesk reviews LINK2:/APPS/SQUARE.EXE with Cancel selected](furydesk/launch-06.png)

The [desktop](../demos/furydesk/launch.inc) displays the physical path and warns about losing terminal drafts and history. The current ROM offers Run. On [earlier ROMs](furydesk/ready-06.png), the desktop offers Quit and the exact command to type at READY. Both default to Cancel. Launch is single-tasking. A normal return reloads the desktop, enumerates media and restores the [saved theme and window geometry](../demos/furydesk/README.md#desktop-preferences).

#### INT 5 version 1

The [service](../firmware/handoff.inc) uses the existing loader, exit cleanup, filesystem code and media generation checks.

- Probe from Core 0 with `R0=0xFDE5`, `R1=0`, `INT 5`. Only `0xD610` through `0xD614` in R0 identify a supported host. The low digit is its physical device number. A caller must have loaded the root `BOOT.EXE` through the named loader. The desktop exceeds the legacy flat loader’s size limit and uses the named loader on both filesystems.
- To launch, use the same signature with `R1=1`. R2:R3 points to an even 160-byte block wholly in bank 16. R0 returns 1 for a malformed request, 2 for busy and 3 for a changed insertion detected before takeover. An unsupported signature, selector, worker, nested call or ineligible host returns `0xFFFF`. Returning calls preserve R1–R13.
- The service rejects an open file, outstanding read, active file service, running worker, active DMA or busy disk controller. After it accepts a request, execution never resumes at the caller’s next instruction. Load errors go to READY with PRAM locked.

| Byte offset | Length | Input |
|---|---:|---|
| 0 | 2 | Version 1, little endian |
| 2 | 2 | Physical index 0 for DISK or 1–4 for LINK1–LINK4 |
| 4 | 4 | Expected media generation, low word first. Zero high word for DISK |
| 8 | 24 | First 24 bytes from the reviewed directory record, including name, flags, cluster, size and timestamp |
| 32 | 128 | NUL-terminated, uppercase physical path including the filename, e.g. `LINK2:/APPS/HELLO.EXE` |

The desktop compares the reviewed record with a second stat. The ROM checks the target device, generation and directory record again after mounting. It arms a one-shot return only when the child loader commits. Ordinary Core 0 `INT 1` consumes that return **before** attempting the home load. A worker’s `INT 1` stops only that worker. Missing or replaced media, a changed record or a rejected image leave the user at READY. Reset and READY recovery clear the pending request. Bare `RUN` and `BOOT:/` follow the last successful load. HALT, faults and applications without an exit need a restart.

These checks identify an insertion and directory entry. They cannot detect in-place changes that preserve all compared metadata. Avoid host edits while mounted. The ROM’s reserved RAM is writable by guest code. This contract assumes cooperative programs.

#### Measurements and compatibility

The 32 KiB ROM has 1,708 bytes of explicit padding after adding the 1,206-byte handoff and strengthening alias checks. Handoff uses 88 reserved bytes at `0x13FE40–0x13FE97`, above cue state, plus the existing file service’s path buffer. No new hardware, resident PRAM or worker is required.

Run `ctest --preset release -R furydesk_launch -V` after a release build. The [fixtures](../tests/furydesk_launch.py) and [native checks](../tests/furydesk_launch.inc) cover both guest entry points, bad requests, an interrupt callback, Core 1 exit, a sentinel between launch state and the monitor stack, stale media, directory replacement, a reset during transfer, nested launch refusal and normal reload.

| Review case | Result on Mac |
|---|---|
| Unassigned INT 5 | The compatibility fixture shows the READY instructions and supports manual launch |
| F32 → v1 child, HD → nested v2 child and HD → F32 | Correct child `BOOT:/`, fresh desktop after exit, ordinary Quit and repeat launch |
| Ejected or replaced system HD, corrupt reload or changed home entry | READY without a reload loop |
| PrismPaint and CloverTracker on their original internal F32 disks | The editors opened and returned with Esc and F12 respectively. The updated tracker also accepts the legacy exit code |
| Orbit on its original internal disk | Reached gameplay with sprite and tile layers. Restart is required |
| 0.6 review cold boot and deterministic input | Boot-order suite passed. Two replays of the HD Square launch produced identical desktop frames at tick 159,000,000 |

Windows and physical Pi testing remain open.

## Delivery and review gates

| Milestone | Demonstration required to move on |
|---|---|
| 0.1 · Display | Boot a native desktop from internal F32 and HD, show the cursor and two drives, flip between pages, exit to READY and restart. Verify Shift and direct game boot. Record memory map and timings |
| 0.2 · Windows | Move, resize, raise and close overlapping views. Check exposed pixels against a complete repaint. Exercise dragging offscreen, focus cycling and modal cancellation |
| 0.3 · Browser | Browse both filesystems, page through holes and long directories, handle duplicate labels and replace a disk mid-list without showing stale entries |
| 0.4 · Terminals | Reproduce the two-prompt session above. Test independent editing, history, interrupted TYPE, scrollback limits, held keys and window switching |
| 0.4.1 · GUI performance | Compare incremental frames with full repaints. Measure terminal output, editing, window stacking and dragging with one to four sessions. [Timing results and Core 1 experiment](../demos/furydesk/README.md#gui-timing) |
| 0.5 · File management | Complete a confirmed copy, rename, mkdir and protected delete from both interfaces. Test full, read-only, corrupt and removed media. Check results offline. This is the first useful standalone desktop |
| 0.5.1 · Disk access | Change write protection from the host menus. Refresh the drive and folder badge while retaining paths, selection and terminal drafts. Cancel pending file confirmations on a change. |
| 0.6 · Application launch | Review the versioned service, measure the full implementation and verify the compatibility cases above. Retain the stock monitor workflow |
| 0.7 · Preferences | Survive reboot, a corrupt slot, disk removal and read-only boot. Confirm the emulator's saved HD and boot order remain independent |
| 0.8 · SDK | Document the internal widget contract and build a second built-in against it. Package a static toolkit for single-tasking applications. Defer a resident shared library |
| 0.9 → FuryOS 3.0 | Freeze controls and formats, run the compatibility matrix, publish installation and recovery documentation and agree on the application launch experience before naming the release |

**Verification.** Use disposable images, deterministic keyboard and mouse replays and frame captures at named ticks. Check both front and back page coherence, memory guards, closed handles and the absence of faults. Run the native tests and CTest on Mac and Windows, compare replay results and test Pi keyboard, mouse, SD and USB behavior on hardware. Follow [the shipping checklist](../AGENTS.md), keep both libraries in sync through [tools/disks.py](../tools/disks.py) and verify every disk in a clean release build.

### 0.9 release review

[Installation and recovery](FuryDesk_Install.md) covers the HD-first setup, direct floppy boot, Shift recovery and upgrading an existing HD. The release produces `FuryDeskSystem.zip` with a fresh system HD and recovery floppy. Only the user chooses an installed disk and startup order.

**Interface freeze.** Keep F2 for Terminal, F4 for Prefs, F5 for Calc and F6 for Quick Help. Retain the reviewed launch panel with Cancel selected. Tab then Return approves replacement of the desktop. A normal exit reloads the original system disk. Older ROMs offer the manual READY workflow.

**Compatibility.** Keep [INT 5 version 1](#int-5-version-1), [guarded file requests v2](FuryOS.md#guarded-file-management-request-v2) and the [static button API](../sdk/furydesk/README.md) with 16-byte descriptors. Preserve [DESK.CFG version 1](../demos/furydesk/README.md#implementation-and-verification), including two 1,024-byte slots, the theme and the existing order of eleven window rectangles. New dialogs store no extra settings.

| Check | 0.9 result |
|---|---|
| Clean Mac release | All 55 tests passed. Verified 22 floppy images and the system kit. The Mac app smoke test passed |
| [System kit](../tests/furydesk_system.py) | Booted with both drives populated, switched priority, cancelled and approved DeskCalc, returned with saved preferences, recovered via Shift and READY and refused a duplicate install |
| Original 2.1 ROM | Booted the HD. Quick Help indicated manual launch and disabled the system shortcut |
| Upgrade from 0.7 and 0.8 | Saved Aurora on each older desktop and replaced only `BOOT.EXE` on new HD copies. Both filesystems passed inspection and produced identical Aurora desktops |
| [Pi replay](../pi/tests/furydesk.events) | Mac ARM64 and x86-64 agreed at all 29 checkpoints for `furydesk-controls` |
| Windows | Pending release build, native suite and startup check |
| Physical Raspberry Pi | Pending keyboard and mouse checks, SD and USB boot, write access and recovery |

Keep the FuryDesk 0.9 name through platform review. Review the proposed HD-first installation default before naming the complete distribution FuryOS 3.0.
