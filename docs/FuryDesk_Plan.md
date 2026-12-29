# FuryDesk · Architecture and design plan

**Design direction agreed · 29 December 2026 · FM-16 baseline `cc7dead`**

FuryDesk is a disk-loaded, single-tasking desktop for the FM-16. **FuryOS 2.1 stays in ROM.** Boot the desktop from a system HD or an internal F32. Keep direct game boot, Shift for recovery and the ordinary READY prompt. Use **FuryOS 3.0** as the eventual system release name and **FuryDesk** as the name users see on its desktop.

**Agreed direction.** Use the illustrated desktop and terminal designs below. Build the window manager, browser and terminals before file editing. Keep milestones 0.1–0.5 compatible with stock FuryOS 2.1. Investigate an opt-in ROM extension for launching standalone applications in parallel. Review its interface and compatibility at 0.6 before shipping any firmware changes.

**Implemented through 0.3.** [Boot instructions, native screenshot and memory measurements](../demos/furydesk/README.md) cover the working desktop. Each drive can have an independent read-only folder window with icon and list views, paging, parent navigation and media-change handling. The following session and illustrations describe the target experience through 0.5.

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
- **File commands** — Add `MD`, `REN`, `COPY` and `DEL` through the same validation and confirmation path as the file manager. Preserve monitor-style `DEL name YES` as explicit confirmation. Leave FORMAT, DISKCOPY and raw hardware control at READY. Provide `RUN` guidance until the launch decision below.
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
| Application handoff | Exit to READY today, optional launcher later | No writes to protected PRAM or jumps into private ROM labels |

**Proposed source layout.** Start in `demos/furydesk/` with `main.asm` for startup and the loop. Separate platform access, drawing, windows and controls into individual includes. Keep the file service independent of the terminal parser and folder view. Put replay inputs and native checks under `tests/`. Extract shared SDK code once a second client exercises it.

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
| `C0000–E0000` | 131,072 | Bitmap glyph sheets, icons, controls |
| `E0000–F0000` | 65,536 | Two alternating command buffers |
| `F0000–100000` | 65,536 | Scratch surfaces and reserve |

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

Provisional allocations to verify against the first link map. Keep the executable small for floppy startup. Aim for at most 128 KiB of stored PRAM at the first usable release, with 256 KiB as the architectural ceiling. Use `--exe-version 2` and explicit far calls where required. Generate the backdrop or load it separately. Avoid padding the boot image with empty framebuffers.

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
| Make folder, rename, copy, delete | 15–18 | Resolve qualified paths within 127 bytes. Validate unused names and permissions. For delete require confirmation and flags = 1. Protect the boot file and reject directories |
| Save settings | 9 or 10, then 3, 2, 4, 12 | Open an existing file or create and open a fixed-length file. Seek, write in bounds, close, flush and verify by reopening. Internal F32 persistence is host-managed |

Normalize typed paths before validating the byte limit. Each new basename must fit 1–12 ASCII bytes in the range 33–122, excluding colon, slash and backslash. Reserve `.` and `..` for navigation. Match the ROM's uppercase spelling and reject overlong input without truncation.

The ROM allows one active directory continuation. A paused view retains copied rows and a logical offset. When another listing takes ownership, discard its predecessor's token and restart from zero on a cache miss. Cap the row cache, page large folders in disk order and avoid global sorting of partial data. Selector 14 scans the directory chain on each call. Benchmark a fragmented, multi-cluster HD directory before adding continuous scrolling.

Revalidate generations after a prompt and before a mutation. An ordinary view, terminal or clipboard reference goes stale on swap. Never retarget it by volume label. The v1 mutation request has no expected-generation input, so a desktop check alone cannot make a swap and a write mutually exclusive. Test swaps between selection and confirmation, immediately before the trap and during I/O. Block release of writes if a replacement medium can receive a stale operation.

On busy, wait for the current owner to release the handle. On failure, close or clean up as the ABI permits, refresh and avoid automatic mutation retries. If closing a stale handle cannot recover, show a recovery path to READY.

## Boot, storage and application lifecycle

**System media.** Build a self-contained `BOOT.EXE` at the root of `FuryDesk.f32` and install the same binary on a disposable FuryFS2 system HD for tests. Prefer an HD for everyday use so the internal drive stays available for application disks. The selected boot order decides priority. External F32s are data drives for cold startup. Use `BOOT:/` for system resources, including after a qualified launch. No user HD should be formatted or altered by installation tests.

**Preferences.** Start with built-in defaults. Keep desktop preferences on the guest system volume, separate from host hardware settings. Propose two preallocated 1 KiB slots in `BOOT:/DESK.CFG` with version, sequence, length and checksum. Update the older slot, close, flush where supported and read it back before reporting success. Load the newest valid slot. Missing, invalid or read-only media must still boot. Keep changes in memory and indicate when they cannot be saved. This mitigates torn writes without guaranteeing power-loss safety. Persist theme and window geometry first. Never persist terminal contents, pending commands, open handles or unconfirmed operations.

**Three execution paths**

| Action | What happens |
|---|---|
| Open a built-in | Dispatch a view in the current executable. Terminals, folders and preferences can coexist |
| Run a program with stock 2.1 | Offer the exact qualified monitor command and a deliberate Quit to READY. Use `INT 1`. The user issues `RUN LINK2:/APPS/HELLO.EXE` or `DISKLOAD`. Return with the explicit desktop path. Bare RUN repeats the last program |
| Double-click a standalone program with an extended ROM | Probe for an agreed service version first. Enable direct launch only when the ROM explicitly supports it |

