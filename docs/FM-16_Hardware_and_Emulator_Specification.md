# FM-16 — Hardware, Firmware & Emulator Specification

**Manufacturer:** Furio Systems  
**Machine:** FM-16 (the Fury Machine)  
**Fictional introduction year:** 1992  
**Specification:** 0.1 — initial implementation baseline  
**Audience:** emulator, firmware, assembler, toolchain and game developers  
**Project owner:** Paul Furio

## 1. Purpose and status

The FM-16 is an original fantasy computer inspired by the creativity and limitations of the late 1980s and early 1990s. It is not compatible with any existing computer or console. It is primarily a gaming and multimedia machine, but also supports native applications, removable storage and peripherals.

The goal is to create a believable, deterministic virtual machine that can run original compiled or assembled guest programs, rather than a modern game engine with a retro visual filter. Resource limits, asynchronous devices, hardware timing and explicit interprocessor communication are part of its personality.

This document consolidates the agreed design conversation and supplies **proposed implementation defaults** where it did not settle binary encodings, register layouts, numeric precision, timing or file structures. Those defaults should be treated as the version 0.1 contract for a prototype, not as previously agreed silicon details. A developer should not silently change an architectural limit to make a demo work. Record unresolved choices and incompatible changes in a versioned architecture decision log.

The intended system is a virtual computer; no claim is made that the entire architecture would have met a particular 1992 manufacturing budget. The dedicated 64 KiB pixel-combiner memory is an especially ambitious feature for that period.

## 2. Branding

| Component | Name |
|---|---|
| Company | Furio Systems |
| Computer | FM-16 |
| CPU | Gemini-16 |
| Video processor | Prism |
| Audio processor | Clover |
| Operating system | FuryOS |
| Removable disk | FuryDisk 32 |
| Expansion interface | FuryLink |
| Assembler | FuryASM |
| Development kit | FurySDK |
| Proposed music editor | CloverTracker |
| Emulator | FM-16 emulator (working name: Virtual Fury) |

## 3. Hardware at a glance

| Resource | First-generation specification |
|---|---|
| CPU | Two identical in-order 16-bit RISC cores, 12 MHz each |
| CPU registers | 16 general-purpose 16-bit registers per core; PC, flags, interrupt/event state |
| Addressing | 24-bit byte addresses; little-endian; aligned word accesses |
| Program RAM (PRAM) | 256 KiB; read-only while applications execute |
| Data RAM (DRAM) | 256 KiB; monolithic shared, uncached, strongly ordered |
| Video RAM (VRAM) | 1 MiB, dedicated 32-bit local interface |
| Audio RAM (ARAM) | 128 KiB, dedicated |
| Pixel combiner SRAM | 64 KiB dedicated to Prism, independent of VRAM |
| System ROM | 32 KiB, includes FuryOS and boot resources |
| CPU pipes | Two independent 32-word × 16-bit hardware FIFOs, one per direction |
| DMA | Four independent asynchronous channels, bounded arbitration |
| Graphics | Prism 24 MHz; 60 Hz; 320×200 or 640×400; 4-, 8- or 16-bit color |
| Primary game mode | 640×400, 256 indexed colors from RGB565 palette |
| Graphics primitives | 64 sprites, two tilemaps, programmable blits, affine transforms, lines/rectangles/triangles |
| Audio | Clover, four voices; each stereo-panned voice is dual-oscillator synth OR 8-bit PCM |
| Audio pipeline | 22,050 samples/s; 12-bit signal stages, wider arithmetic intermediates; signed 12-bit stereo DAC |
| Storage | One 32 MiB read/write FuryDisk 32; 512-byte sectors |
| External inputs | Two joysticks, keyboard, relative mouse; hardware cursor |
| Expansion | Four FuryLink ports, shared 16-bit 4 MHz bus, interrupts and optional DMA |
| Boot | Automatically load bootable disk; otherwise boot to FuryOS monitor |
| Host targets | macOS and Windows first; portable core, optional Linux support |

The four main RAM regions total 1,664 KiB (1.625 MiB). Adding combiner SRAM and system ROM brings those memory resources to 1,760 KiB; small peripheral FIFOs and registers are additional. Capacities are binary units: 1 KiB = 1,024 bytes.

## 4. System architecture

```text
                            32 KiB SYSTEM ROM
                                     |
                  256 KiB PROGRAM RAM / program controller
                         |                         |
                    Gemini-16 Core 0          Gemini-16 Core 1
                         |     FIFO 0 --> 1       |
                         |     FIFO 1 --> 0       |
                         +------------+------------+
                                      |
                         256 KiB DATA RAM controller
                                      |
                  +-------------------+-------------------+
                  |     4-channel asynchronous DMA        |
                  +------+------+--------------+----------+
                         |      |              |
                  Prism GPU   Clover audio   FuryDisk 32 / FuryLink
                  1 MiB VRAM  128 KiB ARAM    storage / external I/O
                  64 KiB LUT
                         |      |
                      Display  Stereo output
```

Each memory subsystem has its own controller. The two CPU cores share data RAM and do not have caches. Normal CPU stores block only the requesting core until committed. Audio, display, DMA and other execution continue independently.

### Proposed address map

All bus addresses are 24-bit. Instruction fetches are legal only in PRAM and system ROM. Ordinary CPU data instructions access DRAM and memory-mapped I/O; they cannot directly access PRAM, VRAM, ARAM or combiner SRAM. LPM reads program/ROM constants. DMA uses the global address map and may address device endpoints as authorized.

| Inclusive address range | Region | CPU / DMA access |
|---|---|---|
| 000000–03FFFF | PRAM | CPU fetch/LPM; loader DMA write only while unlocked |
| 100000–13FFFF | DRAM | CPU and DMA read/write |
| 200000–2FFFFF | VRAM | Prism/DMA read/write |
| 300000–31FFFF | ARAM | Clover/DMA read/write |
| 320000–32FFFF | Combiner SRAM | Prism/DMA read/write |
| F00000–F07FFF | System ROM | CPU fetch/LPM; DMA read only |
| F10000–F103FF | Four expansion register windows | CPU I/O; DMA designated data ports only |
| F20000–F200FF | System/core/interrupt registers | CPU I/O |
| F20100–F201FF | DMA registers | CPU I/O |
| F20200–F202FF | Disk controller | CPU I/O and designated DMA FIFO |
| F20300–F203FF | Input controller | CPU I/O |
| F20400–F204FF | Prism global/command/overlay registers | CPU I/O; authorized DMA data endpoints |
| F20500–F205FF | Clover global/voice registers | CPU I/O; authorized DMA data endpoints |
| Other addresses | Reserved/unmapped | Fault; do not wrap or alias |

A 24-bit address can be represented by an adjacent even/odd GPR pair: the low register contains bits 15:0, the low byte of the high register contains bits 23:16, and its upper byte must be zero. PC and address calculations use checked 24-bit byte addresses. MMIO registers are 16-bit aligned unless documented otherwise. A 24- or 32-bit MMIO field is represented by consecutive low/high words and captured at START/COMMIT, not piecemeal while a device runs.

## 5. Clocking and memory timing

Use an integer 24 MHz master clock in the reference emulator. One CPU cycle is two master ticks. A display frame is exactly 400,000 master ticks at 60 Hz (synthetic virtual timing; analog raster blanking totals are not mandated). Audio sample events use a rational accumulator: add 22,050 per master tick, emit when the accumulator reaches 24,000,000 and subtract the denominator. Both clocks must remain exact over long runs.

