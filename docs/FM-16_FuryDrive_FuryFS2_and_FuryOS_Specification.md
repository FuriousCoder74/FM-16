# FM-16 — FuryDrive, FuryFS2, and Named-Volume FuryOS
**Implementation specification / Codex handoff · Revision 1.0 (proposed) · December 23, 2026**

## 1. Intent and implementation rules

Add optional block storage to the four existing FuryLink expansion slots, enabling file transfers between disks, 256 MiB hard drives, and physical USB-backed storage on a Raspberry Pi runtime. Improve FuryOS with descriptive named volumes and logical aliases, not DOS/Windows-style drive letters.

The original FM-16 remains the baseline machine: its internal FuryDisk 32, 24 MHz master timeline, CPU/Prism/Clover/DMA timing, memory map, ROM service ABI, boot behavior, existing disk images and games must continue to work. Do not introduce host-dependent guest clock settings, additional guest RAM, or a mandatory hard drive. This is an additive expansion, not a new machine revision that invalidates existing software.

The new peripherals are optional and independently installable in any available FuryLink slot. The initial implementation MUST support multiple simultaneously mounted volumes. All platform frontends should share the same emulated controller and filesystem contract. Host implementation may differ.

**Implementation priority:** merge or reconcile pending Raspberry Pi PR #3 first, then implement in incremental commits. Do not fold the new architecture into that PR merely to get the base runtime accepted. No existing application or disk needs conversion to boot or run.

### Existing repository anchors

Inspect current HEAD before changing code. The following are known locations from the FM-16 repository around base commit `6344fba` (adjust to the latest merged tree):

- `spec/contract.py`: canonical opcode/register contract, feeds assembler and generated C++ definitions.
- `core/disk.cpp`, `core/machine.hpp`, `core/dma.cpp`: existing single internal disk controller, 512-byte sectors, DMA, media generation.
- `core/cards.cpp` and FuryLink frontend code: device enumeration, bounded FIFOs, readiness, clocked service, hotplug, device IRQ and DMA integration.
- `firmware/files.inc`, `firmware/services.inc`, `firmware/loader.inc`, `firmware/boot.asm`: FuryFS, file-service ABI, monitor and boot.
- `sdk/disk.py`, `sdk/furydisk.py`, SDK tools and compiler headers: image layout and validation.
- `docs/peripherals.md`, `docs/system/FM-16_Programmers_Guide.md`, hardware specification and `docs/Decisions.md`: public contracts.
- PR #3 (`https://github.com/FuriousCoder74/FM-16/pull/3`): standalone Pi init and frontend, disk library and durable save worker. Retain its existing behavior; use its generation-aware persistence design for new backing media.

Existing internal drive geometry is 65,536 × 512 bytes, 32 MiB. Existing FuryFS1 uses 2 KiB clusters, a 16-bit FAT, fixed geometry, 32-byte directory records and uppercase names of up to 12 characters. Existing ROM file services use one open file, Core 0, DMA 1, low DRAM buffers, and workspace `0x120000–0x1297FF`; check actual ROM and workspace usage before modifying.

## 2. Hardware models

Both FuryDrive models implement one controller protocol. Each installed device has one media unit. Hardware design is consistent with plausible early-1990s external expansion.

| Property | Internal FuryDisk 32 (unchanged) | FuryDrive F32 | FuryDrive HD-256 |
|---|---:|---:|---:|
| Raw capacity | 32 MiB | 32 MiB | 256 MiB |
| Byte capacity | 33,554,432 | 33,554,432 | 268,435,456 |
| Sector count | 65,536 | 65,536 | 524,288 |
| Sector size | 512 bytes | 512 bytes | 512 bytes |
| Media type ID | existing controller | 1 | 2 |
| Image extension | .f32 | .f32 | .f256 |
| Filesystem | FuryFS1 | FuryFS1 | FuryFS2 |
| Media transfer rate | existing 512 KiB/s | 512 KiB/s | 2 MiB/s |
| Nonsequential seek | existing 30 ms | 30 ms | 8 ms |
| User-removable backing | yes | yes | yes |
| Transport | existing controller | FuryLink | FuryLink |

Rates use binary units. F32 timing should match the original drive where possible, except for shared FuryLink transport bandwidth and arbitration. HD-256 is a nominal fixed-capacity removable virtual hard drive, not an unlimited host filesystem. USB media capacity is irrelevant once the backing image is mounted.

Use the existing 16-bit, 4 MHz FuryLink bus (maximum theoretical aggregate bandwidth 8 MB/s). Keep its existing grant rule of at most one transaction per six 24 MHz master ticks; do not grant expansion storage bypasses or bus-master privileges. Transfer rates are ceilings, not guaranteed observed bandwidth under contention. The CPU programs existing DMA descriptors to move data between an expansion FIFO and permitted guest memory regions.

### Timing model