The [trap table](FuryOS.md#calling-convention) and [exit code](../firmware/exit.inc) explain the boundary. INT 0 writes to the monitor's global display and INT 1 returns to the monitor. The monitor parser is not a reentrant terminal backend. An external executable can replace all PRAM and most working memory. Keeping a window manager alive on Core 1 does not solve that problem.

### Launch and return feasibility

A disposable 32 KiB ROM demonstrated the round trip on the release emulator. A small v2 launcher stood in for FuryDesk. It called an experimental service with a fixed target, `DISK:/HELLO.EXE`. The v1 child wrote a test marker outside the loaded segments and exited through ordinary `INT 1`. The reloaded launcher checked that marker and exited again to verify that the return request was used only once.

| Experiment | Observed result |
|---|---|
| Probe on unmodified 2.1 | The launcher took the unsupported-service path |
| Launcher and child on the internal F32 | FuryDbg reached the launcher, child, reloaded launcher and READY in order |
| Launcher on LINK2 HD, child on the internal F32 | The reloaded launcher observed the child marker and exited to READY |
| Child ejects the LINK2 system HD | The monitor returned to its input loop without a reload loop |
| Invalid child executable | The loader rejected the image and reached READY |
| Direct boot of the v1 child | Ordinary exit reached READY |
| Existing [boot-order tests](../tests/boot_order.py) on the experimental ROM | Passed, including repeat launch, recovery and startup replay |

The [ROM budget tool](../tools/rom_budget.py) reports 3,062 bytes of padding on the baseline, including one contiguous 2,004-byte gap. The experiment used **376 bytes** of that gap and **10 bytes** of reserved session RAM. It used a private probe on the unassigned `INT 5` vector and a root `BOOT.EXE` return target. These figures cover the fixed-path experiment only. The public trap number, memory offsets and final size remain open. The shipping ROM is unchanged.

**Recommended mechanism for 0.6**

1. Probe a versioned service with a signature. Preserve the [unsupported result](../firmware/irq.inc) for unknown requests. Stock 2.1 keeps the monitor workflow.
2. Accept a bounded physical path and expected media generation on Core 0. Reject nested requests, open files, pending transfers and invalid arguments before taking over. Derive the desktop device and generation from the last successful launch. Initially require FuryDesk at the root as `BOOT.EXE`.
3. Reuse [exit cleanup](../firmware/exit.inc) and the [named loader](../firmware/files.inc). Check the mounted target against the requested generation. Arm the return only at [successful launch](../firmware/loader.inc). From takeover onward, a failed load must reach READY because PRAM may already have changed.
4. On the child's Core 0 `INT 1`, clear the request **before** reloading. Validate the original physical drive and generation, then reload the desktop. On missing or changed media, invalid images or reload failure, stop at READY. Clear pending state on reset and monitor recovery. Leave worker exits and ordinary program exits unchanged.
5. Start a fresh desktop, restore saved layout and enumerate media again. Tell users before launch that live terminal history and unsaved command lines will be lost. HALT, crashes and programs that never exit require a restart.

**Compatibility work still required.** Test arbitrary qualified paths, stale generations on both drives, file replacement on the same medium, bad pointers, nested calls, resets during transfer and stack usage around IRQ and cue state. Confirm that the last successful launch still drives `RUN` and `BOOT:/`. Check deterministic replay timing and existing programs on stock and extended ROMs. PrismPaint, CloverTracker and games with fixed internal LBAs need their original disks and individual compatibility tests.

## Delivery and review gates

| Milestone | Demonstration required to move on |
|---|---|
| 0.1 · Display | Boot a native desktop from internal F32 and HD, show the cursor and two drives, flip between pages, exit to READY and restart. Verify Shift and direct game boot. Record memory map and timings |
| 0.2 · Windows | Move, resize, raise and close overlapping views. Check exposed pixels against a complete repaint. Exercise dragging offscreen, focus cycling and modal cancellation |
| 0.3 · Browser | Browse both filesystems, page through holes and long directories, handle duplicate labels and replace a disk mid-list without showing stale entries |
| 0.4 · Terminals | Reproduce the two-prompt session above. Test independent editing, history, interrupted TYPE, scrollback limits, held keys and window switching |
| 0.5 · File management | Complete a confirmed copy, rename, mkdir and protected delete from both interfaces. Test full, read-only, corrupt and removed media. Check results offline. This is the first useful standalone desktop |
| 0.6 · Application launch | Review the versioned service, measure the full implementation and verify the compatibility cases above. Retain the stock monitor workflow |
| 0.7 · Preferences | Survive reboot, a corrupt slot, disk removal and read-only boot. Confirm the emulator's saved HD and boot order remain independent |
| 0.8 · SDK | Document the internal widget contract and build a second built-in against it. Package a static toolkit for single-tasking applications. Defer a resident shared library |
| 0.9 → FuryOS 3.0 | Freeze controls and formats, run the compatibility matrix, publish installation and recovery documentation and agree on the application launch experience before naming the release |

**Verification.** Use disposable images, deterministic keyboard and mouse replays and frame captures at named ticks. Check both front and back page coherence, memory guards, closed handles and the absence of faults. Run the native tests and CTest on Mac and Windows, compare replay results and test Pi keyboard, mouse, SD and USB behavior on hardware. Follow [the shipping checklist](../AGENTS.md), keep both libraries in sync through [tools/disks.py](../tools/disks.py) and verify every disk in a clean release build.

**Next implementation step.** Add the 0.4 terminal windows on stock 2.1. Begin with independent prompts, paths, line editing and history. Reuse the browser’s physical volume identities and serialized directory requests for CD and DIR, then add paged TYPE and verify the two-prompt session.
