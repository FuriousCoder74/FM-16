# FuryOS 2.1 implementation plan

**Approved for implementation.** The target is the existing FM-16 with its 32 KiB ROM, four FuryLink slots and current memory map. Keep the command prompt, existing applications and direct game boot. A desktop, window manager, multitasking and application switching belong to a later release.

## What a user should be able to do

Install an HD-256 in FuryLink 2, attach a working system image and set the boot order to **Internal → Link 2 → READY**. Quit the emulator. On the next launch the machine restores its hardware and starts the HD's root `BOOT.EXE`. Mount a game disk and restart to play it. Eject the game and restart to return to the HD. Hold Shift during startup to reach the monitor with the drives still available.

A new installation still starts at `READY.` with no media. Attaching an HD saves the image in its slot. Only slots selected in startup order are boot candidates.

## Approved scope

| # | Scope | Evidence required for acceptance |
|---|---|---|
| 1 | Lift the 65,024-byte executable limit with an opt-in FM16 v2 executable. Keep v1 as the default for existing builds. | A 65,536-byte v2 file launches. The same size marked v1 is rejected. |
| 2 | Allow stored code in all 256 KiB of PRAM. | Enter in an upper bank, call across banks, return, and execute a fixture occupying the full region. |
| 3 | Stream larger stored segments and composite executables. | Load a 560 KiB payload and verify each region, including bytes on both sides of bank boundaries. |
| 4 | Cold-boot the root `BOOT.EXE` from an eligible FuryFS2 HD-256. | Boot a fragmented executable with the internal drive empty and resolve `BOOT:/` to the HD. |
| 5 | Let users order the internal drive and individual HD slots, disable candidates and force the monitor. | Reverse two valid candidates, test Shift and exercise every fallback below. |
| 6 | Remember explicitly selected HD images, slots and access modes. | Quit and reopen with read-only and writable working images. Detect missing or substituted media. |
| 7 | Expose directory and file management to native applications. | A guest test program can browse, create, copy, rename and delete test files without parsing raw disk sectors. |
| 8 | Persist machine setup across emulator restarts, application relaunches and Pi reboots. | Restore all four slots, startup policy and supported preferences. Reset settings without changing any image. |

## A. Executable format and loader · points 1–3

The [packer](../sdk/boot.py), [internal loader](../firmware/loader.inc), [named-file loader](../firmware/files.inc) and [debugger](../sdk/debug_map.cpp) now select the size limit by executable version. The CPU already fetches instructions throughout PRAM. For v1, the [disk builder](../sdk/disk.py) reserves clusters 3–34 for boot and starts resources at cluster 35, sector 200.

**FM16 v2 contract**

- Retain the FM16 magic, 32-byte header, 24-byte descriptors, 512-byte header sector, 1–20 segments and whole-sector file length. Set version to 2. Use both halves of the existing 32-bit file size, source offset, stored length, destination offset and memory length fields. Reject unknown versions and unsupported flags. Leave v1 checks and byte output intact.
- Bound the file at one header sector plus 1,536 KiB of stored payload, **1,573,376 bytes total**. This covers 256 KiB PRAM, 64 KiB initial DRAM, 1,024 KiB VRAM, 128 KiB ARAM and 64 KiB LUT. These are independent destination limits. Preserve the low-64-KiB DRAM preload restriction because upper DRAM holds the loader, filesystem workspace and stack. Applications still have access to the other banks under the existing runtime rules.
- Validate file length against the directory, the complete FAT chain, ordered nonoverlapping ranges, checked arithmetic, stack alignment and an even entry inside stored PRAM before unlocking it. Zero-fill segments consume destination space only. Keep Core 1 stopped. Transfer bounded chunks across cluster, sector and bank boundaries, with a scratch sector for partial edges. Avoid rereading the chain from the beginning for every chunk. Relock PRAM on every exit. Never jump into a partial image.
- For a newly packed v2 F32, keep the boot head at cluster 3 and allocate its full chain. Start flat resources at `max(35, 3 + ceil(boot_bytes / 2048))`. Protect the entire boot file against ordinary edits. Account for the extended allocation in free-space reports, validation, extraction, disk edits and Studio export. Never shift existing v1 resources or silently repack old disks. Programs with fixed resource LBAs must retain v1 placement or migrate to named resources before opting in. HD and named executables use the normal filesystem chain.
- Update packing, linking, inspection, source maps, debugger identity checks, Studio's disk tools and budgets together. Exercise far calls using existing address pairs and `CALLR`/`JMPR`. Keep signed PC-relative branch diagnostics. Cover assembler, linker and FuryCC output separately. Larger images do not widen C's near pointers or guarantee automatic long branches.