- 30 ms = 720,000 master ticks; 8 ms = 192,000 master ticks. A nonsequential command pays the appropriate seek latency; a following command beginning at the last successfully completed command's next LBA may skip seek. Reset/insertion/removal/error invalidates sequential state.
- Service a 16-bit payload word at the configured media rate using integer accumulation against 48,000,000 (two bytes per 24 MHz master tick rate). F32 increment 524,288; HD increment 2,097,152. Preserve a fractional remainder, do not accumulate unbounded credits when FIFO is blocked. A blocked device may delay service; never catch up at an instantaneous burst faster than its contract.
- FIFO capacity is 256 words (one sector). READ waits if RX full; WRITE waits if TX empty. Arbitration independently gates accesses from CPU/DMA. No silent overwrites or fire-and-forget reads.
- The rate counts simulated media word service, not host file I/O speed. Simulated sectors are 512 bytes, data words low byte then high byte. Media activity advances only with guest virtual time.
- Reset/abort/removal must terminate pending requests and cancel associated slot DMA according to the existing FuryLink endpoint rules. Completed write sectors survive abort; a partially received sector does not commit. On read, DONE means every requested word has been successfully drained through the FIFO (not merely prefetched). On write, DONE means all sectors have been committed to the emulated medium.
- Independent controllers can have active commands concurrently. A slot does not reach into guest RAM. Firmware may serialize its own operations, and all devices share the existing arbiter.
- A host backed read or persistence barrier may block host wall-clock execution, but cannot change guest-clock ratios or inject nondeterministic numbers of ticks. Record externally injected media events and I/O failures for deterministic replay. In-memory test backends must be deterministic.

## 3. FuryLink device contract

Device ID **8** (proposed; verify unused at implementation time), maker `0x4616`, revision 1, CAPS 3 (PIO + DMA). Use existing slot base `0xF10000 + slotIndex * 0x100`, guest slot indices 0–3. Add canonical symbolic names to the central contract; do not duplicate literal addresses throughout firmware/tools.

### Common slot registers (existing meanings)

| Hex offset | Name | Storage use |
|---|---|---|
| 00–06 | ID, MAKER, VER, CAPS | Discovery; absent ID FFFF |
| 08 | STATUS | Number of available IN words (0–256), as for existing FIFO profiles |
| 0A | CTRL | Reserved for storage revision 1; write zero only |
| 0C | CMD | Storage command, below |
| 0E | IN | Receive word during READ |
| 10 | OUT | Transmit word during WRITE |
| 12 | SIZE | 256 words |
| 14 | IRQ | Existing write-one-to-clear cause latch |
| 16 | MASK | Existing IRQ mask, default 000F |
| 18 | DMA | Existing receive/transmit enable mask |

Keep common IRQ bits: bit 0 receive/data or completion notification; bit 1 transmit capacity/consumption or completion notification; bit 2 error; bit 3 media presence change. READ completion raises bit 0; WRITE and FLUSH completion raise bit 1. IDENTIFY can raise bit 0; EJECT raises bit 3. Acknowledge the CPU FuryLink event (bit 11) separately. Never assume that a notification implies success; check FLAGS/ERROR/generation. Retain existing FIFO behavior, direction checking, bounded queues and side-effect-free readiness probes.

### Profile-specific registers

Use the currently unused range starting at hex 40; verify no conflicting definitions in newer main. All registers are 16-bit, little-endian, aligned. Paired values low word first. Geometry is immutable for the inserted media.

| Offset | Symbol suffix | Access | Meaning |
|---|---|---|---|
| 40 | FD_TYPE | R | 0 no medium; 1 F32; 2 HD-256 |
| 42 | FD_SECTOR_BYTES | R | 512 with medium, else 0 |
| 44 | FD_CAP_LO | R | Sector count low word |
| 46 | FD_CAP_HI | R | Sector count high word |
| 48 | FD_LBA_LO | RW | Command start LBA low word |
| 4A | FD_LBA_HI | RW | Command start LBA high word |
| 4C | FD_COUNT | RW | Number of sectors, 1–65,535 for READ/WRITE |
| 4E | FD_FLAGS | R | Status bits below |
| 50 | FD_ERROR | R | Latest error code |
| 52 | FD_DONE | R | Whole sectors completed by current/last command |
| 54 | FD_GEN_LO | R | Media generation low word |
| 56 | FD_GEN_HI | R | Media generation high word |
| 58 | FD_OUT_FREE | R | Available transmit FIFO capacity during WRITE, else 0 |
| 5A–FF | reserved | — | No undocumented behaviors |

FD_FLAGS: bit 0 PRESENT; 1 WRITABLE; 2 BUSY; 3 DONE (success); 4 ERROR; 5 RX_READY; 6 TX_READY; 7 DIRTY (emulated backing has unflushed changes). Other bits zero. DIRTY is independent of DONE. Presence and write protection are authoritative; geometry is zero if no medium. Quadword or multiword guest access is not atomic: use high/low/high when reading changing generation. Read geometry only while generation is stable.

CMD values:

| Value | Operation |
|---|---|
| 1 | RESET: clear FIFO, command and IRQ; cancel pending DMA; preserve mounted media and already committed sectors; do not discard dirty data |
| 2 | IDENTIFY: refresh readable profile fields; done immediately in virtual controller when idle |
| 3 | READ: snapshot LBA/count, then stream words from IN |
| 4 | WRITE: snapshot LBA/count, then receive words at OUT |
| 5 | FLUSH: wait for completed emulated writes and request backing durability; no payload |
| 6 | ABORT: cancel operation and slot DMA; report aborted status, preserve whole completed write sectors |
| 7 | EJECT: only idle, flush successfully first, then remove medium; host may request confirmation before initiating |

FD_ERROR: 0 none; 1 invalid command/register/parameters; 2 no medium; 3 busy; 4 write protected; 5 out of range; 6 aborted; 7 removed/media changed; 8 storage I/O failure. If existing shared error conventions require alignment, document exact mapping and add tests. DMA endpoint error codes remain existing DMA codes, not these device codes.

Reject zero count, start beyond capacity, count greater than capacity minus start, unsupported CTRL/commands, or write to protected media, before transferring anything. Use checked arithmetic rather than overflow-prone addition. Parameters may be written only while idle; snapshot when accepting a command. Only ABORT and RESET are accepted during BUSY; a rejected command cannot alter the active transfer. A new accepted command clears old DONE/error and resets FD_DONE. Never clear dirty state merely because a write was queued for host persistence.