| Component | Rate / scheduling contract |
|---|---|
| Gemini-16 cores | 12 MHz; independent eligibility and stall state |
| PRAM controller | 24 MHz; alternate fixed instruction-fetch slots, one per core per CPU cycle |
| DRAM controller | 24 MHz; one aligned byte/word transaction per granted slot; round-robin among active requesters |
| DMA | 24 MHz state machine; source read, buffer, destination write |
| Prism processing | Up to 24 MHz issue rate; constrained by local memory traffic and primitive setup |
| VRAM controller | 24 MHz, 32-bit transactions; bytes/words use lane masks |
| Scanout | 60 Hz; deterministic priority/reserved bandwidth, separate from rendering |
| Clover | 22.05 kHz sample output; independent of CPU and video |
| FuryLink | 4 MHz; one 16-bit transfer per eligible bus slot |

PRAM is monolithic, not bank-interleaved: the two cores cannot contend for ordinary single-word instruction fetches because their slots are reserved. Multiword instructions consume additional fetch cycles. LPM from PRAM/ROM uses that core's program-access slot. ROM instruction fetch is not subject to PRAM write activity. Program RAM can be unlocked only in a loader-controlled state with no application core executing from it; Core 0 may execute ROM loader code.

DRAM is likewise monolithic. If two CPU/DMA requests arrive for the same memory cycle, arbitration serializes them; at no time may a CPU read a partially committed aligned word. A race over which complete value is read remains a guest software issue. No global core stall, cache flush, or coherency protocol exists. A 24 MHz × 16-bit DRAM interface has a theoretical 48 MB/s peak under the idealized timing model; DMA and CPU accesses share it.

The 32-bit Prism memory path has a nominal 96 MB/s peak. In 640×400 8-bit mode, visible scanout needs 15.36 MB/s. A combined pixel may logically use 1-byte source read, 1-byte destination read and 1-byte write while the LUT read is local. Actual transaction counts vary with alignment, lane packing and transforms. Do not promise 24 million complex pixels/s; use explicit accounting. Scanout must never starve.

Recommended deterministic master-tick order: deliver scheduled external events; process memory grants/commit; update DMA and devices; update eligible CPU states; latch new events/interrupts; advance video/audio phase. Define and regression-test a fixed tie-break (core 0 before core 1 for otherwise equal events) and defer new requests to an eligible following bus slot. The same seed, disk, input and machine configuration must produce the same guest-visible trace.

## 6. Gemini-16 CPU

### Execution model and register set

- Two identical cores numbered 0 and 1. Core 0 boots at ROM F00000; Core 1 is halted until launched by software.
- 16 GPRs R0–R15; R14:R15 is the 24-bit stack pointer pair by calling convention. R13 may serve as frame pointer by ABI convention.
- 24-bit byte-addressed PC, 16-bit status register, interrupt enable and pending-event state.
- Fixed 16-bit base instruction words, optional extension words. Fetch and branch targets must be word aligned.
- Arithmetic wraps modulo 65536. No FPU, cache, MMU, speculative execution or OS process protection.
- Flags: Z (bit 0), N (bit 1), C (bit 2), V (bit 3), IE (bit 4). Other bits reserved. C is carry for add, no-borrow for subtraction. Signed predicates use N XOR V (and Z for inclusive comparisons). Non-flag-writing instructions preserve flags.
- Signed math uses two's complement; divide by zero, invalid encodings, odd word accesses and invalid addresses trap. A faulting instruction has no partial architectural effects.
- Stack grows down; push subtracts two from SP then writes a word; pop reads then adds two. A 24-bit PC is saved in two words, high then low, so the low word is at the top of stack. CALL/RET use that layout, and interrupts save PC plus status (status at top).
- All CPU instructions retire in order. A simple ALU base instruction takes one execution cycle after its opcode fetch; extension words, data accesses, stack ops and documented multi-cycle math incur extra cycles. Fetch/execute overlap is allowed only if it preserves the same specified timing. Start without speculative fetch. Provisional MUL 4 execution cycles, DIV/MOD 16, no base instruction retires more than once per CPU cycle.

### Proposed binary encoding (v0.1)

Use one canonical machine-readable ISA registry from which decoder, assembler/disassembler, docs and opcode tests derive. First word: high six bits opcode, next four bits field A, next four bits field B, low two bits M. Unused bits must be zero.

For two-register ALU ops A=destination, B=source, M=0. A single register uses A. An address operand uses even B with M=0 (pair R[B]:R[B+1]); optional M=1 adds a signed 16-bit extension displacement. For immediate load A is destination and the next word is immediate. For branch/call use A=B=M=0 and one signed 16-bit PC-relative extension in words, relative to the address after the extension. An indirect jump/call uses a pair in B. Branch targets must be executable. This encoding is an implementation proposal, not a pre-existing externally compatible ISA.

| Hex opcode | Mnemonic | Semantics / operand layout |
|---|---|---|
| 00 | NOP | No operation |
| 01 | MOV A,B | Register copy |
| 02 | LDI A,imm16 | Immediate extension |
| 03 | LD A,[B] | Word load |
| 04 | ST A,[B] | Word store |
| 05 | LDB A,[B] | Zero-extended byte load |
| 06 | STB A,[B] | Store low byte |
| 07 | LPM A,[B] | Word program/ROM data load |
| 08–0B | ADD, SUB, MUL, DIV A,B | Integer arithmetic; M=0 unsigned MUL/DIV; M=1 signed MUL/DIV; not used for ADD/SUB |
| 0C | MOD A,B | Remainder; M=0 unsigned, M=1 signed |
| 0D–0F | NEG, INC, DEC A | Unary arithmetic |
| 10–13 | AND, OR, XOR A,B; NOT A | Bitwise operations |
| 14–16 | SHL, SHR, SAR A,B | Shift count B low nibble; SAR arithmetic |
| 17–18 | CMP, TEST A,B | Set flags without writing result; SUB/AND respectively |
| 19–21 | JMP, JZ, JNZ, JC, JNC, JL, JG, JLE, JGE | Relative branches |
| 22 | CALL rel16 | Save return PC, branch |
| 23 | RET | Restore return PC |
| 24–25 | JMPR [B], CALLR [B] | Indirect absolute control transfer |
| 26–27 | PUSH A, POP A | Stack word operations |
| 28 | INT imm8 | Software trap vector in extension word, range 0–239 |
| 29 | IRET | Restore status and PC |
| 2A–2C | DI, EI, HALT | Interrupt disable/enable; halt until core control/reset |
| 2D | WAIT imm16 | Wait on event mask (extension) |
| 2E | COREID A | Write 0 or 1 |
| 2F | XCHG A,[B] | Atomic register-memory word swap |
| 30 | CAS A,[B],Rn | Atomic compare/exchange, extension low nibble contains replacement register; high bits zero |
| 31 | SIGNAL B,eventmask | Destination core ID in B, mask in extension |
| 32–33 | SEND A, RECV A | Blocking pipe write/read |
| 34–35 | TRYSEND A, TRYRECV A | Nonblocking pipe write/read |
| 36 | PIPESTAT A | Incoming count in bits 5:0, outgoing count bits 13:8 |
| 37 | LPMB A,[B] | Zero-extended program/ROM byte load |
| 38–3F | Reserved | Illegal instruction until specified |

Opcode table rows using ranges enumerate opcodes in listed order. Arithmetic ADD/SUB/CMP/NEG/INC/DEC update Z,N,C,V; logical and TEST update Z,N and clear C,V; shifts update Z,N and C=last shifted bit, clear V (zero count preserves flags); MUL/DIV/MOD update Z,N, clear V/C except overflow on MUL (V for signed or C for unsigned overflow; result low word). Signed overflow in DIV of -32768/-1 returns wrapped -32768 and sets V. MOV, loads, stores and stack ops preserve flags. For CAS: compare memory against expected in A, on equality atomically store Rn, set Z; on failure leave memory unchanged, clear Z; both cases return prior memory value in A. XCHG/CAS take a single exclusive DRAM transaction sequence; only DRAM controller locked during operation, all other devices continue.

