# FuryOS 2.1 monitor and programming reference

## Startup and recovery

FuryOS starts from the internal F32 by default. To add a hard drive, install
a FuryDrive HD-256 in a FuryLink slot and mount a FuryFS2 image containing
`BOOT.EXE` in its root. Only enable images you trust to run on restart.

On Mac and Windows, open **Hardware → Startup Order**. Select an unchecked
drive to append it, or a checked drive to remove it. **Try First** moves a
drive to the top and enables it. For example, enabling FuryLink 2 with the
default settings gives a game in the internal drive priority over the HD.
Choose **Internal Only** to restore the default. **Always Start at READY**
disables every candidate. These choices survive machine restarts and app relaunches.

On Raspberry Pi, use **Settings → Startup Order**. Enter toggles a device
and Right moves it to the top. Selecting a game from the library gives
the internal drive priority for that launch.

Hold Shift during restart for a one-time monitor session. On Mac you can
also select **FM-16 → Restart to READY Once**. On Windows and Pi the
one-time action is in **Startup Order**. Changing the order or inserting
a disk while at the prompt never starts a program.

FuryOS skips empty slots, other card types, external F32 drives and valid
volumes without a boot file. If a filesystem check, read or executable
load fails during ordered startup, the monitor identifies the affected
device and stops the search. Check that image before trying again.
A successful HD boot sets the working directory to the HD root. `BOOT:/`
and bare `RUN` stay tied to the launch volume and its media generation.
`DISKLOAD` still reads the internal drive. Programs that access internal
disk registers directly, including Diagnostics, still need an internal
disk for those operations.

### Saved setup

Insert or create a FuryFS2 HD-256 image under **Hardware → FuryLink**.
The emulator automatically saves that attachment alongside your card models,
startup order and supported display and control settings. If you inserted an
image in an earlier build without saving it, insert it once in this build.
Enabling the slot in **Startup Order** is a separate step for booting from it.

- Restart keeps the current HD and access mode. On relaunch the same image
  reconnects read-only by default. To allow future writes, mount a writable
  working copy and confirm write access under **Remember HD at Startup**.
- Eject from the emulator's slot menu to disconnect the HD on this and
  future launches. **Forget Startup HD** keeps it mounted for this session
  and clears the saved attachment. Neither action deletes the file.
- A guest `EJECT` leaves the slot empty across restarts until you insert
  another image or relaunch the emulator. The guest cannot change saved
  settings. A new host insertion replaces the slot's saved attachment.
- Removable F32 disks, live input, running programs, aliases and open
  handles are session state.

If an HD is missing, inaccessible or fails the file identity, geometry or
FuryFS2 serial check, the slot stays empty. Reinsert the
intended image. Hold Option (Mac) or Alt (Windows) when opening the app,
or pass `--defaults`, to skip saved settings and make temporary changes.
Use **Hardware → Reset Saved Setup** for a clean next launch.