Media generation increments on insertion, ejection, or replacement; a controller reset should not change media identity. The frontend must preserve generation/identity across snapshots and invalidate stale handles on change. Hot removal may leave completed sectors on the backing; no atomicity is promised across an entire multi-sector transfer.

### Guest DMA

Follow existing programming guide for fixed-address word IN/OUT endpoints. Make the controller ready only in the correct phase and direction, honor slot DMA enable bits, and test full/empty FIFO handling. Firmware validates its own destination/source and DMA channel (normally existing file-service DMA 1). Do not alter existing DMA channels, grant priority, endpoint protections, or per-chip clocks. Direct host I/O is never a guest memory-writing shortcut.

Firmware must monitor DMA and device status, validate the captured generation, and cancel the other side on errors. A device completing successfully is not sufficient if DMA failed; both must complete. Use finite recovery paths for missing media and invalid endpoints; do not spin indefinitely.

## 4. FuryFS2 on-disk format

### Compatibility

FuryFS1 remains the exact legacy .f32 format. Do not reinterpret its reserved bytes or relax its existing validation merely to add a label. Keep the legacy boot image format, root BOOT.EXE placement and reserved resource rules, directory handling, protection bits and native tools. FuryFS1 media names are session mount names (see section 5), not modifications to the image.

FuryFS2 is a separate version, initially for HD-256 only. It uses explicitly encoded volume geometry, larger clusters, a 16-bit FAT and unchanged directory-record fields. Version 2 tools must mount/check both versions but never auto-convert them. All integers little-endian. File length stays u32 (capacity and free clusters constrain actual length). No journaling or long filename support in initial revision; no hidden modern filesystem usage.

### Canonical F256 size and geometry

Raw image exactly 268,435,456 bytes; no outer header, partition table, container or compression. A sparse host file is permitted if it reads as exactly that length and every unwritten byte reads zero.

- Sector size: 512 bytes; total sectors: 524,288 (0x00080000).
- Cluster size: 16 sectors / 8,192 bytes.
- FAT starts at sector 1, length 128 sectors (65,536 bytes = 32,768 u16 entries).
- Sectors 129–143 reserved zero; data begins at sector 144, aligned to 16 sectors.
- Data clusters: (524,288 − 144) / 16 = 32,759.
- Valid cluster IDs: 2 through 32,760 inclusive. Cluster 2 is root. IDs 32,761–32,767 are unused and must contain zero FAT entries. Other IDs are invalid as cluster pointers.
- Cluster LBA = dataStart + (clusterID − 2) × sectorsPerCluster. Validate cluster ID and arithmetic before accessing.
- Root data begins at sector 144; root first cluster allocated. No F32-style reserved boot area in HD-256.
- Volume can initially store data and launch executables, but it is not an automatic cold-boot source. F256 boot bootloader capability is a separate future design.

### Sector 0 superblock

| Hex offset | Bytes | Field / required value |
|---|---:|---|
| 00 | 8 | ASCII `FURYFS2` plus NUL |
| 08 | 2 | Version = 2 |
| 0A | 2 | Bytes/sector = 512 |
| 0C | 4 | Total sectors = 524288 |
| 10 | 2 | Sectors/cluster = 16 |
| 12 | 2 | Root cluster = 2 |
| 14 | 4 | FAT start sector = 1 |
| 18 | 4 | FAT sector count = 128 |
| 1C | 4 | Data start sector = 144 |
| 20 | 4 | Data cluster count = 32759 |
| 24 | 4 | Feature flags = 0 (unknown nonzero rejected) |
| 28 | 12 | Volume label, uppercase ASCII, NUL padded, 1–12 characters |
| 34 | 4 | Optional volume serial, u32, nonzero for newly formatted images; not a security identifier |
| 38 | 456 | Reserved zero |

Geometry values are exact for HD-256 v1; the driver consumes validated geometry rather than compiling those constants into every routine. Serial generation must be explicit/deterministic in image tooling and virtual format (e.g., supplied by SDK, or generated from recorded format parameters); serial is not a unique security identity. Mount identification additionally uses device and generation. Label is validated as specified in section 5. Do not use host wall-clock timestamps in deterministic tests.

FAT entries: 0 and 1 = FFFE; 0 = free; FFFF = end of chain; valid allocated next pointers = 2–32760. No other reserved sentinel is needed for initial revision. Fresh root entry 2 = FFFF. All other entries zero.

### Directory layout

Same 32-byte directory record field layout as FuryFS1, interpreted with volume-specific cluster size.

| Offset | Bytes | Meaning |
|---|---:|---|
| 00 | 12 | Uppercase ASCII file/directory name including extension, NUL padded |
| 0C | 1 | Flags: directory 1, read-only 2, hidden 4; others zero |
| 0D | 1 | Reserved zero |
| 0E | 2 | First cluster |
| 10 | 4 | Length in bytes |
| 14 | 4 | Seconds from virtual epoch 1992-01-01, same as existing |
| 18 | 8 | Reserved zero |

All-zero record is vacant. Root directory does not require a parent entry. Each child directory begins with a `..` record naming the parent's first cluster, directory flag set and length 8192; directory record length is one logical cluster regardless of its chain length, matching the legacy convention. Every cluster holds 256 records. Directory growth follows FAT links. Ordinary files use allocated chains with exact length, not necessarily contiguous. For initial compatibility, nonempty files only; do not invent inconsistent zero-length semantics. Preserve readonly and hidden flags. Names obey existing FuryFS1 filename validation, including invalid delimiters, no traversal using unsupported names, no duplicate names within a directory, and special handling for `..`.