Recommended ABI: R0–R3 arguments/return and caller-saved; R4–R12 callee-saved; R13 frame pointer; R14:R15 SP. Exact calling convention can be frozen with toolchain version.

### Interrupts, events, reset and core control

Use 16-bit per-core latched event masks. Provisional event allocation: bit 0 incoming pipe nonempty, 1 outgoing pipe space, 2 software signal, 3–6 DMA channels 0–3 complete/error, 7 VBLANK, 8 timer, 9 disk, 10 input, 11 expansion, 12 Prism, 13 Clover, 14 fault, 15 peer pipe reset. Pipe conditions are level-sensitive; edge completion and software events latch until explicitly acknowledged. Stable interrupt priority by ascending bit index; pending enabled interrupts are taken at instruction boundaries, with IE cleared on entry. Fault traps are synchronous and do not require IE. Interrupt vector table at ROM F00100 consists of 4-byte little-endian absolute handler addresses (upper byte zero), with 16 hardware vectors followed by 240 software vectors (INT n maps to entry 16+n, n=0–239); reserve F00100–F004FF for these 256 entries.

WAIT completes immediately if a matching event is pending; otherwise the core stalls until a match. It does not clear pending events. Enabled interrupts can preempt WAIT and blocked pipe instructions; IRET resumes the interrupted instruction if it did not complete. An event acknowledgement only clears edge events, not current level conditions.

System MMIO (offsets relative to F20000): 00 identification; 02 revision; 04 PRAM lock state; 06 loader protection command (ROM-only); 10/12 Core 1 boot PC low/high; 14/16 Core 1 SP low/high; 18 Core 1 control (start/halt/reset); 1A status; 20–2E per-core pending/mask/ack; 30–3F programmable timers. Exact reserved fields are generated from the register registry. Reset clears pending state/FIFOs, disables DMA and peripherals, resets video/audio; firmware initializes RAM as appropriate. Core reset clears its pipes in both directions (documented data loss) and wakes affected stalled waiters with a reset event/fault rather than silently swallowing traffic.

## 7. Inter-core pipes and memory synchronization

Two independent unidirectional hardware FIFOs, each 32 16-bit words (64 bytes). No addressing required: SEND always uses the calling core's outgoing FIFO; RECV uses incoming FIFO. FIFO order is strict, one word atomic. Full/empty transfers stall only that core; TRY operations set C on success, clear C on failure; failed TRYRECV leaves destination untouched. No timeout implied. Programs must avoid cyclic blocking sends; expose occupancy and wait events. Message framing is a software convention.

CPU RAM stores commit before retirement, and there are no write buffers in initial hardware. SEND/successful TRYSEND/SIGNAL have release semantics; RECV/successful TRYRECV/WAIT on the corresponding event have acquire semantics. Thus earlier CPU stores are visible to a recipient before it advances past synchronization. This is not a barrier for unrelated DMA: explicitly wait for DMA completion before publishing a pointer to transferred content. DMA and CPU buffer ownership remain software responsibilities.

Example (symbolic assembly; actual address pair preparation omitted for brevity):

```asm
; Core 0, R4:R5 points to shared DRAM object
ST      R0, [R4]
LDI     R6, 1
SEND    R6        ; command ID
SEND    R4        ; pointer low
SEND    R5        ; pointer high

; Core 1
RECV    R0
RECV    R4
RECV    R5
LD      R1, [R4]  ; guaranteed to observe preceding committed store
```

If future hardware implements a store buffer, it must drain prior writes before message publication; do not change this software contract.

## 8. DMA and device I/O

Four independent channels share controllers via round-robin, bounded transactions. A channel snapshots its descriptor at START; modifying configuration while BUSY cannot mutate the active descriptor. Source and destination may be memory regions, disk FIFO or explicitly authorized FuryLink/Prism/Clover data ports. No arbitrary I/O register writes via DMA. PRAM writes require ROM loader unlock; ROM is never writable.

Provisional per-channel MMIO: base F20100 + channel × 0x20. Offsets 00/02 SRC low/high, 04/06 DST low/high, 08/0A LENGTH bytes (32-bit), 0C CONTROL, 0E STATUS, 10/12 REMAINING, 14 ERROR. CONTROL: bit 0 START, 1 ABORT, 2 word transfers (otherwise byte), 3 source fixed, 4 source decrement, 5 destination fixed, 6 destination decrement, 7 interrupt enable, bits 12:15 activity icon. Fixed and decrement are mutually exclusive. Zero length completes immediately; illegal ranges/alignment produce error before transfer where knowable.

Each channel has a small internal FIFO (proposed 16 bytes). It acquires source and destination independently, never holds one bus while waiting for another. Request at most a bounded word or short burst (proposed max 4 words) before arbitration. Controllers service independently; disk/FuryLink readiness gates requests. Completion sets DONE and event/optional IRQ only after final destination write commits. Abort drains/finishes any already-granted bus transaction, discards remaining buffered data, marks partial completion and stops. Completion/error state is sticky until acknowledged; remaining counts committed destination bytes, not read-ahead source bytes.

Support asynchronous disk-to-VRAM/ARAM/DRAM and loader disk-to-PRAM without intermediate DRAM copies. CPU may continue running through unrelated transfers. Rendering/sample playback can observe partially updated buffers if the programmer writes live assets; double-buffering and completion events are the intended solution.

## 9. Prism graphics processor