The version 1 `fm16_setup` record lives in
`~/Library/Application Support/FM-16/setup.txt` on Mac or
`%LOCALAPPDATA%/FM-16/setup.txt` on Windows. The previous valid settings
are copied to a sibling with suffix `.setup.bak` on change. Reset clears
that backup. See [Pi setup](../pi/README.md#furyos-startup-order) for
SD and USB behavior. The CLI never reads these files.

### Switch write protection

The desktop emulator can change access without ejecting a mounted disk.

| Drive | Allow writes | Protect again |
|---|---|---|
| Internal F32 | Disk → Make Disk Writable | Disk → Make Disk Read-Only |
| FuryDrive F32 or HD-256 | Hardware → FuryLink 1–4 → Make Image Writable | Hardware → FuryLink 1–4 → Make Image Read-Only |

Use a writable working copy. Locking saves pending changes to the image.
If saving or reopening the image fails, the previous access mode stays in
effect. Wait for disk activity to finish and stop any controls recording
before switching. Avoid editing or replacing the file on the host while
it is mounted.

The setting survives Restart. **Remember HD at Startup** still determines
access on the next app launch. The guest can observe the write bit in
`MEDIA` or the slot's `FD_FLAGS` without a change of media generation.
Run `VOLUMES` to see the current setting.

### Make a bootable HD

Run from the repository root using fresh output filenames. This example
uses the existing Hello program and mounts the resulting HD read-only.

```sh
python3 sdk/furydisk.py create-hd build/Blank.f256 --label SYSTEM
python3 sdk/furypack.py pack --exe-version 2 docs/system/examples/hello.asm build/Hello.exe
python3 sdk/furydisk.py add build/Blank.f256 BOOT.EXE build/Hello.exe build/Hello-HD.f256
python3 sdk/furydisk.py check build/Hello-HD.f256
build/fm16 build/furyos.bin 54000000 --link2 build/Hello-HD.f256 --boot internal,link2 --require pram
```

For headless sessions, `--boot` accepts `ready` or a comma-separated list
of distinct physical IDs from `internal` and `link1` through `link4`.
Without the option, the ROM uses legacy internal startup. A recording
with startup options notes the order, slots, media access, image checksums
and HD serials in comments. Supply the same order and media
when replaying it. The recording does not mount or authorize any image.

## Working with several disks

Hold Shift during startup to stay at READY. Install an F32 in slot 1 and
an HD-256 in slot 2. Insert a formatted writable floppy and a writable HD
named ARCHIVE. Mount a boot disk in the internal drive. Try these commands
on working copies with fresh destination names.

```text
VOLUMES
LABEL LINK1 BACKUP
COPY DISK:/BOOT.EXE BACKUP:/DEMO.EXE
MD ARCHIVE:/TOOLS
COPY BACKUP:/DEMO.EXE ARCHIVE:/TOOLS/
ASSIGN HOME ARCHIVE:/TOOLS
DIR HOME:/
FREE ARCHIVE
RUN HOME:/DEMO.EXE
```

Use `DISK:` for the internal drive or `LINK1:` through `LINK4:` for fixed
slot positions. An F32 label lasts for this insertion. A FuryFS2 label
travels with its image. Use the physical name to access duplicates.
Names use 1–12 uppercase letters, digits, hyphens or underscores and
start with a letter. Device and system names are reserved.

| Command | Effect |
|---|---|
| `VOLUMES`, `DEVICES` | Show the internal drive and four slots, capacities, access, labels and other device IDs |
| `DIR ARCHIVE:/TOOLS`, `CD LINK2:/TOOLS` | List or enter a directory. Leading slash selects the current volume root |
| `LABEL LINK2 WORKSHOP` | Rename a mounted volume. F32 names are temporary |
| `ASSIGN SAVE WORKSHOP:/SAVES` | Bind SAVE to an existing directory. HOME works the same way |
| `ASSIGN`, `UNASSIGN HOME` | Show bound devices or release an alias |
| `FREE LINK2` | Count free and total allocatable bytes |
| `TYPE SYS:/VERSION.TXT` | Display the built-in memory and version report |
| `EJECT BACKUP` | Flush and release the external medium. Use the Disk menu for the internal drive |
| `FORMAT LINK1 YES`, `FORMAT LINK2 YES ARCHIVE` | **Destroy the old filesystem** on an external floppy or HD. The HD requires a label |
| `DISKCOPY DISK LINK1 YES` | **Overwrite the entire destination F32** with a sector copy. Allow several minutes |

A qualified path has up to 127 ASCII bytes. The monitor accepts up to
260 characters per line. `BOOT:/` addresses the launch volume root.
Unqualified legacy file calls use the launch directory. A new legacy
open after an internal swap uses the replacement root, as required by
CloverSampler. A held handle fails after media replacement. Close the
file before issuing an extended call. Applications that directly access
the built-in controller still access the internal drive wherever launched.

## Running and finishing a program

Mount `build/Diagnostics.f32` and enter `DISKLOAD` at the prompt. After the report,
FuryOS prints `READY.` and a new prompt. Enter `RUN` to repeat the test. This
also works with `build/benchmark/disk.f32`. Hold Shift at power-on to skip
automatic loading. Inserting a disk at the prompt leaves the command line active.

| Command | Effect |
|---|---|
| `HELP` | List common monitor commands |
| `HELP FILES` | Show the shorter file command reference |
| `MEM`, `DISKINFO` | Show memory, version, media and write access |
| `DISKLOAD` | Start the internal root boot executable |
| `RUN NAME` | Validate and launch a file in the working directory |
| `RUN` | Reload the last successful launch on this insertion of the disk |
| `DIR`, `TYPE NAME` | List visible names or print a text file using the uppercase console font |
| `CD NAME`, `CD ..`, `CD /` | Enter a child, parent or root directory |
| `MD NAME` | Create a directory |
| `COPY A B`, `REN A B` | Copy between volumes or rename in place. REN takes a new basename. B must be unused |
| `DEL NAME YES` | Delete a writable resource file |
| `FORMAT YES` | Rebuild the superblock, FAT and root. **All files become inaccessible** |
| `RESET` | Clear the monitor screen and keep the last launch |

**Disk → Mount Empty Disk…** creates a new, formatted 32 MiB `.f32`
file and mounts it writable. Pick a new filename outside `build/`. Use
`DIR` or `MD TOOLS` immediately. There is no boot executable on an
empty disk. No restart or `FORMAT YES` is needed. Unmount to flush changes.

Use uppercase names of 1–12 printable ASCII characters, with the extension
included. The command line uses spaces as separators. Use slash-separated paths. Changes require writable media. The boot allocation at F32 clusters
3–34 is protected from ordinary edits. FORMAT rebuilds metadata only and
does not securely erase data. Always use a disposable image for destructive
tests. An interrupted write can require filesystem recovery.

### A returning program

```asm
.section PRAM
ldi r12,0
ldi r13,242
ldi r10,message
ldi r11,0
int 0
int 1
message: .string "HELLO FROM GEMINI-16\n\0"
```

Build with `python3 sdk/disk.py hello.asm build/Hello.f32`. Use a new output path.
Keep the console cursor in R8:R9 if printing. Core 0 terminates with **INT 1**.
No return address is pushed by the loader. A top-level RET is invalid.
HALT stops the executing core until core control or reset, which is useful
for workers and persistent displays. Rebuild older disks to replace terminal
HALTs with INT 1 where the program should return.

On exit the ROM stops Core 1, drains disk I/O and drawing, aborts remaining
DMA, stops timers and playback, restores the system overlays and returns to
the keyboard loop. It preserves console output when the page, mode, stride
and cursor are usable. Graphics programs may get a fresh console. The RAM
count, fanfare and enumeration run only on a cold restart. Bare RUN
reopens the saved directory and name and reinstalls the executable's segments.
Changing media invalidates this shortcut. Renaming, deleting or replacing the
file affects the next launch. RAM outside the declared segments is not cleared.

## Calling convention

Use an even register followed by the next odd register for a low-word-first
address. R14:R15 is the descending DRAM stack. For new assembly subroutines
use R0–R5 for arguments and scratch, R0 or R0:R1 for results and preserve
R6–R13. Flags are volatile across CALL. A normal callee ends with RET.
INT saves flags and the return PC on the current stack. The ROM returns
through IRET except on exit. Keep stack space for interrupts and ROM calls.

Reserve 0x13FC80–0x13FEFF for the ROM, including the last launch, IRQ
table and cue state. A stack starting at 0x140000 has only 256 bytes above
that range. Move a deeper stack below it. File calls use 0x120000–0x1297FF
and DMA 1. Keep the workspace and channel available until close. The
monitor uses low DRAM as a command buffer after exit.

| Trap | Inputs and results |
|---|---|
| INT 0 | Print a NUL-terminated PRAM or ROM string at R10:R11, LF for newline. R12:R13 must address 0xF20000. Uses DMA 0, advances R8:R9 and R10:R11, treats R0–R7 as scratch |
| INT 1 | Exit on Core 0 to READY or reload the calling desktop after an INT 5 launch. Stops only the calling worker on Core 1 |
| INT 2 | R0 hardware vector, R2:R3 even PRAM handler address. Zero removes the handler. Returns R0=0 on success or 1 for an invalid request. Preserves R1–R13 |
| INT 3 | File operations below, Core 0 |
| INT 4 | Hardware helpers below, Core 0 |
| INT 5 | [Launch and return v1](FuryDesk_Plan.md#int-5-version-1), Core 0. Probe with R0=0xFDE5 and R1=0 from a named root BOOT.EXE. R0=0xD610–0xD614 identifies the system drive. Earlier ROMs return 0xFFFF |
| INT 6–239 | Unsupported, returns R0=0xFFFF |

INT 2 installs independently for each core. Enable the corresponding MASK bit
and execute EI after registration. Hardware vector 14 is reserved for fatal
faults. The ROM calls the handler with R0 holding the vector and R1 its
bit mask. Acknowledge the source and the appropriate ACK register, preserve
R6–R13 and **return with RET**. The dispatcher restores R0–R5 and executes
IRET. Unregistered sources are masked and acknowledged. Clear level-sensitive
conditions before reenabling them. See [the native service test](../tests/services.asm).

### INT 3 files

R0 selects an operation. Except for metadata, R0 returns 0 for success,
1 for invalid request or I/O error, 2 for busy. Preserve R3–R13. File names
and synchronous buffers must fit in 0x100000–0x10FFFF. Use one open file at
a time. Legacy open replaces the previous handle. Calls 9–19 return busy while a file is open. Never issue competing
raw disk commands or change the cached FAT during a file session.

| R0 | Action | Arguments | Successful result |
|---|---|---|---|
| 0 | Open | R2:R3 points to an uppercase NUL-terminated name | Length in R1:R2 |
| 1 | Read | R2:R3 destination, R4 byte count | New byte position in R1:R2 |
| 2 | Write | R2:R3 source, R4 byte count | New byte position in R1:R2 |
| 3 | Seek | R2:R3 absolute byte offset from start | Position in R1:R2 |
| 4 | Close | None | Final position in R1:R2 |
| 5 | Start asynchronous read | R2:R3 even destination in low DRAM, VRAM, ARAM or LUT. R4=512. Position must be sector aligned | Position before transfer |
| 6 | Poll | Retry while R0=2 | Position after transfer |
| 7 | Create and open | R2:R3 name, R4 length 1–65535 | Length in R1:R2. New bytes are zero |
| 8 | Metadata | None | Flags in high byte of R0, status in low byte. R1:R2 creation or rename time |
| 9 | Open path | R2:R3 NUL-terminated path | Length in R1:R2 |
| 10 | Create path | R2:R3 path, R4:R5 positive byte length | Length in R1:R2 |
| 11 | Volume info | R2 physical index (0 internal, 1–4 external), R4:R5 even address of 32 bytes in low DRAM | Sector count in R1:R2 |
| 12 | Flush | R2 physical index | External backing synchronized. Internal persistence remains frontend-managed |
| 13 | Stat path | Request block, path to an entry | One record and media generation |
| 14 | List directory | Request block, directory path and token | Up to eight records, count, end flag, next token and generation |
| 15 | Make directory | Request block, new path | Directory created |
| 16 | Rename | Request block, existing path and unused basename | Entry renamed within its parent |
| 17 | Copy file | Request block, source and unused destination paths | New file published after data transfer |
| 18 | Delete file | Request block, file path and flags = 1 | File removed |
| 19 | Probe guarded mutations | None | R0 = 0 and R1 = 2 on updated 2.1 ROMs |

The volume descriptor contains type (u16), flags (u16), sectors (u32),
generation (u32), filesystem version (u16), sectors per cluster (u16),
a 12-byte padded label and four reserved bytes. Flag bits 0–3 denote
presence, writability, valid header and ambiguous label. See the
[native API test](../tests/drive_api.asm).

Reads and writes require a positive count fitting the file. Seek accepts EOF.
Writes preserve neighboring bytes and cannot grow the file. Poll an asynchronous
read to completion before another operation. The single outstanding request
uses DMA 1. Internal transfers signal disk event bit 9. External transfers use FuryLink event 11 and DMA 1 completion. Poll for the final status. Its destination must stay in one
64 KiB bank. To stream a larger resource, submit successive sectors or use
the raw disk controller for a known contiguous extent.

#### File management request v1

For selectors 13–18, pass an even R2:R3 in 0x100000–0x10FDF0 to
**528 bytes** of low DRAM. Set version 1, clear flags except for delete,
and supply NUL-terminated ASCII paths (up to 127 bytes, no spaces).
The ROM uppercases a private copy. Use characters 33–122, with slash
and colon reserved for paths and no backslashes. R0 returns 0 on success, 1 for invalid
input, stale token, protection or I/O failure, and 2 for busy. R1:R2
are scratch. R3–R13 are preserved. Ignore outputs on failure.

| Byte offset | Little-endian field |
|---|---|
| 0, 2 | u16 version, u16 flags |
| 4 | u32 directory token, initially zero |
| 8, 10 | u16 record count, u16 end flag (1 at end) |
| 12 | u32 media generation |
| 16, 144 | Two 128-byte paths. Only rename and copy use the second |
| 272 | Eight 32-byte result slots for stat or list |

Each result has a 12-byte zero-padded name (a full name has no terminator),
u16 flags at 12 (bit 0 directory, bit 1 read-only), first cluster at 14,
u32 size at 16, u32 timestamp at 20 and eight reserved bytes. Use stat
on a named entry and list on a directory, including roots such as
`LINK2:/`. List includes the parent record where present. Pass the returned
token to the next list on the same directory until the end flag is set.
There is one active enumeration per application. Starting another listing,
changing media or attempting a mutation can invalidate it. Restart at zero
on failure. Delete requires explicit confirmation and rejects directories,
read-only files and root `BOOT.EXE`. Copy never overwrites a name. The destination entry is published after
the data transfer. As with monitor commands, interruption during metadata
writes can require an offline filesystem check.

For example, with a zeroed block and `DISK:/` at 0x100010, repeat this
call until the word at 0x10000A is one. Consume the count at 0x100008
before each subsequent call.

```asm
ldi r2,0
ldi r3,16
ldi r0,1
st r0,[r2]
ldi r0,14
int 3
test r0,r0
jnz failed
```

#### Guarded file management request v2

Before enabling user-confirmed writes, call INT 3 with R0 = 19. Check both R0 = 0 and R1 >= 2. The original FuryOS 2.1 ROM returns an error. Existing v1 requests still work, but their paths alone cannot identify which disk the user confirmed. Keep reading through v1 selectors 13 and 14.

For selectors 15–18, use the same aligned 528-byte buffer, paths, flags and return codes as v1. Set the version to 2. Replace the v1 listing fields at offsets 4–15 with the following little-endian fields. Copy the identity from the original selection and retain it across confirmation.

| Offset | Input |
|---|---|
| 4 | u16 physical device for path one, 0 for DISK and 1–4 for LINK1–LINK4 |
| 6 | u32 generation of that device, zero-extend the internal controller's 16-bit counter |
| 10 | u16 physical destination device for COPY |
| 12 | u32 destination generation for COPY |

For rename the second path remains a basename. Only COPY uses the second binding, even when both paths are on the same disk. The service compares each mounted device and its generation before modifying the filesystem. An identity mismatch returns 1. Discard the request and inspect the current media before trying again. Pair this ROM with the updated controller that invalidates staged sector counts on ejection.

A binding detects disk replacement within the lifetime of the hardware counter. It does not lock files or make metadata updates transactional. Recheck selected entries after long prompts and avoid concurrent host edits. An interrupted operation can leave the original disk in need of an offline check.

### INT 4 hardware

R0 selects the operation and returns 0 for success or 1 for failure. R1 and
R2 are results or scratch. The ROM preserves R3–R13. Direct MMIO, DMA and
pipe instructions remain available.

| R0 | Function |
|---|---|
| 0 | Return MEDIA in R1 and DISK_STATUS in R2 |
| 1 | Read virtual seconds in R1:R2 |
| 2 | Identify slot R2 (0–3). R1 is ID (0xFFFF if absent), R2 is capabilities |
| 3 | Arm timer 0 for R2:R3 master ticks, zero to stop |
| 4 | Synchronous forward byte copy via DMA 2. Source R2:R3, destination R4:R5, length R6:R7. Use disjoint ranges |
| 5 | Select Prism mode R2 (0–5), page zero, default stride and disable layers |
| 6 | Stop the Clover sequence, release voices and set MASTER from R2 |
| 7 | Dequeue KEY in R1, zero if empty |

## Image layout and tools

FuryOS 2.1 accepts both FM16 executable versions. The [SDK](FurySDK.md#larger-executables)
defaults to v1 for compatibility with older ROMs.

| Format | Total sectors | Maximum file size |
|---|---:|---:|
| v1 | 2–127 | 65,024 bytes |
| v2 | 2–3,073 | 1,573,376 bytes |

Both use a 512-byte header sector with a 32-byte header and 1–20 ordered
24-byte descriptors. All fields are little-endian. Set the word at offset 4
to the version. The file size at offset 24 and each descriptor's destination
offset, source offset, stored length and memory length at offsets 4, 8, 12
and 16 are 32-bit fields. V2 uses both halves for stored data. The ROM
checks the directory length, chain and every descriptor before unlocking
PRAM. Zero-fill descriptors have flag 1, zero stored length and no payload.
Use zero for their source. Other flags and reserved fields must be zero.

Payload bytes
start at or after 512. Stored ranges and destination ranges increase without
overlap. Use `sdk/boot.py`'s `pack_segments` for precise placement. Tuples
contain the region name, byte offset and either bytes or an integer zero-fill
length. The entry must be even and the first instruction word must lie in
stored PRAM. The initial stack must be even in DRAM or at its upper limit.
Only the first 64 KiB of DRAM is available for preload. Higher banks serve
as scratch for headers, partial sectors, the FAT, directories and the stack.
The regular assembler packaging path retains the original padded layout.
V2 can preload all 256 KiB of PRAM, 1,024 KiB of VRAM, 128 KiB of ARAM
and 64 KiB of LUT in addition to the first 64 KiB of DRAM. Large reads
follow the FAT in order, with a scratch sector for partial transfers.
An I/O failure returns to the monitor with PRAM locked. A subsequent
launch must reload the program because some bytes may have changed.

FuryFS2 uses a 256 MiB raw image with 524,288 sectors of 512 bytes.
Sector zero holds the header, serial and label. Sectors 1–128 contain
the FAT. Sectors 129–143 are reserved zero. Cluster 2 starts at sector
144. Cluster n starts at sector 112 + 16n. Valid IDs are 2–32760.
Directory pages hold 256 records and directory length is 8192.
The ROM uses two 4 KiB FAT windows, an 8 KiB directory buffer and an
8 KiB transfer buffer. COPY fills destination clusters in 2 KiB pieces,
preserves flags and timestamps and publishes the name after the data
and FAT. Interrupted operations may leave incomplete updates or orphans.
Run the [offline checker](FurySDK.md#furydrive-images) before reuse.

FuryFS1 uses 512-byte sectors and four-sector clusters. Sector zero holds
the little-endian superblock defined in [disk.py](../sdk/disk.py). Sectors
1–64 contain 16-bit FAT links. Entries 0 and 1 are 0xFFFE. Zero marks free
space and 0xFFFF ends a chain. Cluster 2 starts the root at sector 68.
Cluster n starts at sector 60 + 4n. The last valid cluster is 16368.
Directory pages follow the FAT, with 64 records per page. Child slot zero
points to the parent directory's first cluster as `..`.

A 32-byte record contains a 12-byte NUL-padded name, flags (1 directory,
2 read-only, 4 hidden), one zero byte, the first cluster (u16), byte length
(u32), time in seconds since 1992-01-01 (u32) and eight reserved zero bytes.
Directories use length 2048 and follow links to additional pages.
Empty records are all zero. The SDK builder uses timestamp zero.

```sh
python3 sdk/furydisk.py check --tree work.f32
python3 sdk/furydisk.py list --tree --json work.f32
python3 sdk/furydisk.py extract --tree work.f32 TOOLS/TEST.EXE build/test.exe
```

Use the tree checker on unfamiliar volumes before writing. It checks parent
links, allocation ownership, cycles, orphaned clusters and lengths. The ROM
checks the chains it visits. It has no journal or full-volume repair utility.
The original flat SDK commands retain their stricter layout checks.