### Integrity and mutation rules

- Validate superblock, bounds, reserved fields, FAT pointers, chain ownership, cycles, termination, lengths, directory parent links, duplicate entries and orphaned allocations. Use checked 32-bit/64-bit arithmetic in tools and correctly paired arithmetic in guest.
- Mount malformed volumes as invalid/read-only diagnostic state; no formatting unless explicitly requested. Do not silently repair. A full offline tree check is required before shipping image tools; ROM may use bounded on-demand validation and fail safely.
- No journaling in v2. Favor safe write order: initialize new data, persist FAT allocation, publish directory entry last; for delete, remove directory reachability before freeing chain. Flush boundaries and failure handling must be documented. A power cut or media removal can still leave orphaned clusters (or incomplete updates); never promise transactional filesystem semantics. SDK checker must detect inconsistencies.
- Copy/create failures must not leave a successful destination reported incorrectly. Preserve existing destination by default (explicit overwrite required; safest initial implementation is reject existing destination). Attempt cleanup of new partial allocations while media identity remains valid; otherwise report possible incomplete filesystem update.
- A fully formatted image has canonical superblock, root FAT entry and empty root; all other metadata zero. Full zeroing of free data sectors is not required when formatting an existing volume, but SDK-created fresh images read zeros. Warn that FORMAT destroys access to existing files, not that it securely erases media.

## 5. Named volumes and aliases

**Do not introduce A:, B:, C: drive letters.** Separate device identity, mounted-volume identity and logical aliases.

| Physical name | Meaning |
|---|---|
| DISK: | Built-in F32 controller |
| LINK1: ... LINK4: | Physical FuryLink slots 1–4 (guest indices 0–3); no renumbering on insert/remove |

A storage device may have an inserted and mounted named volume. Example: DISK contains REEF, LINK1 contains BACKUP, LINK2 contains ARCHIVE. Volume labels follow the media when moved. Device identifiers remain attached to physical locations. Absent/non-storage devices report appropriately.

### Path grammar

- Canonical absolute external-volume path: `VOLUME:/DIR/FILE`, e.g. `ARCHIVE:/GAMES/REEF/SAVE.DAT`.
- Physical device paths: `DISK:/BOOT.EXE` or `LINK2:/MUSIC/SONG.CLV`, resolved against the current generation only. This provides recovery from ambiguous names and an address for raw operations.
- Reserved alias paths: `BOOT:/ASSETS/FISH.FIM`, `SAVE:/REEF/SAVE.DAT`, `HOME:/ARTWORK`, `SYS:/VERSION.TXT`.
- Existing simple names and relative paths continue to resolve against current working directory; default at boot is internal disk root, and old game file calls retain their existing boot-volume behavior.
- Accept ASCII case-insensitive input, canonical uppercase storage. Path separator slash; colon only as prefix separator. A leading slash without prefix means root of current volume. Implement `.` and `..` navigation without escape above a volume root. Reject malformed, overlong, nonexistent or ambiguous prefixes; no implicit mount of arbitrary host files.
- Max complete path 127 ASCII bytes excluding NUL; max component 12 bytes using existing resource naming restrictions. Fixed buffer, validate length before accessing more bytes. A root path ends with slash. No quoted spaces in volume labels; preserve existing filename parsing or explicitly reject unsupported quoting for monitor commands.
- Labels: 1–12 characters matching `[A-Z][A-Z0-9_-]{0,11}`. Reserve DISK, LINK1–LINK4, SYS, BOOT, SAVE and HOME; reserve assigned alias names as well. On rename/assignment refuse namespace collision. Use uppercase comparison and NUL padding.
- FuryFS2 label is on-disk and portable. FuryFS1: use session name supplied via validated host mount metadata or explicit LABEL/ASSIGN, never write to reserved FuryFS1 bytes. If none, use physical name as its only prefix. Do not silently use an arbitrary host pathname as guest label. Host-provided mount names are part of deterministic external mount events.
- If two inserted volumes have the same label, show both and mark AMBIGUOUS; no unqualified label resolves until conflict is fixed. Both remain accessible via physical device names. Do not silently redirect a name after hotplug; held open handles remain pinned to device plus media generation, and fail on removal/replacement. A newly resolved label may find a different medium only after re-resolution.
- Keep current volume and working directory associated with media identity and generation. On eject/replacement invalidate it and reset safely to internal root or no-media prompt; no stale directory pointers.

### System aliases

| Alias | Resolution rules |
|---|---|
| SYS: | Reserved read-only virtual FuryOS system resources; initial minimal synthetic namespace with VERSION.TXT/help entries if ROM budget permits. Do not pretend ROM is writable or a raw block device. At minimum implement VERSION.TXT and reject unavailable paths. |
| BOOT: | Always pinned to the physical volume and generation from which current program was launched. At no-program monitor boot, resolves to internal disk root if present, otherwise unavailable. Invalidated on eject/replacement; never jumps to a new disk with the same label. |
| SAVE: | User-selected mounted volume or directory for application saves. Must be writable when used for write operations. Unassigned => explicit alias-unavailable error; existing software remains free to save on its legacy boot volume. |
| HOME: | User-selected mounted volume or directory for personal files; same lifetime and path rules as SAVE. |

SYS and BOOT cannot be reassigned. SAVE and HOME are reserved but assignable. Optional user-defined aliases may follow the same name grammar and collision rules; bound table of at most eight user assignments (including SAVE/HOME), and at most 127 characters per stored target. Resolve to a validated volume and directory, not recursive alias chains. Alias binding records target volume identity/generation and directory path; stale bindings are unavailable, not silently rebound. A session alias survives returning from a program to monitor but not a cold reset unless explicitly restored. An alias can be re-assigned by the user following removal. Named volumes can move across ports and be resolved by name on a new operation; existing handles/BOOT/explicit session bindings must not be retargeted implicitly.