**Boundary tests.** Cover 65,024, 65,536 and 66,048-byte files, exact region ends, one-byte overflow, a segment crossing several banks, high-word offsets, odd partial-sector edges, zero fill, invalid entry, overlapping ranges, truncated chains, media replacement and I/O failure. Test both `DISKLOAD` and qualified `RUN`. The composite fixture contains 192 KiB code, 48 KiB data, 256 KiB graphics and 64 KiB audio. Verify payload contents and guard bytes in the emulator.

## B. Boot policy · points 4–5

The [ROM startup path](../firmware/autoboot.inc) selects physical devices and shares the filesystem and validation path with qualified `RUN`. The internal drive remains the default on all platforms.

1. The host restores eligible devices and media before the first CPU tick. Supply an ordered list of physical IDs through a small versioned, one-use reset record in existing DRAM. The record occupies 16 bytes at `0x10FF00` and is consumed after POST. Include magic, version, length, mode, count and up to five unique IDs. Pass no paths or permissions. Consume and clear it before loading guest segments. A missing or malformed record selects legacy internal-only behavior. A valid monitor-only setting skips all media.
2. Preserve POST, the chime and Shift bypass. Latch Shift across a machine restart on every frontend. Provide a one-time **Boot to READY** action where keyboard timing is awkward. Neither override changes saved order.
3. Try only listed devices, in order, ending at `READY.`. Device 0 means internal F32. IDs 1–4 require an installed HD-256 in that physical slot. Never select a drive by its label alone. Offer **Internal first** when a user enables a startup HD. HD first and HD only are explicit alternatives.
4. On success, set the launch volume, root working directory, media generation and last-program record just as for a qualified launch. Pin `BOOT:/` and bare `RUN` to that launch. Keep `DISKLOAD` internal-only, qualified `RUN` explicit, and monitor `RESET` a console operation. Inserting media at the prompt never starts code.

| Condition | Recommended result |
|---|---|
| Slot empty, disabled, wrong card or valid volume without a boot file | Skip it. Continue with the next eligible device. |
| Missing remembered image or denied host access | Show the affected slot and recovery action. Leave it empty. |
| Invalid filesystem, corrupt executable, read failure or media change during load | Stop at the monitor, identify the device and cause, and clean up loader state. Avoid silently starting a different OS after an attempted load fails. |
| No eligible boot file | Reach the prompt without an error loop. Preserve existing diagnostics for explicit commands. |

The boot order is a firmware policy with host-supplied startup preferences. No new MMIO register, clock change, ROM expansion or direct host injection of program code is proposed.

## C. Persistent machine setup · points 6 and 8

Use one versioned setup model with platform-specific storage. The frontends own paths and permissions. Firmware sees the configured devices through normal interfaces. Keep setup separate from guest saves, debugger snapshots and replay recordings.

| Setting | Proposed lifetime |
|---|---|
| Four slot assignments, card types, drive models, boot order and supported controls such as output filter and joystick mapping | Remember user changes across launches. Keep platform defaults for unspecified fields. |
| HD image and read/write preference | Save each HD attachment automatically. Reconnect read-only by default. Persist write access only for a separately approved working image. **Forget** clears the binding without deleting the file. |
| Internal or external removable F32 | Session-only unless deliberately designated as a startup disk. Preserve the Pi library's existing working-copy behavior. |
| Camera, microphone, sampler and live connections | Remember the chosen card where supported. Leave live host capture and connections inactive until explicitly reconnected. |
| RAM, running program, open files, temporary F32 labels, working directory, `HOME:` and `SAVE:` assignments | Session state. Do not restore stale handles, aliases or device generations on a cold launch. |

**Restart and eject.** A machine restart uses the currently attached media, including an empty slot after ejection. Preserve pending data or stop and report a flush failure. An app relaunch restores the saved setup. Eject in the host menu clears the saved attachment after successful removal. **Forget** clears it while keeping the current mount. Guest eject never rewrites host preferences. Attaching another HD from the host replaces the saved image without transferring write approval.

**Storage and recovery.** Use per-user application settings on macOS and Windows. On Pi extend the existing `FM16/fm16.txt` configuration and preserve unrelated keys, library startup, Bluetooth settings and save policies. Define precedence before shipping. An explicit one-time launch overrides the saved target, then saved configuration applies, then platform defaults. On Pi, `autoboot = library` opens the library and an explicitly named library disk takes priority for that launch.