The [implemented register and command map](Reference.md) and [decision 033](Decisions.md#033--prism-scanout-layers-and-drawing-extensions) resolve the proposals below. See the [verification matrix](PrismTesting.md) for native examples.

Prism is an independent 2D graphics processor with fixed-function accelerated operations. It is not a general-purpose programmable modern GPU.

### Display modes

All modes refresh at 60 Hz. Low-resolution modes scale 2× to the 640×400 physical output; the overlay unit always uses 640×400 coordinates. RGB565 layout R bits 15:11, G 10:5, B 4:0. Palette uses 256 RGB565 entries, with 4-bit mode indices 0–15. Packed 4-bit pixels use high nibble first. Pixel data is row-major; default stride is width times bytes per pixel rounded up, configurable aligned stride if desired.

| ID | Resolution | Pixel format | Framebuffer bytes |
|---:|---|---|---:|
| 0 | 320×200 | Indexed 4-bit | 32,000 |
| 1 | 320×200 | Indexed 8-bit | 64,000 |
| 2 | 320×200 | RGB565 | 128,000 |
| 3 | 640×400 | Indexed 4-bit | 128,000 |
| 4 | 640×400 | Indexed 8-bit (primary, boot mode) | 256,000 |
| 5 | 640×400 | RGB565 | 512,000 |

VRAM is exactly 1,048,576 bytes. Two high-resolution RGB565 buffers occupy 1,024,000 bytes, leaving little asset space. Two high-resolution indexed 8-bit buffers leave 536,576 bytes for sprites, tilemaps, graphics commands and other assets. Applications decide VRAM layout.

### Display composition and timing

Order back-to-front: framebuffer, enabled tilemaps and sprites according to priority, then System Overlay Unit. Two tilemap layers and sprites may interleave by numeric priority; equal-priority tilemaps render in layer order, sprites in ascending index order with higher indices on top. Transparent indices do not draw. Default palette entry 0 is transparent for indexed sprites and tilemaps (configurable). RGB565 color-key transparency is optional.

Display controller reserves scanout slots before rendering. For v0.1 model the 400 visible lines across the exact 400,000-tick frame with a configurable blank interval or a simple documented 1,000-tick virtual line; define a VBLANK boundary at frame rollover and optional programmable scanline event. This is a synthetic timing model; no analog raster standard is required. Use a coherent per-line snapshot, not an unconstrained whole-frame instant read. Scanout reads and drawing are scheduled deterministically; display repeats previous line/frame on invalid configuration and reports a fault rather than host memory access. Page flips latch at VBLANK. Palette changes can be scheduled at scanline boundaries for demo effects.

### Fixed-function features

- 64 hardware sprites, independent position, 8×8 to 64×64 size (power-of-two dimensions), source location, palette/key, priority, horizontal/vertical flip, affine enable. Optional per-sprite matrix. Sprites need not consume framebuffer memory while displayed, but fetch their asset pixels from VRAM and consume bandwidth.
- Two tilemaps, 8×8 or 16×16 tiles, independent X/Y scrolling, priorities, optional wrapping. Proposed entries: 16-bit tile index and 16-bit flags (flip, priority, palette bank for 4-bit sources); explicit dimensions/base/stride.
- Blitter commands: COPY, FILL, transparent copy, masked copy, AND, OR, XOR, COMBINE, line, filled rectangle, filled triangle, affine blit.
- Affine transforms use signed fixed-point 16.16 2×3 inverse texture matrix (six coefficients), nearest-neighbor sampling. Out-of-source pixels transparent/border; texture wrapping only if enabled. No perspective correction, general 3D accelerator or floating-point shader. A per-scanline command/transform table can approximate perspective terrain. Geometry is clipped to target dimensions; proposals: integer pixel centers, top-left triangle rule, Bresenham lines, deterministic scan order. Negative coordinates supported.
- Place command lists in VRAM, copied there by DMA if prepared in DRAM; Prism fetches its own commands without using CPU data RAM. A submit command snapshots base/count; drawing asynchronous. Split long operations into bounded progress ticks. Validate every command before accessing memory; malformed commands stop list and set error. Completion interrupt optional. Software must not modify active list storage.
- Proposed command ABI: 16-bit opcode, 16-bit total word count (including header), parameter words (32-bit values encoded low/high), END with count 2. Initial implementation can limit commands to CLEAR/FILL/COPY/COMBINE/END, then freeze per-command fields in generated SDK; retain forward-compatible length handling. Overlapping linear COPY must use an explicitly documented direction or memmove semantics; COMBINE aliasing uses defined forward scan unless specified.
- Global registers expose mode/front/back base, stride, page flip pending, palette index/data, command-list base/count/start/status, scanline compare, sprite/tilemap table bases/config, LUT address/data aperture, cursor/overlay control. Use F20400–F204FF; propose allocation 00–1F display/status, 20–3F palette and tables, 40–5F command engine, 60–7F LUT/tile/sprite controls, 80–BF overlays, C0–FF reserved. See decision 033 for final allocations.

### Dedicated programmable pixel combiner

One signature feature is a 64 KiB local SRAM, a 256×256 table of 8-bit results. For each eligible source/destination pixel in COMBINE mode:

```c
uint8_t output = LUT[(uint16_t(source_index) << 8) | destination_index];
```

This works on indexed 8-bit source and destination values. It is not RGB blending; guest code constructs LUT mapping arbitrary pairs to an output palette index. Use for color-key-aware blend approximations, shadows, fog, additive light, masks, saturation, palette remapping, fire/cellular automata and other byte-array transformations.

The lookup is a native single pipelined operation in its dedicated memory, not an additional VRAM fetch. The logical pipeline fetches inputs, captures both, looks up result, writes output as one indivisible destination update relative to competing accesses. Serialize conflicting operations on the same pixel; other independent accesses continue. Source/destination reads and output writes still consume VRAM bandwidth. LUT updates must be coordinated with active commands; proposed rules: lock LUT for a combined command, reject attempted modification while active and report busy, or defer DMA via backpressure. Prefer dedicated hardware SRAM logically; physical external implementation is irrelevant to emulator.

For initial unit tests, fill LUT with destination identity, source identity, saturating sum and an arbitrary non-linear table; verify all 65,536 combinations. No host shader shortcuts that change guest-visible results or timing.

### System Overlay Unit

Always composed after application pixels, with dedicated storage and no consumption of game sprite slots.

**Hardware cursor:** input controller feeds relative mouse displacement directly to cursor registers (clamp physical 640×400), independent of CPU. Modes disabled, automatic, manual. 16×16 packed 4-bit image (128 bytes dedicated RAM), transparent index 0, 16-entry palette (proposed independent RGB565 entries or default fixed palette), programmable hotspot, ROM-resident default arrow. Manual position can be driven by gamepad/CPU as reticle. CPU still reads position, motion and buttons. Cursor remains visible and moving while cores stall. Low-res guests can convert output coordinates by dividing by two.

**Activity indicators:** disk and DMA commands contain a 4-bit indicator selection. 0 means off; 1 is default for FuryOS DISKLOAD. Fixed 16×16 four-frame animations in system/overlay ROM, proposed 8 animation frames/s, dedicated output compositor independent of VRAM. Indicators are driven from hardware BUSY, end on completion/error/abort, optionally latch distinct error status. Allocate visible slots deterministically by device/channel number, up to four displayed simultaneously; bottom right default, configurable origin. Manual ROM boot token spans entire multi-segment loading sequence. Cursor drawn above indicators. Optional minimum visibility/debounce can be specified in future; initial model immediately displays BUSY and removes when complete. Custom icon storage 512 bytes (4 frames), palette as overlay-local colors.

| Value | Indicator |
|---:|---|
| 0 | Disabled |
| 1 | Rotating disk |
| 2 | Musical note |
| 3 | Speaker/waveform |
| 4 | Animated picture |
| 5 | Film strip |
| 6 | Memory chip |
| 7 | Transmitting arrow |
| 8 | Receiving arrow |
| 9 | Network |
| A | Printer |
| B | Camera |
| C | Hourglass |
| D | Saving |
| E | Reserved |
| F | Custom |

Thirteen standard animations consume 6.5 KiB of packed graphics. They can be stored in the 32 KiB system ROM with overlay logic exclusively reading that resource; do not allocate from VRAM. If firmware code and static resources cannot fit within ROM, optimize assets/firmware rather than silently enlarge the ROM. Initialize display before boot load so the indicator shows even with all VRAM being replaced.

## 10. Clover audio processor

The [Clover implementation notes](Clover.md) define the implemented MMIO extension, fixed-point output filter, sequencer opcodes, program bank and ARAM timing for this section. See decisions 027–030 for software compatibility.

Clover is a distinctive four-voice hybrid synthesizer/sampler rather than an eight-channel sound card. All voices have identical downstream processing. Each chooses two synthesizer oscillators OR one PCM source, not both. Audio samples, music sequences and effect buffers reside in ARAM.

```text
Synth mode: Osc A + Osc B -> mixer / ring mod / sync
PCM mode:  8-bit signed sample source -> interpolation
                     |
          resonant multimode filter
                     |
          ADSR amp -> drive / crusher
                     |
           selectable effect slot
                     |
             variable stereo pan
                     |
              four-voice mixer
                     |
           master gain -> 12-bit stereo DAC
```

| Feature | Contract |
|---|---|
| Voice count | 4 total, eight oscillators maximum |
| Waveforms | Sine, triangle, saw, variable pulse, noise |
| Oscillator control | Independent tuning, waveform, amplitude/oscillator mix, pulse width |
| Oscillator combination | Ordinary mix, ring modulation (multiply raw oscillator values), hard sync |
| PCM | Signed 8-bit mono data in ARAM, variable pitch up to native 22.05 kHz or resampled rate, loop start/end, optional linear interpolation, end event |
| Filter | Resonant low-pass, band-pass, high-pass; selectable 12 or 24 dB/octave |
| Envelopes | Amplitude and filter ADSR |
| LFO | Pitch, pulse width, cutoff or amplitude modulation |
| Drive | Soft saturation or hard clipping, digital emulation of analog-style distortion |
| Crusher | Programmable bit depth and sample-and-hold interval |
| Effects | One selectable per-voice slot: bypass, delay, reverb, chorus, phaser |
| Pan | 8-bit variable left/right, center near 128; proposed linear pan |
| Signal rate | Entire guest pipeline 22,050 Hz; 12-bit signal stage outputs |
| Output | Signed 12-bit stereo DAC, selectable post-DAC low-pass filter |
| Timing | Autonomous playback, sample and sequence completion events |

Use explicitly defined fixed-point arithmetic; initial proposal: signed Q1.11 stage signals (-2048..2047), 32-bit phase accumulators and wider (32/64-bit) multiply/accumulate and filter state; saturate at documented boundaries (no implementation-dependent signed overflow). Quantize at each defined stage, preserve additional internal filter precision to avoid unstable resonance. Avoid host floating-point behavior in canonical core or use a precomputed deterministic coefficient table. Define stability limits, waveform tables (sine), envelope steps, phase reset and deterministic noise PRNG (proposed xorshift32 with nonzero saved seed). No mandatory oversampling: characteristic aliasing at 22.05 kHz is acceptable.

Accumulate the four panned voices separately for left and right. Multiply each sum by MASTER, divide by 510 with truncation toward zero, then saturate to −2048…2047. Feed those signed 12-bit codes directly to the stereo DAC without output dither. Advance the shared noise generator twice per channel per frame, including silence, to preserve existing noise waveforms. The discarded draws never enter the audio signal.

The stereo line filter follows the DAC and defaults to 8 kHz. OUTPUT_MODE selects bypass or a 6, 7, 8 or 9 kHz cutoff. Bypass maps each DAC code to a signed 16-bit line sample by multiplying by 16. Filtered output retains fractional DAC steps in the low four bits. The Mac may resample the line signal for the playback device. Emulator captures use signed 16-bit little-endian stereo PCM at 22,050 Hz. Guest PCM assets remain signed 8-bit mono.

Effects are intentionally constrained. Per-voice delay: time, feedback, wet mix; reverb: size, decay, damping, mix via short comb/all-pass network; chorus: modulated short delay (rate, depth, mix); phaser: cascaded all-pass stages (rate, depth, feedback, mix). Delay/chorus/reverb use allocated ARAM workspace, phaser uses small local state. Suggested default memory partition: 96 KiB sample/sequence data + 32 KiB effects workspace, configurable as non-overlapping ranges by software. A 16-bit mono delay line costs 44,100 bytes/s, so 32 KiB affords ~743 ms aggregate storage. Fixed 12-bit signal values may be stored as aligned 16-bit words. Validate lengths and pointers; no out-of-bounds reads or writes. Audio controller schedules sample/effect memory accesses first; DMA gets remaining slots so PCM never stalls; if invalid sample data, silence voice and report status.

**Sequencer:** Clover autonomously consumes timed native events from ARAM or a hardware-facing event FIFO. Instrument bank up to 128 programmable presets. Support tempo, note on/off, pitch/control, program change, loop and end. Define a deterministic voice allocation convention (initial proposal: idle voice first, then oldest note; native direct register mode disables automatic allocation for reserved voices). Main CPU need not schedule notes once playback starts.

Proposed native sequence record: 32-bit little-endian delta in Clover sample ticks, 1-byte opcode, channel/voice byte, 16-bit argument, optional extension records length-defined by opcode. Standard MIDI files may be supported by Clover firmware or FurySDK host conversion to native events; no full MIDI parser is required in phase 1. Keep user-facing MIDI playback capability without claiming all MIDI controllers are supported before implementation.

Global/voice MMIO at F20500. Proposed global 00–3F includes master volume, routing, status/IRQ, sequence address/start, tempo and sample clock. Per-voice blocks at 40+voice×0x30 (48 bytes per voice) provide mode/oscillator controls, frequency/pitch, PCM start/end/loop pointers and staged envelope/filter/effect registers. Use indexed parameter aperture if 48 bytes insufficient for all envelopes/effects; define exact address and update semantics in generated registry before driver implementation. Note-on, note-off and phase reset explicit commands; parameter writes latch at next sample boundary. Mixer always advances regardless of host audio callback; frontend drains ring buffer, host pacing affects wall time only.

## 11. FuryDisk 32 storage

A proprietary fictional read/write removable disk, deliberately larger than a conventional floppy but limited enough that asset streaming matters.

| Property | Value |
|---|---|
| Capacity | 32 MiB (33,554,432 bytes) |
| Sector size | 512 bytes |
| Sector count | 65,536; unsigned 16-bit LBA |
| Raw full image | .f32 file, exactly 32 MiB |
| Sustained rate | Proposed 512 KiB/s (1,024 sectors/s) |
| Access latency | Proposed deterministic 30 ms per non-contiguous request/seek |
| Media changes | Insert/eject events, write-protect, optional host copy-on-write overlay |
| Target memory | DRAM, VRAM, ARAM; PRAM only through authorized ROM loader; LUT when authorized by Prism |
| Operations | Sector read, write, abort, status |

A full main-RAM load has a minimum raw transfer time of 3.25 s (1,664 KiB / 512 KiB/s), plus seeks/filesystem/initialization; user-visible indicator required. Transfer pacing uses virtual ticks via rational accumulator. Disk FIFOs absorb bounded blocks; do not teleport data from host file into destination RAM or hold the bus for a seek. Ejection during operation reports media error and partial transfer; writes complete only once virtual sector transfer/host overlay commit succeeds. Flush/eject semantics protect saves; don't claim host durability until appropriate file flush succeeds.

Disk controller offset proposal at F20200: 00 drive/status ID, 02 LBA, 04/06 sector count (32-bit to represent 65,536), 08/0A destination low/high, 0C command (read/write/start/abort, high nibble indicator), 0E status, 10 data FIFO, 12 error, 14 DMA channel selection. Direct disk read/write is a convenience operation atomically configuring/reserving one of the four channels; reject busy/unavailable channel or invalid range. Underlying hardware also exposes FIFO readiness for explicit DMA. Completion occurs only after RAM writes or disk write commitment, as appropriate.

### Native filesystem (FuryFS, proposed)

Target a simple FAT-inspired hierarchical volume that is NOT required to be FAT compatible. 512-byte sectors, case-insensitive short names (optional long name expansion later), directories, byte file lengths, timestamps, hidden/read-only flags, boot file, allocation table and free-space tracking. Prefer contiguous allocation but support chains. One disk contains game code, assets, saved games and settings; writable save area can be under SAVES/. Copy-on-write host overlay optional, not guest-visible.

A concrete starter format to freeze when implementing storage tools:
- sector 0 superblock: magic FURYFS1 plus NUL, format version, sector size, total sectors (u32), allocation-table start/length, root-directory start cluster, data-region start, volume label, flags; all multibyte LE.
- use 4-sector/2 KiB clusters, 16-bit FAT entries with 0=free, FFFF=end, FFFE=bad/reserved, valid cluster numbers start at 2; mapping to data-sector offsets checked. One FAT plus optional mirror version after MVP.
- proposed directory record 32 bytes: 12-byte NUL-padded uppercase name (including extension, ASCII), flags byte, reserved byte, first cluster u16, length u32, timestamp u32 (seconds since 1992-01-01), 8 reserved bytes. Empty record if first byte 0; directory flag distinguishes files, root always directory. Directory chains grow by allocating clusters.
- SDK disk utility should generate image, list, add/extract/delete and check corruption. Freeze exact superblock offsets, reserved fields, FAT bounds, directory parent rules and timestamp semantics in a separate generated format reference before relying on image persistence. Validate cycles, truncations and out-of-range cluster links.
- Root BOOT.EXE is default boot target. Non-bootable/missing/invalid image returns to FuryOS prompt with clear error. If initial implementation uses simpler read-only contiguous images, treat it as explicitly temporary; implement writable FuryFS before savegame acceptance testing.

### Segmented executable file (.EXE)

A native executable is a load image for the entire machine, not just CPU instructions. Proposed v1 file layout (all LE):
- 32-byte header: bytes 0–3 magic FM16; 4–5 version=1; 6–7 header size=32; 8–11 Core 0 entry (24-bit in u32); 12–15 initial Core 0 SP; 16–17 segment count; 18–19 flags (initially zero); 20–23 segment table offset; 24–27 image size; 28–31 reserved zero.
- Each segment record is 24 bytes: byte 0 target type (0 PRAM, 1 DRAM, 2 VRAM, 3 ARAM, 4 LUT); byte 1 flags bit0 ZERO_FILL (others zero), byte 2–3 reserved; 4–7 region-relative offset; 8–11 source file offset; 12–15 stored length; 16–19 memory length; 20–23 reserved. Canonical v1 uses types 0–4 only and zero-fill flag; for zero fill stored length=0, otherwise stored length=memory length. No compression v1. Optional future segment types palette/instrument tables through authorized data aperture.
- Validate entire header and table before committing; no integer overflow, segment overlap, region overflow, invalid entry/stack, source outside file or descriptor overlap. Entrypoint must be aligned and lie in loaded PRAM. Stack points into valid DRAM (one-past-end permitted initially), aligned. Payload may load at unaligned byte offsets, with word accesses checked at execution. Non-zero segment file data never overlaps header/table. Reject unknown flags/types/version.
- ROM loader halts Core 1 and application execution; quiesces devices, initializes safe display; enables boot overlay, validates image, unlocks PRAM, schedules disk read/DMA directly for segments (use small ROM-service scratch for metadata and partial-sector edge handling, not a 256 KiB intermediate payload). Zero-fill via DMA or bounded initialization. Protect metadata scratch from overwritten DRAM by using reserved loader state or a validated final segment order. On success re-lock PRAM, stop indicator, initialize CPU stack/registers, start Core 0 application. Core 1 remains halted. On error re-lock memory, stop partial application, restore ROM console and report error. Reset aborts active load cleanly.
- For non-sector-aligned segments, controller/ROM driver handles head/tail through a small sector FIFO; DMA copies only requested payload bytes to final destination. No speculative overrun of region bounds.
- Asynchronous ROM READ_FILE supports file offset/length and destination memory region/address; used for streaming levels, PCM, sprites during gameplay. PRAM forbidden while apps execute. In-flight operations retain file identity and fail on media change.

## 12. Built-in input, timers and FuryLink expansion

### Input

Two digital joystick ports: directional up/down/left/right bits (diagonals by combining directions), four fire/action buttons, neutral state. Keyboard: keydown/up events and current key-state table; native scancodes independent of host OS, deterministic key repeat timer; text input can be a firmware translation. Mouse: relative dx/dy, three buttons, accumulated/clamped output position, button/motion interrupts. Guest can poll status or dequeue events; acknowledge clears event latch only when queue condition allows. Use fixed-length queues with defined overflow status; never overwrite unread data silently. Host input delivered at master-tick boundaries. No exposing host-specific pointer addresses.

System timer events are virtual and independent of wall clock. At least two programmable timers, one-shot or periodic; optional RTC reads host time once per boot or via recorded external events, never uncontrolled wall time in deterministic mode.

### FuryLink expansion

Four shared general-purpose ports, each 256-byte MMIO window at F10000 + slot×0x100. 16-bit 4 MHz shared bus, theoretical 8 MB/s. Hot-pluggable, enumerated device identity, revision, capabilities, IRQ and optional DMA. Dedicated input/display ports remain separate.

Standard offsets per device: 00 DEVICE_ID (FFFF absent), 02 MANUFACTURER_ID, 04 VERSION, 06 CAPABILITIES, 08 STATUS, 0A CONTROL, 0C COMMAND, 0E DATA_IN, 10 DATA_OUT, 12 BUFFER_SIZE, 14 IRQ_STATUS, 16 IRQ_MASK, 18 DMA_CONTROL; 1A–1F reserved, 20–FF device-specific. PIO and DMA accept transfers only when ready; maintain bounded FIFO and backpressure. DMA uses designated data endpoints, never arbitrary register writes/bus mastering. Unplug cancels pending requests, raises removal event and marks DMA error.

Optional peripheral profiles (not required for baseline release):

| Device | Proposed guest-facing behavior |
|---|---|
| [Mono Sampler](audio/CloverSampler.md) | Device 2, signed 8-bit mono input at 22,050 Hz, 256-word receive FIFO, live peak meter, programmed I/O or fixed-source DMA. See decisions 031–032. |
| Serial/modem | Configurable baud/parity/stop bits, RX/TX FIFOs/interrupts, classic AT-like command interface, emulated dialing/rate limits; host socket bridge opt-in |
| Network adapter | 10 Mbps virtual Ethernet, 48-bit MAC, 2 KiB TX/RX buffers, packet DMA and receive/send/error events; initial virtual LAN, TCP/IP guest software |
| Printer | ASCII/text and 1-bit raster modes, busy/paper state, host export PDF/image |
| Scanner | Max 640×800, 8-bit gray or RGB565, line-oriented buffered DMA; host image file input |
| Camera | 160×100 10 fps, 8-bit gray or RGB565, buffer capture to DRAM/VRAM (160–320 KB/s); optional 320×200 reduced-rate mode |

Emulator interface includes read/write registers, tick/reset, IRQ, DMA read/write readiness, snapshot/restore, attach/detach. External input events are queued and stamped on the virtual clock; permit record/replay. Never allow a guest to access arbitrary host files, camera, real print devices or network without explicit host configuration/permission. Default offline, virtual resources only. Host adapters need not be deterministic live; canonical replay uses recorded events. Guest receives errors rather than host exceptions.

## 13. FuryOS and the boot experience

**Program completion.** Core 0 applications use INT 1 to return to READY without cold startup. HALT retains the behavior defined by the ISA. RUN with no argument reloads the last successful launch on the same disk insertion. RUN filename launches the specified file. See the [current monitor and ROM ABI](FuryOS.md) and [decisions 034–036](Decisions.md#034--returning-to-furyos-and-native-file-calls) for supported layouts, resource reservations and command syntax.

32 KiB ROM contains monitor, interrupt vectors, drivers, executable loader, basic filesystem services, text rendering/bitmap font, system graphics and startup Clover patch/sequence. No background scheduler or resident multitasking OS; a running application owns the machine. Firmware services are callable through fixed ABI software interrupts or ROM entrypoints. Prefer native Gemini-16 assembly for ROM; early test harness may bootstrap via host helpers only if clearly marked, with production boot eventually running native instructions.

Cold boot/restart: halt both cores/reset, Core 0 enters ROM; initialize Prism in 640×400 8-bit mode, default palette/text font/cursor/overlay, verify/report memory, start Clover chime, enumerate FuryLink, detect disk. Boot override key bypasses auto-load and optionally sound (proposed Shift=monitor, mute key configurable). If valid bootable disk present invoke loader; otherwise show READY prompt. Inserting a disk at prompt does not auto-execute; DISKLOAD invokes same boot loader. Reset without media returns to prompt. Detect incomplete disk/loader errors and keep console usable.

Boot display should feel authentic to 1992: deep blue-black background, warm gray monospace text, pixelated FM-16 wordmark, 32-pixel horizontal dithered rainbow bar at very top (ordered Bayer 4×4 matrix using neighboring RGB565 palette entries, visibly pixelated); do not use a modern smooth gradient. Default 8×8 bitmap glyphs (80×50 character grid) or deliberate 8×16 readable mode. ROM-resident glyphs; normal console renders to framebuffer via Prism. Sample content:

```text
[full-width ordered-dithered spectrum bar]

FM-16
FURIO SYSTEMS
Copyright (C) 1992 Furio Systems

GEMINI-16      2 x 12 MHz
PRISM          GRAPHICS PROCESSOR
CLOVER         DIGITAL SOUND PROCESSOR

PROGRAM RAM     256 KiB .... OK
DATA RAM        256 KiB .... OK
VIDEO RAM      1024 KiB .... OK
AUDIO RAM       128 KiB .... OK

FURYLINK        NO DEVICES
FuryOS 1.0

NO DISK DETECTED.
READY.
> _
```

For boot loading keep a hardware spinning disk icon active while PRAM/DRAM/VRAM/ARAM fill; since the image may replace display buffers, ensure the overlay remains legible regardless of framebuffer color (outline/backplate). User feels machine remains alive even if both application cores are idle.

**Startup chime:** play live on Clover, no prerecorded audio. Two soft four-note chords Cmaj7 → G6. Voice pitches C3→G3, G3→D4, B3→B3, E4→E4 (common notes may sustain). Mix triangle/sine 70/30, mild resonant low-pass, attack ~12 ms, decay ~150 ms, sustain 65%, release ~300 ms, subtle chorus or short reverb, voices spread across stereo field. Proposed start first chord at boot 0.4 s, second 0.8 s, tail to about 1.2–1.4 s. Store native event sequence and patch constants in ROM, play independently through loader. Begin display immediately, don't require all boot actions to wait for the sound. To keep app audio from cutting the chime abruptly, ROM can finish phrase before handoff if there is no load delay. Tune actual patch by listening; require exact generated event timing and sample count in tests.

Commands: DIR, CD, COPY, DEL, REN, MD, TYPE, FORMAT, DISKINFO, MEM, HELP, RESET, DISKLOAD, RUN filename. FORMAT/DEL have clear native confirmation or documented explicit force. Provide native console I/O, file open/read/write/seek/close, file metadata, async file-to-memory loads, storage status, device enumeration, timer/memory copy, basic graphics/audio init through ROM ABI. Define calling conventions, register preservation, error codes and async handles before publishing FuryOS 1.0. Optional BASIC interpreter is post-baseline, not part of required 32 KiB ROM unless space permits.

## 14. Emulator architecture and development tools

Recommended implementation: modern C++ (C++20 or newer) with CMake and SDL3 frontend. This is a recommendation, not a hardware requirement. A C# or Rust implementation is equally possible if the same guest-visible semantics, timing and determinism are preserved. Keep dependencies minimal; the core must be usable headless without GPU/audio/windowing APIs.

```text
fm16/
  docs/                 this spec, architecture decisions, generated ABI docs
  spec/                 versioned ISA/MMIO/format definitions
  core/
    machine             master clock, reset, save state, event scheduler
    gemini              register state, decoder, execution, pipes, IRQ
    bus                 typed address spaces, arbitration, ROM protection
    dma                 four channels, request queues, transfer FIFO
    prism               timing, blitter, tilemap, sprites, LUT, overlays
    clover              integer synthesis, PCM, effects, music sequencer
    disk                sector device and image backing
    input               native device state and event queues
    furylink            expansion bus + optional peripherals
  frontend/             SDL display/audio/input, disk mounts, settings
  firmware/             native FuryOS sources, ROM resources, build
  sdk/                  FuryASM, disassembler, linker, asset conversion
  tools/                disk/executable builder, debugger, trace, replay
  demos/                native guest programs; no host-side gameplay logic
  tests/                unit, integration, reference outputs, cycle traces
```

Use one scheduler on one host thread for canonical machine simulation. The cores are not separate host threads. Host UI/audio/input adapters can be asynchronous but enqueue events; guest device completion and cycles arise from model, never host callback timing. SDL uploads final framebuffer (integer scaling option, nearest-neighbor) and consumes cooked stereo DAC samples via a host resampler. Optional CRT appearance is output-only, not guest-visible changes. Debug fast-forward and instant-disk modes must be explicitly noncanonical; default follows timing model.

### Debugger

- Inspect both cores' PC, registers, flags, stack, IRQs, disassembly and wait reasons.
- Pause, resume, run N ticks, step selected core instruction while advancing whole machine, conditional breakpoints/watchpoints.
- Inspect separate address domains, Prism framebuffer/palette/sprites/LUT, Clover voice parameters/waveform, disk/DMA state, pipe FIFO contents and bus grants.
- Expose read-only debugger memory inspection with no I/O side effects; explicit debugger mutations logged and flagged as noncanonical.
- Deterministic save states include all memory and ROM identity, CPU microstate, queued bus requests, FIFOs, DMA progress, peripheral state, timers/phase, render/audio internal state, noise PRNG, mounted disk image identity and overlay, queued external events. Include format version; reject incompatible snapshot/mismatched ROM.
- Headless traces include tick, core ID, opcode, bus transactions, IRQ events and DMA commits; compare checksums for reproducibility. Host wall time never drives guest clocks.

### Toolchain

FuryASM with labels, sections PRAM/DRAM/VRAM/ARAM/LUT, constants, byte/word/string directives, expressions, includes, branch relocation and range/alignment diagnostics. Generate opcode tests from canonical ISA table. A linker/packages tool writes segmented executable and symbol/debug map; native executable does not need a host loader stub. SDK assets: PNG → indexed/RGB565/tile/sprite raw formats; palette creation, ordered dithering, WAV → signed 8-bit PCM 22.05 kHz, MIDI → native Clover events; disk image builder; optional LUT generator with nearest-palette blending. Build ROM from native assembly. Consider higher-level language/C compiler, CloverTracker, sprite/tile editor and BASIC as later work. Do not build a compiler before assembly and ROM are stable.

## 15. Staged implementation plan

**Phase 0 — Freeze contract.** Create repository and spec files. Copy this document into docs/; resolve every open numeric/register detail needed for phase 1. Generate encoder/decoder/MMIO definitions and docs from one registry. Write ADRs for deviations, not silent changes. Establish headless build/tests. Maintain compatibility version. Do not implement full application features in host frontend.

**Phase 1 — Machine and CPU.** Master clock, ROM/PRAM/DRAM, instruction fetch, traps, ALU, branches, stack, assembler and headless test runner. Single-core test programs first. Then second core, fixed program slots, strong stores, pipes, atomics, IRQ/event wait, DMA and bus arbitration. Program first demo in native assembly. No graphics required for CPU tests.

**Phase 2 — Prism baseline.** Indexed framebuffers, palette, scanout, page flip, simple blitter, hardware cursor and overlay. SDL window, keyboard/joystick/mouse. Native demo moves sprite/rectangle using joystick; code runs only in guest. Then sprite/tilemap, clipping, affine and combiner; all operations charged to timing model.

**Phase 3 — Disk and FuryOS.** Raw disk image + seek/transfer pacing, disk DMA to all proper memory destinations, FuryFS and builder, executable validation and segmented loading. ROM prompt then boot load from disk; implement DISKLOAD, directory commands and native file API. Verify write/save persistence and boot indicator during full VRAM replacement. ROM launch must not rely on host blindly copying memory to start application. An explicit developer-only test loader is acceptable.

**Phase 4 — Clover.** PCM, deterministic dual oscillators, envelopes/filter, panning/mixer/quantization. Sequence playback, drive/bitcrush, effects with workspace. Startup chime and completed boot appearance. Host resampling and audio output. Test three example music/sound patches: detuned bass, ring modulated sound, PCM sample.

**Phase 5 — Mature graphics and integration.** Full accelerated primitive and command support, asynchronous streaming, dual-core game demos, sprite/tile/wave conversion tools. Debugger, tracing/save state and deterministic replay. Complete FuryOS commands and packaging, verify all baseline requirements.

**Phase 6 — Optional expansion.** FuryLink device base, enumerate/hot-plug/no-device behavior, mock loopback peripheral, then serial/modem; add printer/NIC/scanner/camera only as desired. Development tools (tracker, editors, higher-level toolchain) after hardware/OS baseline. No internet/device access by default.


## 16. Acceptance tests

Implement tests as guest assembly where possible and run them headless; supplement with unit tests for controllers, pixel/audio math and malformed inputs. At minimum:

### CPU, memory and interprocessor communication
- Arithmetic edge cases: wrap, zero, sign, carry/borrow, signed overflow, shifts, divide-by-zero and illegal encodings.
- CALL/RET and nested interrupt/IRET preserve exact PC, flags and stack; software trap and hardware IRQ priority; faults do not corrupt state.
- Core 0 starts in ROM, Core 1 halted; starts at requested PC/SP. Concurrent instruction fetch from distinct/same PRAM addresses conforms to reserved slots; CPU cannot modify PRAM or reach privileged storage using ST.
- Both cores execute ALU while DMA transfers; a stalled store affects only requesting core.
- FIFO empty/full blocking, 32-word occupancy, wraparound ordering, TRY failure and flags, interrupt preemption and restart, pipe reset behavior; test for missed wakeups around WAIT.
- Producer writes multiword DRAM object, SEND pointer, consumer RECV reads correct contents over thousands of iterations and varying deterministic timing; include reverse direction.
- CAS/XCHG contention: both cores increment with CAS, final value exact; normal non-atomic race permitted but individual aligned accesses indivisible.
- CPU SEND does not implicitly wait for unrelated DMA; explicit completion then SEND guarantees final data.
- Verify deterministic arbitration/fair progress among CPU and all four DMA channels, even when one destination backpressures; invalid descriptors, zero length, abort, fixed address modes and remaining count.

### Graphics
- All modes correct sizes, RGB565 and palette bits, clipping/no overrun, 320×200 scale, page flip at VBLANK, scanline event; exact 60 Hz over virtual seconds.
- Sprite priority/transparency/flip, tilemap wrapping, blit masking and overlap, affine matrix identity/rotate/scale with deterministic output, primitive clipping and triangle edges.
- Exhaustive LUT identity/nonlinear test across all 65,536 indices; programmable compositing works and charges source/destination traffic, LUT writes defined during BUSY.
- Video DMA and blits never starve scanout; verify timing differences for modes and operation types.
- Hardware cursor follows injected mouse while both cores are stalled, correct hotspot and clipping; manual mode; hidden mode.
- Indicator active while boot/DMA replaces entire VRAM, then disappears on completion; disabled flag suppresses overlay, custom icon and error/abort correct.

### Audio
- Exactly 22,050 output frames per virtual second; identical output after repeated resets with same seed.
- Four voices only, switch PCM/synth; correct waveforms, oscillator interaction, envelopes and hard sync test vectors, PCM loop and completion, interpolation, pan endpoints and center.
- Resonance stable within defined range; drive and crusher produce defined quantization; delay/reverb/chorus/phaser stay in allocated workspace; no host OOB.
- Wider mixer plus 12-bit stage quantization and a signed 12-bit stereo DAC repeatably produce golden PCM hashes. Validate startup sequence timing and voice settings, then manually listen for a pleasant two-chord chime. Host resampling must not alter canonical output count.
- Clover continues without CPU polling, including disk-to-ARAM transfer activity; DMA cannot starve sample reads.

### Storage, boot and expansion
- Sector boundaries including LBA 0 and 65535, full disk count, rate and seek timing, read/write persistence, write protection, ejection error and flush.
- Direct disk DMA to VRAM/ARAM/DRAM; disk-to-PRAM only ROM authorized; partial sectors do not overwrite neighbors.
- Validate segmented images (bad version, overlap, bounds, absent boot entry, invalid stack); zero fills; invalid boot returns to prompt and never jumps into partial executable.
- Boot without disk produces monitor; bootable disk autoload; boot override; insertion followed by DISKLOAD uses same loader; native game starts with preload assets; restart works. Verify display bar, diagnostics, startup sound and disk indicator.
- Save file survives application exit/restart/remount on writable disk or overlay; read-only disk records appropriate error.
- Expansion absent returns FFFF; enumerate mock peripheral; buffered transfer, IRQ, DMA backpressure, detach mid-transfer; recorded event replay deterministic.

### System demonstration
- A small original native program/game distributed as FuryDisk image; two levels that stream assets with direct DMA; keyboard/joystick/mouse controls; graphics and Clover music/sound; optional Core 1 performs background work through pipes; save high score to disk.
- A system diagnostic disk tests CPU, RAM, pipe, DMA, Prism, Clover and disk and reports failures in guest text.
- Compare machine-state hash at frame N across multiple runs on supported host platforms; save/restore mid-DMA or pipe wait yields same subsequent state/audio/video under replay.

## 17. Remaining decisions and compatibility policy

The following need precise machine-readable specifications before a stable third-party SDK. Do not misinterpret them as finished electrical designs.

- Freeze exact ISA encoding and trap/ABI vector mapping; choose whether to add immediate ALU addressing helpers or assembler pseudoinstructions; verify stack and extension-cycle traces.
- Complete remaining Clover/system/input MMIO allocations and fault/status semantics. Prism contracts are recorded in decisions 004, 009–010, 015, 018 and 033.
- Finalize memory controller transaction accounting (byte packing and display reservation), CPU instruction timing and exact bus arbitration among DMA channels. Do not introduce interleaving, caches, self-modifying code or globally synchronous DMA to simplify implementation.
- Finalize Clover filter coefficients, envelopes, tuning units, waveform tables, effects algorithms, event opcodes, instrument bank representation and startup patch. Musical character is a design goal; numeric choices are implementation defaults.
- Freeze FuryFS superblock/record fields, executable version, ROM system-call table, error codes and safe boot loader scratch strategy; write corruption tests. Default disk transfer/latency can be tuned before v1 compatibility freeze.
- Keep machine behavior stable across host platforms. New hardware features should have numeric version and capability discovery. Preserve core limits, user-visible behavior and timing for compatible releases. Reject unsupported files rather than guessing.
- Additional expansions, BASIC, editors, native compiler, richer music tracker and enhanced fictional machine models are optional; none are needed to declare baseline FM-16 functional.

---

*The FM-16 should be a computer with a personality: explicit collaboration between processors, a colorful and unusually creative graphics engine, a four-leaf musical soul, and tiny conveniences that make it feel alive even while its two CPUs are waiting. Build the machine, not merely the look of the machine.*