Optional persistence: support an explicit, user-controlled alias configuration on host or guest startup settings only when agreed, never hidden writes to game media. Such settings must resolve names anew on boot, reject ambiguities, and be captured as deterministic configuration. Do not implement automatic fallback SAVE to unknown writable devices. Initial runtime can leave SAVE/HOME unassigned; new applications should show an understandable prompt and permit a chosen destination or explicitly fall back to their boot disk when writable.

## 6. FuryOS changes

### Mount, volume and file architecture

Create a shared block-device abstraction in ROM/firmware:
- device identity, capacity, geometry, writable/status, generation, read/write sector ranges, flush, safe eject;
- internal controller adapter using unchanged F32 registers, external adapter using FuryDrive FIFO/DMA;
- volume context with validated filesystem version/geometry, root/cwd, label, media identity;
- one explicit file context per operation with position/size/cluster/generation, not global state that is silently changed by another operation.

Use existing Core 0-only file service and DMA 1 ownership. Do not implement concurrent file system mutations by separate cores in v1. Core 1 should use existing message pipes to request Core 0 operations. Make non-reentrant behavior explicit and return busy rather than corrupting state. Keep raw storage access serialized where required. A low-level guest can drive hardware directly, but cannot safely mix raw writes with a mounted filesystem's cached FAT without invalidation/remount.

**Memory budget:** existing file services reserve 0x120000–0x1297FF (38 KiB), and 0x13FC80–0x13FEFF for monitor/session. Do not claim the entire larger FAT in guest RAM. Replace the fixed 32 KiB FAT cache with bounded FAT sector/page caches, tagged by device/generation. Flush dirty pages before reuse, enforce consistent ordering, and validate directory pages/chain links. Plan for a 4–8 KiB data copy buffer and 8 KiB directory cluster buffer; reuse scratch between monitor and services where safe. Keep within existing reserved workspace and existing PRAM/DRAM/ROM capacities. Audit current fixed offsets, DMA restrictions, stack, async destination rules, and firmware free space. Suggested scratch allocation (not ABI): two 4 KiB FAT page caches, 8 KiB directory, 8 KiB transfer, 8 KiB copy, 6 KiB remaining scratch. Stream metadata if ROM or workspace pressures demand it. Avoid unnecessarily retaining multiple 8 KiB buffers when safe reuse is possible. No large host buffers masquerading as guest memory.

Do not silently expand the 32 KiB ROM if new firmware does not fit. Measure ROM usage early; use shared routines, compact tables or an explicit optional loadable FuryOS storage utility/extension if necessary, with a documented ABI and unchanged baseline boot behavior. Report any unavoidable architectural tradeoff rather than padding guest memory.

### ROM service compatibility

Existing INT 3 operations 0–8, inputs, returns, one-open-handle contract, Core 0 behavior, DMA requirements, low DRAM pointer range and preservation of R3–R13 stay compatible. Preserve old simple open/create semantics and bounds (including 16-bit create length and legacy F32 protection restrictions). For old apps launched from another valid volume, unqualified resource lookups use launch volume's cwd/root according to existing conventions. Async 512-byte operation continues to work on supported storage, with its current alignment/memory restrictions. Busy/error semantics stay intact; asynchronous read is pinned until complete or failed, including generation validation.

Proposed additive INT 3 selectors, confirm availability in merged repository:

| R0 | Name | Input | Return |
|---|---|---|---|
| 9 | OPEN_PATH | R2:R3 points to NUL-terminated qualified/relative path in low DRAM | Existing open result: length R1:R2 |
| 10 | CREATE_PATH | R2:R3 path; R4:R5 unsigned 32-bit byte allocation length | Existing create result: length R1:R2; fail if exists by default |
| 11 | VOLUME_INFO | R2 physical index (0 internal, 1–4 FuryLink); R4:R5 low-DRAM pointer to 32-byte result | R0 status; R1:R2 = total sectors on success |
| 12 | FLUSH_VOLUME | R2 physical index | R0 status; wait for successful persistence barrier |

Both legacy and new open/create operate the same public single handle. READ (1), WRITE (2), SEEK (3), CLOSE (4), ASYNC READ (5), POLL (6), STAT (8) then operate on that handle. Do not add a global mutable drive selector opcode. Long file copies are an internal monitor operation using two bounded private contexts, not an incompatible change to the public ABI. If a public handle is open or a pending service conflicts, return busy and do not change its state. Preserve R3–R13; R0 low-byte status 0 success, 1 error, 2 busy; metadata high byte remains existing convention.

VOLUME_INFO 32-byte little-endian descriptor: offset 0 u16 media type (0 none, 1 F32, 2 HD-256); 2 u16 flags (present bit0, writable bit1, mounted valid FS bit2, name ambiguous bit3); 4 u32 total sectors; 8 u32 generation (zero-extend legacy internal generation); 12 u16 FS version (0 invalid/unformatted); 14 u16 sectors per cluster (0 if invalid); 16 char[12] label NUL-padded or zeros if unnamed; 28–31 reserved zero. Validate buffer range before writing. Virtual SYS has no physical index. Detailed errors in monitor text; additional structured error codes are optional future extensions, not required for current ABI.

### Monitor commands

