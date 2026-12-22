# FuryOS monitor and programming reference

## Running and finishing a program

Mount `build/Diagnostics.f32` and enter `DISKLOAD` at the prompt. After the report,
FuryOS prints `READY.` and a new prompt. Enter `RUN` to repeat the test. This
also works with `build/benchmark/disk.f32`. Hold Shift at power-on to skip
automatic loading. Inserting a disk at the prompt leaves the command line active.

| Command | Effect |
|---|---|
| `HELP` | List all monitor commands, including file operations and confirmation syntax |
| `HELP FILES` | Show the shorter file command reference |
| `MEM`, `DISKINFO` | Show memory, version, media and write access |
| `DISKLOAD`, `RUN BOOT.EXE` | Start the root boot executable |
| `RUN NAME` | Validate and launch a file in the working directory |
| `RUN` | Reload the last successful launch on this insertion of the disk |
| `DIR`, `TYPE NAME` | List visible names or print a text file using the uppercase console font |
| `CD NAME`, `CD ..`, `CD /` | Enter a child, parent or root directory |
| `MD NAME` | Create a directory |
| `COPY A B`, `REN A B` | Duplicate or rename within a directory. B must be unused |
| `DEL NAME YES` | Delete a writable resource file |
| `FORMAT YES` | Rebuild the superblock, FAT and root. **All files become inaccessible** |
| `RESET` | Clear the monitor screen and keep the last launch |

**Disk → Mount Empty Disk…** creates a new, formatted 32 MiB `.f32`
file and mounts it writable. Pick a new filename outside `build/`. Use
`DIR` or `MD TOOLS` immediately. There is no boot executable on an
empty disk. No restart or `FORMAT YES` is needed. Unmount to flush changes.

Use uppercase names of 1–12 printable ASCII characters, with the extension
included. The command line uses spaces as separators. Navigate one component
at a time. Changes require writable media. The boot allocation at clusters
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
| INT 1 | Exit on Core 0. Stops only the calling worker on Core 1 |
| INT 2 | R0 hardware vector, R2:R3 even PRAM handler address. Zero removes the handler. Returns R0=0 on success or 1 for an invalid request. Preserves R1–R13 |
| INT 3 | File operations below, Core 0 |
| INT 4 | Hardware helpers below, Core 0 |
| INT 5–239 | Unsupported, returns R0=0xFFFF |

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
a time. A new open replaces the previous handle. Never issue competing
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

Reads and writes require a positive count fitting the file. Seek accepts EOF.
Writes preserve neighboring bytes and cannot grow the file. Poll an asynchronous
read to completion before another operation. The single outstanding request
uses DMA 1 and signals disk event bit 9. Its destination must stay in one
64 KiB bank. To stream a larger resource, submit successive sectors or use
the raw disk controller for a known contiguous extent.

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

The ROM accepts 2–127 whole sectors, including a 512-byte header sector
with a 32-byte header and 1–20 ordered 24-byte descriptors. Payload bytes
start at or after 512. Stored ranges and destination ranges increase without
overlap. Use `sdk/boot.py`'s `pack_segments` for precise placement. Tuples
contain the region name, byte offset and either bytes or an integer zero-fill
length. The entry must be even and the first instruction word must lie in
stored PRAM. The initial stack must be even in DRAM or at its upper limit.
Only the first 64 KiB of DRAM is available for preload. Higher banks serve
as scratch for headers, partial sectors, the FAT, directories and the stack.
The regular assembler packaging path retains the original padded layout.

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