Validate schema, slot types, geometry, duplicate files, access and expected image identity before mounting. Use stable file identity and the FuryFS2 serial where available. Allow ordinary guest writes. A replaced file at the same path needs confirmation before trusting it again. Never create, format, upgrade access to or substitute a different disk during restore. Keep Pi USB selection and write restrictions. Make missing media recoverable without waiting indefinitely for USB. Write settings atomically where supported, retain a last-known-good copy, and provide **Start with defaults** and **Reset saved setup**. A failed settings write must be visible and independent of image flush results.

**Determinism.** CLI, CI and debugger test sessions start clean unless supplied an explicit configuration. Capture the resolved guest-visible initial configuration, media identities, access modes and startup overrides with replay fixtures. Keep host paths private. Validate snapshot compatibility against the mounted media and ROM. Restoring a snapshot must not rerun startup or rewrite the user's defaults.

## D. Application-facing file services · point 7

Extend [INT 3](FuryOS.md#int-3-files) without changing selectors 0–12. The [version 1 request](FuryOS.md#file-management-request-v1) fits in the original ROM.

| Selector | Operation | Required behavior |
|---|---|---|
| 13 | Stat path | Return type, flags, byte size, timestamp and media generation. |
| 14 | Read directory page | Fill a bounded caller buffer with names and metadata. Return a continuation token and explicit end-of-directory. Reject stale tokens after removal or directory changes. |
| 15 | Make directory | Validate parent, name, free space and write access. |
| 16 | Rename | Same-directory rename to an unused basename. |
| 17 | Copy | Copy within or between volumes through bounded buffers. Refuse overwrites and publish the destination only after successful transfer. |
| 18 | Delete file | Require an explicit confirmation flag. Reject directories, protected boot files and read-only entries. |

Specify a versioned request block in low DRAM, bounded path and result buffers, preserved registers, error codes and examples before coding. Reuse the monitor's filesystem primitives with a return path that cannot print a prompt or abandon an application stack. Preserve Core 0 ownership, DMA 1 exclusion, one open handle and asynchronous busy rules. Reject invalid pointers, changed media and conflicting operations without damaging the existing handle. Keep format, recursive deletion and process launching out of this API.

## Delivery order and release gates

| Phase | Deliverable and gate |
|---|---|
| 0 · Feasibility | Record baseline boot timings, test results and ROM map. Baseline explicit padding totals **1,584 bytes** across gaps, largest **446 bytes**. Measure savings from sharing the flat and FAT loaders and monitor/API operations. Budget ROM, workspace and stack per phase. If the complete plan cannot fit, return for a decision on a disk-loaded service extension or changed scope before altering the hardware contract. |
| 1 · Formats and tools | Freeze the v2 specification, boot record, settings schema and file ABI. Build positive and negative fixtures. Require v1 packaging to remain byte-identical for unchanged inputs. |
| 2 · Loader | Implement firmware and SDK support together. Pass boundary tests through internal F32 and external HD paths. Check PRAM protection on success and failure, ROM size, launch timing and debug maps. |
| 3 · Boot and setup | Test controlled boot orders headlessly, then integrate Mac, Windows and Pi settings. Exercise two HDs, empty and invalid media, Shift, quit/reopen, eject/restart, failed flush, moved images, revoked permissions, corrupt settings and reset to defaults. |
| 4 · File services | Share monitor operations and add guest ABI tests on FuryFS1 and FuryFS2, including fragmented files, multi-page directories and interrupted operations. Check resulting images offline. |
| 5 · Release | Run full CTest, desktop smoke tests, Pi determinism and QEMU scenarios, then verify actual Pi SD and USB behavior. Report untested platforms separately. Rebuild shipped disks from a clean directory, inspect every registry result and compare legacy boot behavior. Update the monitor, SDK, platform and recovery guides. |

Primary integration points include [firmware](../firmware/), [SDK](../sdk/), [drive backing](../core/drive.cpp), [Mac](../frontend/Mac.mm), [Windows](../frontend/Windows.cpp), [Pi](../pi/src/main.cpp) and [existing storage requirements](FM-16_FuryDrive_FuryFS2_and_FuryOS_Specification.md). Keep new fixtures test-only. No new shipping disk is required for this release.

## First implementation checkpoint

Points 1–3 are implemented on the development branch. The [executable format](FuryOS.md#image-layout-and-tools) and [SDK options](FurySDK.md#larger-executables) are available for testing. The subsequent checkpoints cover ordered boot, saved setup and the file service ABI.

| Measurement | main at `c026464` | v2 loader |
|---|---:|---:|
| ROM bytes occupied | 31,184 | 31,470 |
| Explicit padding | 1,584 | 1,298 |
| Largest gap | 446 | 446 |
| Empty drive to first prompt loop, ticks | 41,728,439 | 41,728,439 |
| Diagnostics to PC zero, ticks | 44,743,195 | 44,743,327 |

Reproduce the map and timings with `python3 tools/rom_budget.py --build build/furyos21` after a release build in that directory. The tool measures explicit `.org` padding, including odd alignment bytes. It times instruction fetch on Core 0 with the default machine and no input. Baseline CTest passed all 47 tests on Apple Silicon. The development build passed all 48 tests, including the new [loader fixtures](../tests/loader.py), and the macOS FuryStudio smoke test. The 19 CMake disk images, including fixtures, retained their SHA-256 digests.

**ROM and workspace.** The increase of 286 bytes covers both launch paths. They share validation and transfers. Large internal files use the existing FAT walker. The small contiguous loader still avoids a full mount. The two words at session offsets 40 and 42 cache the cluster and its starting sector during launch. Header and edge buffers remain at `0x110000` and `0x110200`. The temporary register saves around entry validation and fallback mount each use one word at separate times. The existing ROM stack, MMIO and hardware limits are unchanged.

## Ordered boot checkpoint

Points 4–5 support [startup order](FuryOS.md#startup-and-recovery) in the desktop and Pi menus and on the CLI. No host path or permission is part of the boot record.

| Byte offsets | Contents |
|---|---|
| 0–3 | ASCII `FMBO` |
| 4–5 | Version 1 and length 16, one byte each |
| 6–7 | Mode and count. Mode 0 accepts 1–5 devices. Mode 1 requires a zero count and selects the monitor. |
| 8–12 | Unique byte IDs in priority order. 0 means internal. 1–4 select physical HD slots. Unused bytes are zero. |
| 13–15 | Reserved zero |

The [host writer](../core/boot_order.hpp) runs before the first tick. The [ROM reader](../firmware/startup.inc) copies and clears the record before testing any candidate. The POST probes use offset `0x3800` in each 16 KiB block, clear of this record. The private copy occupies `0x13FCD6–0x13FCE5`. The last word becomes the search index after validation. The next word holds the current error message address until handoff or return to the prompt. At this checkpoint the ROM used 32,060 bytes with 708 bytes of explicit padding and a largest gap of 400 bytes. With default startup, the first prompt loop takes 41,728,627 ticks and Diagnostics reaches PC zero at 44,743,761 ticks.

The [boot tests](../tests/boot_order.cpp) cover order reversal, two identically labelled HDs, disabled and ineligible devices, missing boot files, malformed records, Shift, corrupt media, media replacement, `BOOT:/`, repeat launch and `DISKLOAD`. The [loader tests](../tests/loader.py) also cold-boot the fragmented 560 KiB guest with the internal drive empty.

## Saved setup and native file services checkpoint

Points 6 and 8 use the [shared setup model](../core/setup.cpp). The
[desktop guide](FuryOS.md#saved-setup) and [Pi guide](../pi/README.md#furyos-startup-order)
cover startup bindings, read-only defaults and recovery. The version 1
`fm16_setup` record stores order, filter, keypad mapping, speed display,
volume and four card IDs. Each slot can additionally carry an access mode,
file identity, FuryFS2 serial and hex-encoded UTF-8 path. Treat setup files
and their backups as private. Recording comments contain image checksums
and access modes. Replays require the caller to supply the media.

Point 7 shares the monitor's FAT and data buffers. The two private paths
occupy `0x127800–0x1278FF`. A single directory cursor and scan state
occupy session offsets 226–249. The [management tests](../tests/management.py)
exercise a fragmented source, a multi-cluster directory, protection,
stale continuations and cross-volume copies. The [interruption test](../tests/management.cpp)
changes the source generation after the first destination write and checks
the stack, controller state and unpublished directory.

The 4,096-byte font now occupies 704 bytes using a 512-byte row index and
24 unique rows. DMA 0 still draws eight pixels at a time. No new MMIO,
memory bank or boot hardware is needed.

| Final build measurement | Value |
|---|---:|
| ROM bytes occupied | 29,706 |
| Explicit padding | 3,062 |
| Largest gap | 2,004 |
| Empty drive to first prompt loop, ticks | 41,718,739 |
| Diagnostics to PC zero, ticks | 44,736,457 |