Preserve existing DIR, CD, TYPE, COPY, REN, MD, DEL, FORMAT, RUN, DISKLOAD and RESET syntax. Extend their operands to accept qualified paths. Work on existing media exactly as before. Use descriptive errors for no media, write protection, invalid filesystem, ambiguous label or stale alias, destination exists, insufficient space, I/O error.

| Command | Behavior |
|---|---|
| VOLUMES | List valid mounted labels, physical devices, type, capacity and flags; show duplicates/invalid volumes appropriately |
| DEVICES | List DISK and all FuryLink slots, whether storage or another peripheral |
| CD ARCHIVE:/MUSIC | Set current volume/directory atomically after validating; CD / returns to its root |
| DIR [path] | List directory in qualified/current volume |
| COPY REEF:/SAVE.DAT BACKUP:/ | Copy file to destination directory using source basename; named file destination supported |
| COPY REEF:/SAVE.DAT BACKUP:/OLD.SAV | Copy/rename destination; fail if it already exists in initial version |
| REN, MD, DEL, TYPE | Existing behavior extended to paths; REN only within same mounted volume, cross-volume move not implicit; DEL retains mandatory YES confirmation |
| LABEL ARCHIVE WORKSHOP | Set validated FuryFS2 label, flush metadata; for FuryFS1 explicitly announce temporary session label only. Accept physical identifier to resolve duplicate names |
| ASSIGN SAVE ARCHIVE:/SAVES | Bind user alias to validated directory, reject collision/invalid target; no chained aliases |
| ASSIGN HOME ARCHIVE:/PAUL | Bind HOME likewise |
| ASSIGN | List current assignments |
| UNASSIGN SAVE | Remove assignable alias, not SYS/BOOT |
| FREE ARCHIVE | Scan FAT in pages, report free/total usable bytes with 32-bit math |
| FORMAT LINK2 YES [LABEL] | Format selected media with its matching FS; require explicit physical device/name and confirmation for new volumes; format label required for F256, prompt or reject if missing |
| FORMAT YES | Legacy internal disk behavior when internal volume selected; reject implicit destructive operation when a new external volume is selected |
| EJECT BACKUP | Flush, validate generation, close/invalidate associated contexts, eject; refuse unconfirmed failure/data loss |
| DISKCOPY DISK LINK1 YES | Raw sector-for-sector duplication between distinct equal-size F32 media, destination writable, explicit destructive confirmation; require no active/open filesystem handles; invalidate both caches and rescan destination |
| RUN ARCHIVE:/GAMES/DEMO.EXE | Load existing FM16 executable format using selected volume adapter, preserve protection checks and initialize BOOT alias |
| DISKLOAD / RUN with no name | Maintain original default: cold boot and DISKLOAD use internal F32 root BOOT.EXE; RUN without name repeats last successful launch only if same media identity remains valid |

Monitor prompt may display qualified current path; retain familiar READY text. If current prompt formatting is constrained, do not remove the classic boot experience. For errors, report what actually happened; a copy with a partial destination is not success. DISKCOPY initial support F32 only; F256 raw duplication via host utility or later expansion. Never copy from a device onto itself, even with two aliases. EJECT cannot eject SYS, and physical EJECT of the internal disk uses its established controller/host path.

### File copying and executable loading

Implement COPY as bounded source/destination context loop with 4–8 KiB chunks, exact lengths, partial-sector handling and media-generation validation on both sides. Never stage the entire source in guest RAM. Preserve file data, existing readonly/hidden flags where appropriate, and timestamp; if destination is new, set metadata after data success. Name conflict, write protection or insufficient capacity must be checked before destructive writes. Destination cleanup on failure best effort only on the same generation. Verify copied length; tests verify bytes/hash.

Executable loader must abstract volume reads including noncontiguous files, with original executable segment checks, PRAM unlock/lock, DMA permissions, task/stack setup, boot flag and load overlay behavior unchanged. Prefer staged existing paths rather than bypassing guest DMA. If qualified RUN from HD or external media requires substantial loader refactoring, land it after multi-volume copy and file APIs; acceptance requires it before declaring full support. No automatic HD cold boot in this release. Adding a user-selectable boot priority is a separate future decision.

## 7. Host integration and USB

### Shared core/backing storage

Introduce per-medium block backing (e.g., bounded SectorStore interface) for external FuryDrive, with memory-backed test implementation and file-backed production implementation. Internal legacy mount/eject APIs keep working; do not force migration of every existing frontend in the same first core commit. Avoid holding four full 256 MiB images in memory, especially on 512 MB hosts. A sparse/file-backed implementation with bounded cache (target ≤4 MiB clean cache per external drive; dirty snapshots bounded or persisted with backpressure) is preferred. Enforce exact image sizes, offset bounds and read-only permissions. Guest never receives a host pathname or raw disk handle.

Persist dirty sectors using a versioned generation and known-good baseline; track queued, in-flight, successfully persisted and failed updates separately. Host I/O errors are surfaced; keep changes recoverable and refuse misleading success. On failed partial write, retry all uncertain ranges (including ranges changed back to the old value) or rewrite entire image safely; never mark stale known-good content clean. Use durable fsync or platform-equivalent; for whole-image creation/replacement use temp file, durable write, atomic rename where supported, and directory/volume sync. No promises of power-cut atomicity on FAT filesystems. Maintain input/persistence logs without exposing secrets. A guest FLUSH is a deterministic command boundary and durability request; host may pause wall-clock execution at that boundary until a result is known, report success only after durability succeeds, and represent failures in replay. In-memory backend flush succeeds deterministically. Frontend safe eject/shutdown must await outstanding generations and refuse/offer explicit retry or discard on failure. Do not call asynchronous host I/O completion guest hardware timing.

Update snapshot/replay formats explicitly, versioned: preserve old state compatibility where possible; include per-slot device presence, geometry, generation, FIFOs, phases, seek/command state, pending transfers, dirty logical sectors/backing identity and logical mount labels. Never serialize unsafe host absolute paths as authority; restoring writable backing requires matching permitted identity and explicit handling of changed media. Deterministic state comparison must cover external disk content (canonical digest or independently verified base plus changed blocks), not just registers.

### Desktop frontends

Extend Hardware/FuryLink menu with FuryDrive F32 and HD-256. Install separately from inserting image; identify empty device, readonly mounting and status. Create blank F32 or F256 with explicit confirmation and label; select existing image of correct geometry; choose read-only by default for originals; writable copies for progress. Show per-slot mounted media, volume label, pending writes, safe eject, error, and keep old internal disk controls exactly functional. Close/reset preserve configuration as existing frontend does; distinguish machine reset from host exit. No host files copied into guest automatically. Provide an explicit SDK pack/extract route instead. Windows and macOS must use same guest block semantics.

### Raspberry Pi runtime / physical FM-16

PR #3 uses a minimal Linux kernel + initramfs, no ordinary desktop distribution. It currently manages the internal disk library and working save copies, and has been developing generation-aware persistence, disconnect handling and deterministic tests. Reuse those patterns, not a second mutually inconsistent save implementation. First land a compatible Pi runtime with single internal F32; then add external FuryLink device menus and backends. Existing images, settings, saves and disk library must remain readable.

- Add required USB mass-storage, SCSI disk and supported filesystem drivers to the pinned kernel/module closure; test on actual boards. Initial host filesystem support FAT32, because existing Pi image already uses vfat; exFAT optional, explicit and separately tested. Keep boot media distinct from pluggable USB.
- USB insertion: detect a removable USB storage volume, mount safely with restricted flags/no execution, inspect for an explicitly recognized image such as root `FURYHD.F256` of exact 256 MiB. Do not automatically reformat a USB drive or mount arbitrary physical sectors as guest media. A 512 MB or larger USB device is enough for a 256 MiB image plus host filesystem overhead; larger contemporary drives work unchanged. A marketed 256 MB drive may be too small.
- Insert image into a user-configured/first free eligible FuryDrive slot only; if multiple candidates or no eligible slot, ask via runtime UI. Do not evict other peripherals. F32 image selection on USB may be supported through the library, not auto-mount every .f32. Drive can also be created by host tools on SD or local filesystem.
- Respect read-only host media, permission and filesystem limits. Never expose arbitrary files, raw host disks, or the boot partition to guest. Mount noexec/nodev/nosuid where supported; avoid following symlinks outside permitted mount/media directories. No privileged shell needed for guest.
- Guest EJECT or runtime menu safe eject: stop new operations, drain/abort safely, flush generation, unmount USB filesystem only when all its mounted disk images released, then report safe removal. Physical removal before safe eject: report media removal/error and invalidate generation, cancel DMA, release cache and filesystem handles safely; completed but unpersisted data may be lost. Never continue writes against replacement media. Retain recoverable snapshot only if policy permits and offer explicit export/restore.
- Pi power button and shutdown must flush all writable attached storage, not just internal disk; do not say safe to unplug if persistence failed. A physically disconnected medium must not deadlock shutdown. Use explicit retry/cancel/discard behavior as PR #3 save UX.
- Keep Pi-specific scheduling, CPU governor and display/audio behavior separate from virtual clock specification. Smaller boards may run slower; hardware timing ratios must be identical. Test memory usage on Pi Zero 2 W/Pi 3, full speed on Pi 5, without requiring blanket support claims.

## 8. SDK and utilities

Extend existing disk tools, preferably common library plus CLI wrappers:
- `furydisk create-hd OUTPUT.f256 --label ARCHIVE` (or equivalent consistent CLI): create exact sparse/canonical F256, deterministic serial optional.
- `furydisk check --tree IMAGE`, `list IMAGE`, import/extract/mkdir/rename/label commands support both types through validated geometry. Maintain old command syntax and output for F32 where scripts rely on it.
- Safe image-to-image file copy, not raw guest emulator bypass: validate both volumes, recreate file and metadata under destination path; never modify source unless requested.
- Include size limits, safe output handling and explicit overwrite flags; use temporary output for offline mutations and validate before replacing original. Reject ambiguous labels/invalid FS, wrong capacities, path traversal, reserved names and corrupt chains.
- Add canonical F256 fixture generator rather than checking 256 MiB raw images into Git. Use sparse files in tests where possible, generate only needed sectors. Optional blank hard drive release image packaged compressed; no mandatory shipped HD required.

Suggested follow-on native utility **FuryCommander**: two-panel file browser, named volumes and alias navigation, COPY/rename/delete/create folder/free space, progress and cancellation, safe eject, no destructive operation without confirmation. Keep optional application separate from minimal ROM; implement after core volume/file operations and CLI correctness. Use existing UI primitives and 640×400 indexed display; no new Prism features.

## 9. Verification and acceptance plan

### Phase 0 — baseline and compatibility
- Merge/resolve PR #3 separately; run existing CTest, desktop smoke, existing boot/disk tests and saved determinism checkpoints. Record hashes and baseline timing. Confirm symbols, IDs, current ROM space, snapshot versions, DMA endpoints and firmware ABI before implementation.
- With no FuryDrive installed, original programs, boot screen, FuryOS commands, old images and F32 write/save behavior match baseline. No regression to Prism3D or LOW VISIBILITY, Reef, Clover tools or other FuryLink peripherals.
- Do not modify the internal drive's clock schedule or change relative CPU/DMA/Prism/Clover timing.

### Phase 1 — emulated hardware
- Mount exact-size F32/F256, reject invalid size; identify capabilities/capacity; sector 0, final LBA and out-of-range including overflow, multi-sector operations, odd/unsupported DMA direction, full/empty FIFO, command busy/error and IRQ mask/ACK.
- Test 30/8 ms seek and media rate in guest ticks under idle and contended bus. Verify no transfer while absent, readonly writes rejected, abort partial sector, two active slots, internal vs external competition, removal during DMA, generation increment, IRQ callback and DMA error.
- Verify host endian independence and replay identical outputs with scripted events across run chunks.

### Phase 2 — FuryFS and tools
- Golden F32 compatibility, valid F256 header/FAT/root; largest supported LBA and cluster, malformed header/reserved bits, short/long files, fragmented files, cycle/shared/lost clusters, duplicate names, parent consistency, read-only flags, free-space count and 32-bit lengths.
- Large file (>64 KiB and >2 MiB) byte-exact copy without allocating guest-sized file; copy across F32/F256 both directions if destination fits; F32-to-F32; directories with >256 records on F256; directory growth; partial-sector file tail; file name/path length bounds. Full-disk, invalid FS, power interruption and media-change failure cases.
- Cross-check SDK-created volumes against firmware-written volumes with offline checker. Never silently convert F32. Verify label persistence on F256 and label non-mutation on F32.

### Phase 3 — FuryOS UX and ABI
- VOLUMES/DEVICES/DIR/CD/COPY/LABEL/ASSIGN/UNASSIGN/FREE/FORMAT/EJECT/DISKCOPY and qualified RUN. Test exact filename syntax, path boundaries, root traversal, names with invalid punctuation, duplicate labels and physical fallback, reserved alias collision, unavailable HOME/SAVE, SYS readonly, BOOT pinned across swaps, stale open handle/async read rejected after removal.
- Preserve legacy internal boot behavior without drive letters; original ROM calls 0–8 unchanged, Core 1 denied, DMA 1 busy handled. Numeric count returns, R3–R13 preserved, low DRAM buffers validated. Test new calls against old and new volumes. ROM and guest workspace fit explicit limits.
- File copy uses limited buffers, can show progress without freezing display; no success on partial writes. Raw disk copy requires confirmation and rejects same device or incompatible sizes. Disk mount/configuration remains optional.

### Phase 4 — host and Pi acceptance
- Existing desktop and Pi disk library workflows with no expansion unchanged. Both mount and unmount multiple drives; persistence, read-only original images, media identity and UI status. Simulate open/mid-write/fsync failures, retry, reversion of dirty blocks, removal/reinsert, full media, shutdown with pending changes. No data loss on normal shutdown; explicit warning on discard/failure.
- Compare state and audio/frame hashes using David's determinism suite where applicable; add scripted external storage tests, not merely different builds of same core. Test on Mac, Windows and ARM64 Linux; real Pi USB, physical removal, HD-256 transfer and memory/perf limits. Record what boots/runs/full speed/fully tested separately. QEMU is useful for controlled failure cases but not a substitute for physical USB performance tests.
- Verify the image is portable: write/flush on Pi, safely unplug, open on desktop with SDK, verify label, directory and data; mount same image read-only, then use disposable writable copy.
- Document guest timing and geometry in hardware/programmers guides, FuryLink peripherals guide, FuryOS help, SDK docs and Pi README. Update generated docs from canonical definitions rather than hand-maintaining conflicting tables.

## 10. Example expected user experience

```text
FURYOS
READY
> VOLUMES
NAME       DEVICE   TYPE     CAPACITY
REEF       DISK     F32      32 MIB
BACKUP     LINK1    F32      32 MIB
ARCHIVE    LINK2    HD256   256 MIB

> ASSIGN SAVE ARCHIVE:/SAVES
SAVE: READY
> COPY REEF:/SAVE.DAT BACKUP:/
1 FILE COPIED.
> CD ARCHIVE:/MUSIC
ARCHIVE:/MUSIC > DIR
SAMPLES    [DIR]
PATCHES    [DIR]
SONGS      [DIR]
ARCHIVE:/MUSIC > EJECT BACKUP
SAVED. BACKUP MAY BE REMOVED.
```

For real hardware, the USB device contains a portable F256 image rather than exposing its host filesystem to FuryOS. The standard internal disk remains able to boot independently. A named volume may be inserted into a different physical FuryLink slot; newly resolved qualified paths remain descriptive, while open file contexts remain correctly pinned to the original media.

## 11. Decisions and non-goals

- Adopt named volumes and system aliases instead of drive letters; physical slot names provide an unambiguous escape hatch.
- FuryDrive is optional device ID 8 (verify before landing), F32 + HD-256, fixed sector size, shared bus, common storage protocol.
- FuryFS1 untouched; FuryFS2 is fixed initial 256 MiB geometry with portable label, larger clusters and 16-bit FAT. No automatic conversion.
- Default boot stays internal F32; external executable launch supported separately, no HD autoboot. SYS is a minimal read-only logical namespace, not a physical drive.
- No new instruction set, RAM, raw USB passthrough, modern guest USB stack, native FAT32/exFAT guest filesystem, partition scheme, networking, journaling, long filenames, unrestricted host filesystem, arbitrary device bus mastering, or faster guest clocks.
- Register offsets, disk layout, alias lifetime and ABI selectors in this proposal are concrete design decisions for implementation; if newer canonical repository assignments or ROM constraints require changes, report them clearly and update the specification with the rationale instead of silently changing behavior. Implementation work should be divided by phase and keep old tests passing.
