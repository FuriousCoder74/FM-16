# FM-16 decisions · prototype 0.1

The original specification remains normative. These choices fill open fields. Unimplemented features are tracked in README. Changes to established guest behavior require a version decision first.

## 001 · Encoding and boot

The ordered Python registry generates the C++ opcode enum, format table, MMIO constants and reference. FuryASM reads that same module. Registers are R0–R15. Forms are none, reg A, rr A B, math A B (.S selects signed), imm A word, mask word, trap byte, rel absolute-label, ptr [B], mem A [B] with optional comma displacement, cas A [B] Rn and signal core mask. SIGNAL uses literal B=0/1. CAS uses M=0. The replacement extension follows immediately. Branches use signed word distances. Zero is a legal register and address.

Core 0 starts with SP 140000 and flags clear. Hardware vector 14 handles synchronous faults with the faulting PC saved. Codes 1 illegal, 2 address/access, 3 division, 4 stack. Peer reset raises event bit 15. A bad vector or unusable trap stack stops that core with the code retained. IRQ stacking saves high, low, status. POP increments SP before writing the destination register.

## 002 · System registers

MODEL=4616 hex, revision 1. PROTECT 0 unlocks, 1 locks, only from Core 0 ROM with Core 1 stopped. Fetch from unlocked PRAM faults. Core 0 writes CORE_CTL 1 start from boot pair and SP, 2 halt, 3 reset. Status 1 running. ACK is write-one-to-clear. Each timer accepts a 32-bit master-tick period, control bit 0 start, bit 1 periodic. Both broadcast event 8. Status bit 0 expires, cleared by write. Core n receives device events through its own mask. Software events latch independently of live pipe levels.

## 003 · Timing

Even ticks belong to Core 0, odd to Core 1. One fetch per word, then execution. Data requests become eligible next tick. Stack words transfer separately. Vector reads use two program slots. Atomic swaps and successful comparisons reserve the following DRAM slot for writeback. Controllers rotate after each grant. DMA status bits 0 busy, 1 done, 2 error, sticky completion bits cleared by writing ones. Error 1 descriptor, 2 abort, 3 endpoint. Interrupt enable gates IRQ delivery separately from WAIT visibility.

## 004 · Prism prototype

The display uses the specified mode IDs and tight strides. FRONT, BACK and LIST are VRAM byte offsets. FRONT_H commits, FLIP=1 captures BACK for frame rollover. LINE reports the current line, SCAN matches raise event 12. PAL selects a palette slot and COLOR increments it. SUBMIT=1 snapshots LIST and WORDS. GPU 1 busy, 2 done, 4 invalid. Commands are END (0,2), FILL, COPY and COMBINE (1,2,3 with count 10, destination offset low/high, width bytes, height, destination pitch, fill byte or source offset low, source high, source pitch). Forward row order, reverse linear overlapping COPY when needed. COMBINE locks LUT and reserves its read/modify/write slots. Commands consume one word per fetch and one slot per byte read or written. Each 1000-tick line snapshots before writes and reserves one slot per four source bytes. CURSOR 0 off, 1 automatic, 2 manual. HOT packs x then y in nibbles. CUR_INDEX selects packed cursor RAM word. TOKEN enables a manual disk indicator.

## 005 · Input and expansion

JOY bits 0–7 are up, down, left, right, fire A–D. KEY pops ASCII uppercase or USB usage plus 256 for special keys, bit 15 release. KEYS reports occupancy, KEY_INDEX selects KEY_DOWN. FIFO holds 64 entries, overflow sticks until written. DX and DY clear on read. Buttons use bits 0–2. Four offline loopbacks use ID 1, IN reads, OUT writes, 16 words per FIFO. DMA uses fixed word mode. No host connections.

## 006 · Storage bring-up

MEDIA bits 0 present, 1 writable. DISK low bits 1 read, 2 write, 3 abort. STATUS follows DMA. First or nonsequential command seeks 720000 ticks. One 512-byte FIFO is paced at 524288 bytes/s with 16-bit transfers and commits writes by sector. A write channel remains busy through the last media commit. A writable in-memory image requires a separate host flush.

The first ROM accepts a temporary strict subset of FuryFS1. Superblock offsets 8 version u16, 10 sector size u16, 12 total sectors u32, 16 FAT start u16 (1), 18 FAT sectors u16 (64), 20 root cluster u16 (2), 22 first data sector u16 (68). Root BOOT.EXE is record zero and occupies cluster 3. One v1 PRAM segment starts at file byte 512, is sector padded and occupies at most three sectors. Entry 0 and SP 140000 hex. Other layouts are unsupported pending the full loader. No fallback to host executable loading.

## 007 · Clover subset

MASTER and PAN use 0–255. GATE bits 0 note-on and phase reset, 1 release, 2 PCM, 3 loop, 4 interpolation, 5 ring, 6 sync. WAVES has low A and high B nibbles 0 rational sine approximation, 1 triangle, 2 saw, 3 pulse at 50%, 4 noise. Frequencies in 1/16 Hz, MIX B weight 0–255. PCM pointers are ARAM offsets, exclusive end, RATE 4096 unity. ADSR times in samples, sustain 0–2047. FILTER uses a one-pole coefficient /256 (zero bypass). DRIVE low byte adds gain in sixteenths, CRUSH drops up to 11 low bits and holds high byte + 1 frames. PLAY starts at SEQ ARAM offset, delta ticks u32, opcode u8, voice u8, frequency u16. 0 end, 1 note, 2 off, 3 retune. The noise generator uses xorshift32 seed 1. Decision 042 supersedes the original dithered output.

## 008 · Expanded loader profile

Supersedes the single-segment restriction in 006. One to three stored segments in strictly increasing region order, PRAM first, zero region offsets, padded payloads packed from byte 512. All segments together fit three sectors. Scratch at DRAM offset 4096. A malformed record rejects the whole program before unlock. The profile remains temporary.

## 009 · Prism layer descriptors

SPRITES and TILES address tables by VRAM byte offset. Counts enable up to 64 sprites and two tilemaps. Both tables have 16-byte records, eight little-endian words. Sprite words are flags, signed x and y, source low/high, transparent key, two reserved. Flags bit 0 enable, 1/2 flip X/Y, 3–4 width exponent and 5–6 height exponent relative to eight, 8–11 priority. Tilemap words are flags, scroll x/y, map low/high, art low/high, width and height in tiles packed low/high byte. Bit 1 wraps, bit 2 selects 16 instead of 8. Entry words are tile index then flags (flip bits 1/2 and added priority bits 8–11). Tile index zero addresses the first tile. Color zero is transparent. Both use byte indices in all modes. Fetches charge one 32-bit slot per aligned group plus descriptor and map traffic. Over-budget lines signal VIDEO_ERR bit 2 and drop excess layer pixels.

## 010 · Additional byte blits

Opcodes 4 AND, 5 OR, 6 XOR, 7 transparent zero COPY use the same layout as COPY. 8 masked COPY adds three words giving a byte mask offset pair and pitch. Zero mask skips. 9 affine COPY adds source width and height then six signed 16.16 inverse matrix coefficients in row order. Sample at integer centers with nearest rounding, transparent outside. Line 10 and triangle 11 reuse the FILL prefix through color, then two or three pairs of signed x,y coordinates in destination space (12 or 14 words). Lines include both endpoints. Triangles use top-left coverage. The engine validates full extents before touching pixels and advances at most one candidate per granted slot.

## 011 · Contiguous boot files and monitor

Extends 008 while retaining its accepted images. The boot file may occupy clusters 3 through 34, with sectors 72 onward packed, up to 127 sectors including the header. Up to five unique region records are allowed. The ROM checks every FAT link and end marker, all source/destination lengths and exact file size before unlock. Scratch moves to DRAM offset 65536 so even a maximum DRAM payload cannot alias it. DIR reads all four sectors of the fixed root, printing short names. RUN BOOT.EXE is an alias for DISKLOAD. DISKINFO reports the physical medium and protection state.

## 012 · Prototype console service and media events

INT 0 prints a NUL-terminated uppercase ASCII string from PRAM or ROM at R10:R11, with LF as newline. R8:R9 is the global VRAM output address in mode 4, initialized by firmware and returned advanced. Requires R12:R13 at MODEL, DMA 0 idle and a valid stack. Preserves R12–R15 and flags, clobbers R0–R11. This private diagnostic interface precedes the stable FuryOS ABI. MEDIA_GEN increments on controller eject or mount and resets on cold boot. Orbit checks this counter and the score file signature before writing. Additional resource files occupy clusters starting at 35 and root entries starting at 1. Keys repeat after 12000000 ticks at 1200000-tick intervals. Same-tick external events apply in submission order.

## 013 · Three-chord startup fanfare

The requested fanfare supersedes the two-chord startup example and listening target in sections 13 and 16 of the original 0.1 specification. The Clover hardware, sequence format and 32 KiB ROM limit are unchanged.

| Start after reset | Chord | Voices 0–3 | Held samples at 22,050 Hz |
|---|---|---|---:|
| 0.400 s | F major | F3 C4 F4 A4 | 8,820 |
| 0.800 s | G major | G3 D4 G4 B4 | 8,820 |
| 1.200 s | C major | C3 E4 G4 C5 | 17,640 |

All four voices release together at 2.000 s. The release adds 6,615 samples (300 ms). Retuning preserves phase, with G4 sustained across the last change. Voice 0 mixes triangle and saw, voice 1 triangle and sine, and the two upper voices mix sine and pulse at different levels. The upper melody climbs A4–B4–C5 while the bass drops to C3.

The ROM map labels the routine CHIME, the patch table TIMBRES and the score boundaries SCORE and SCORE_END. Addresses move as the firmware grows. The initialization routine uses 162 bytes, the patch table 32 bytes and the score 128 bytes. Only the score is copied into ARAM by DMA 2. Each sequencer event occupies eight bytes, including the end marker. Extending a hold only changes a delta. A new four-part chord costs up to 32 bytes when retuning all four voices. The four-voice limit remains in force.

The device test checks the actual ROM against sample boundaries, both oscillator pitches, waveform selections, release completion and the full 2.5-second stereo output. Any rendered WAV is a listening copy and is never loaded into the machine.

## 014 · Full-screen console scrolling

A line feed below the final text row (y=384) scrolls the complete 640×400 mode 4 framebuffer upward by 12 scanlines, including the boot spectrum. The next glyph starts at (32,384). The hardware mouse cursor and activity indicators remain in screen coordinates.

FuryOS uses DMA 0 to copy 248,320 bytes forward from VRAM offset 7,680 to offset zero. Forward order protects unread source data during overlap. A fixed zero word clears the exposed bottom 7,680 bytes. The monitor and the INT 0 console service share this code. No text history is retained offscreen.

## 015 · Prism activity indicators

Prism reads thirteen 512-byte animations from system ROM F04000–F059FF through its dedicated overlay path. Each has four 16×16 frames in row order, high nibble first. The standard artwork uses palette indices 0–7 (ink, white, blue, cyan, gold, red, green and slate). The animation phase advances every 3,000,000 master ticks. The cursor remains above the indicators.

The loader holds TOKEN for a single disk indicator across seeks, validation and segment DMA. It requests no per-sector indicator while that token is set. Standalone disk reads and writes can use the channel indicator. Up to four slots are composited starting at (620,380) and stepping left by 20 pixels, token first, then ascending channel number. IDs 1–13 select the standard icons. The original implementation skipped disabled, reserved and custom IDs. Decision 018 enables the custom ID.

No additional busy time or minimum display interval is introduced. The [enlarged preview](prism-disk.gif) shows four frames sampled from Prism during the [full VRAM transfer test](../tests/overlay.asm).

## 016 · Startup RAM check

FuryOS checks the four main memory regions in address order. The displayed total excludes the 64 KiB combiner SRAM and 32 KiB ROM. One 16 KiB block per VBLANK gives 104 steps, about 1.73 seconds. Esc runs all remaining probes without the frame waits or intermediate redraws. Shift at reset is remembered through the count. The startup chime runs independently.

For each block the ROM saves the word at offset 0x3800, writes and reads back 0x55AA and 0xAA55, then restores the saved word. This is a startup spot check with no claim of exhaustive fault coverage. DMA 3 performs transfers through a scratch word at 0x13FE00. PRAM uses ROM-only unlock for writes and LPM for reads, with Core 1 stopped. The ROM relocks PRAM before advancing. A mismatch or DMA error displays FAILED and halts boot. On success it clears the channel configuration and completion events before entering the disk loader or prompt.

## 017 · FuryOS disk error cue

A failed directory read, disk query or executable load triggers the approved double buzz. Normal startup without media, unknown commands and successful operations do not trigger it. Missing media uses the existing NO DISK DETECTED message. The activity indicator is unchanged.

The ROM uses voice 0 with two pulse oscillators at 143 and 161 Hz and ring modulation enabled through release. Timer 0 drives two 100 ms gates with an 80 ms gap. The timer interrupt preserves the interrupted command's registers and lets the console accept input. An early failure waits until the 2.3-second fanfare has finished. Overlapping errors share a single cue.

While the prompt owns the machine, DRAM 13FE00–13FE27 holds the cue state, master volume and saved voice registers. The ROM restores them after release. A successful load cancels a queued cue or finishes an audible one before unlocking PRAM, with the timer and its interrupt disabled before handoff.

## 018 · Prism overlay ROM and custom indicator

The [animation sheet](prism-indicators.gif) shows the contents of F04000–F05DFF. Each nonzero ID occupies 512 bytes at F04000 + (ID − 1) × 512, for 7.5 KiB total within the existing 32 KiB system ROM. IDs 1–D retain their artwork and timing. ID 0 stays off. E holds an expanding diamond for future use and remains reserved. Neither 0 nor E consumes a visible slot.

F selects 512 bytes of dedicated Prism RAM. At boot FuryOS copies the four star frames from F05C00 using native LPM and ST instructions. Guests can replace them without writing ROM or VRAM. Set ICON_INDEX (F2048E) to a word offset from 0 to 255. Each read or write of ICON_DATA (F20490) advances the index modulo 256. Write 64 little-endian words per frame in row order. For example, AB89 displays pixels 8, 9, A, B from left to right. Writes affect subsequent scanlines, so upload before starting a transfer to avoid mixed frames.

The fixed indicator palette in RGB565 index order is `0803 FFFF 243D 47FF FE40 F940 57EC 4310 0000 BDF7 801F F81F FD20 FFE0 07E0 07FF`. Index 0 is opaque ink.

## 019 · Shared host boot packaging

The Python SDK shares one FM16 executable writer and validator in `sdk/boot.py`. Standalone packing and direct assembly-to-disk builds use the same FuryASM sections and region capacities. Disk inspection checks the fixed boot record and contiguous FAT chain before validating the embedded executable. The independent native loader in `firmware/loader.inc` remains responsible for guest validation and DMA.

This retains decisions 006, 008, 011 and 012. The general executable proposal in hardware section 11 allows zero-fill and arbitrary placement. The current ROM accepts only stored, sector-padded segments at region offset zero. Both lengths include padding, so inspection reports resident bytes including padding. The command-line report is host metadata. No guest format, ABI or hardware behavior changes.

## 020 · FuryASM relocatable objects v1

This optional host-only interchange supports separate assembly while the ROM continues to load the decision 011 executable. A UTF-8 JSON object has exactly seven fields. `format` is `FM16OBJ`, `version` is integer 1, `sections` maps nonempty executable region names to hex bytes, `labels` maps uppercase local names to [region, byte offset], `exports` and `imports` are arrays of uppercase names, and `relocations` is an array of [region, byte offset, kind, symbol]. Local labels are module-private unless declared with .global. External references require .extern. A definition must point into its own section.

Fixups replace zero placeholders. ABS16 stores an unsigned byte address in one little-endian word. LO16 and HI16 select address halves using NAME&65535 and NAME>>16. PC16 patches a PRAM branch or CALL extension with a signed word displacement from the following instruction to an aligned PRAM label. Object code uses symbolic branch targets. Relocatable addresses are supported in .word and LDI. Other operands and .equ use absolute constants. .org remains a flat assembly directive.

Link sections in input order within each region, zero-padding each contribution's start to an even address. The first PRAM byte is the entry, with optional named export verification. The linker rejects duplicate exports, unresolved names, incompatible objects and out-of-range patches. The symbol map qualifies private names by zero-based module index. No C++ calling convention or guest ABI is implied.

## 021 · Host tools for contiguous resource files

For streaming assets larger than one cluster, extend the decision 012 resource allocation using the existing FuryFS1 links from hardware section 11. The fixed root and BOOT.EXE retain their exact layout. The builder assigns resources consecutively from cluster 35 in argument order, each occupying ceil(length / 2048) consecutive clusters with a final FFFF. The final cluster number on the medium is 16368. No new guest loader or directory interface is implied. Guest programs streaming fixed sectors must use the actual placement reported by the builder or inspector. Orbit retains LBAs 200, 204 and 208.

The strict host checker targets this flat SDK profile only. It requires zero flags, timestamps and reserved record bytes, short uppercase printable ASCII names with no path separators, and no orphan allocations. Clusters 3–34 remain dedicated to BOOT.EXE even when its chain is shorter. Nonboot edits operate on a separate image, retain other file positions and never compact the disk. A replacement must preserve file length so fixed guest reads and writes still fit. Resource data is opaque. A successful structural check cannot establish game-specific save compatibility.

## 022 · Clover voice settings for the SDK

The SDK patch source is JSON with `version` 1 and a `registers` object keyed by uppercase voice suffixes from the registry. The raw output is the 19 consecutive little-endian words from FREQ_A through CRUSH in decision 007 register order. Missing registers default to zero. Each bank uses its own GATE write after configuration, so the table cannot trigger playback. No hardware parser, new voice mode or new sequence opcode is involved. The guest reads the table with LPM and writes each destination MMIO word. The ROM chime keeps its existing compact table.

Audio capture consumes the emulator's stereo sample queue at 22,050 Hz. WAV stores two signed 16-bit little-endian line samples per frame (decision 042), with no gain change, interpolation or mixing by the host.

## 023 · Assembly project manifests

FuryBuild accepts a host-only version 1 JSON file so a Python 3.9 installation can run it without dependencies. Paths are relative to the manifest. Choose either one flat `source` or ordered `modules` with a named `entry` at zero. The optional `resources` array holds name, path, kind (asm or raw) and an optional expected lba. Placement follows array order. The optional `test` specifies a master tick count and expected Core 0 registers with JSON integer values. Output paths and the emulator executable come from CLI arguments, never from the project file. Asset preprocessing remains a separate build step. The project file adds no guest metadata.

## 024 · Shared address ranges and inspection

The existing byte addresses and capacities now live alongside opcodes and MMIO in `spec/contract.py`. The generated reference lists boot region IDs. The debugger uses the generated half-open memory ranges to forbid MMIO and cross-region peeks. Debug stepping, watches and profiling advance the existing scheduler. Profiling counts active states at the start of each master tick. This changes no instruction, controller, memory mapping or timing rule.

## 025 · FuryStudio CloverTracker project v1

The Mac editor and CLI exchange UTF-8 JSON files with extension `.clover`. The filename supplies the title. Host editing limits apply only to project v1. The exact root fields are `version` (1), `bpm` (50–240), `voices` (four objects) and `patterns` (one to eight in playback order). Each pattern has 16 rows of four integers. Zero represents a rest, 1 represents a tie, and 24–95 are MIDI note numbers C1–B6. Each voice has a printable name of 1–14 characters, a boolean mute, oscillator indices a and b (0–4), mix, pan and filter (0–255), attack (0–4410 samples), decay and release (0–11025 samples), sustain (0–2047), drive (0–64) and gate (5–100 percent). Numeric controls are integers.

Ties use the previously unused value 1 in all three project versions and CT01–CT03 editor disks. The layout is unchanged. Older readers reject songs containing ties. Notes followed by consecutive ties on the same channel produce a single attack and release, with Gate applied to the last row only. A tie without an active note is silent. Ties can cross successive patterns in song mode and stop at the playback boundary, including when looping.

One row lasts 15 / bpm seconds. Compute absolute positions as rational sample counts and round to nearest-even, including the gate fraction. Emit releases before retriggering a voice on the same boundary. End the score at the final pattern boundary. The shared score writer also encodes MIDI conversions. The existing decision 007 sequence format and decision 022 voice tables remain unchanged.

The preview program now reads four consecutive register tables from PRAM, in voice order. Single-patch CloverPlay callers replicate the same table four times. Sequence playback still starts at sample 60000. The Mac app renders with its bundled headless FM-16 and uses AVFoundation to play the resulting WAV. The playback disk contains a guest player. Decision 026 adds a separate editable disk.

## 026 · Native CloverTracker editor disk

The Mac piano monitors one patch through the same Clover sample implementation as the emulator. A held key replaces the sequenced gate length. Mute applies to arrangement playback. Both editors start in Audition mode and require an explicit switch to Write for piano note entry. These are editor preferences and leave project v1 unchanged.

The editable FuryDisk uses the existing contiguous SDK profile. BOOT.EXE is a Gemini-16 application. The first resource is SONG.DAT at LBA 200, two sectors. PANEL.IMG at LBA 204 holds a 640 × 400 indexed screen. The guest validates the song signature, bounds and synth values before use. K writes only the two song sectors, after checking MEDIA and the original MEDIA_GEN. The Mac import validates the catalog, resource placement, project fields and canonical encoding. This format is private to the tracker and adds no firmware service or hardware behavior.

| SONG.DAT byte offset | Contents |
|---|---|
| 0 | Four ASCII bytes `CT01` |
| 4, 6 | Little-endian 16-bit BPM and pattern count, using decision 025 limits |
| 8 | Eight 64-byte pattern slots, each 16 rows of four note bytes in channel order. Unused slots are zero. |
| 520 | Four 24-byte voices. Each holds 12 little-endian words in order a, b, mix, pan, attack, decay, sustain, release, filter, drive, gate, mute (0 or 1). Envelope times use samples. |
| 616 | Four 56-byte UTF-8 voice names, zero-padded. The guest preserves these while displaying channel numbers. |
| 840–1023 | Reserved, zero |

The live guest uses a 1 ms timer and input wakeups to compare elapsed Clover samples against a row duration rounded to the nearest sample. Release thresholds round down within the row. Retaining elapsed overshoot prevents accumulating timer latency. Screen updates can delay live events. Offline WAV and sequence export retain decision 025 timing.

## 027 · Clover resonant filter, effects and PCM sequencing

This implements the low-pass resonance and four effect slots proposed in hardware §10, one slot per voice. The registry uses the remaining four words of each 48-byte block. Each sample observes the current words. A zero extension preserves decision 007 playback.

| Word offset in bytes | Low byte | High byte |
|---|---|---|
| 34 FILTER | Cutoff, zero bypass | Resonance, zero selects the original one-pole implementation |
| 40 FX | 0 bypass, 1 delay, 2 reverb, 3 chorus, 4 phaser | Bit 8 selects sequenced PCM with interpolation, bit 9 adds looping |
| 42 FX_PARAMS | A | B |
| 44 FX_MIX | Wet fraction /255 | Extra |
| 46 FX_BASE | Low byte of ARAM **word** offset | High byte of word offset |

The resonant two-pole state-variable filter retains eight fractional signal bits. Its Q12 coefficients are g = 16 × cutoff and damping = 8192 − 30 × resonance. Two bounded integrator states reset on note-on. The low-pass output is clamped to −2048…2047. Additional filter modes, slopes and filter ADSR remain open.

Effects follow the amp, drive and crusher, before pan. They continue with zero input after note-off and retain history on retrigger. Changing mode or base resets the local state and makes old taps unreadable until refilled. Delay, reverb and chorus each require 4096 signed 16-bit ARAM words. Software must place these separately from all sample, sequence and DMA data. Invalid effect modes, out-of-bounds rings, overlaps with other active rings, configured sample ranges or the current playing sequence record set SOUND_ERR and pass dry audio. The SDK checks the entire sequence and sample bank against the allocation before export. Phaser uses only local state.

| Effect | Controls and implementation |
|---|---|
| Delay | 16 × (A + 1) frames, B/256 feedback. Maximum about 186 ms. |
| Reverb | Two parallel damped combs with delays 379 + 4A and 506 + 5A frames. B/256 decay, Extra/256 damping, then a 211-frame all-pass diffuser. |
| Chorus | Interpolated short delay of 192 to 192 + B frames. Triangle rate (A + 1) × 22050 / 1048576 Hz. |
| Phaser | Four all-pass stages. Same rate control, B depth and Extra/256 feedback. |

Sequence opcodes stay unchanged. With FX bit 8 set, note and retune arguments write RATE in units of 1/4096. Note and release preserve interpolated PCM mode and the selected loop flag. Direct-register guests still set GATE explicitly. A completed one-shot ignores a later PCM release. A one-frame sample emits its final frame even during attack.

## 028 · CloverTracker sampled projects and editor media

Project version 2 keeps decision 025 fields and adds per-voice integer resonance, crush (bits discarded, 0–11), hold (additional frames), fx (0–4), paramA, paramB, wet, extra, a boolean loop and a base64 string pcm. Unqualified integers range from 0 through 255. The string holds signed mono 8-bit samples at 22,050 Hz. Empty selects synth and requires loop false. C4 gives the original speed. Rates are 4096 × 2^((note − 60)/12) rounded to the nearest integer. Loop covers the complete clip. Projects up to 256 KiB are accepted to accommodate base64. Original v1 projects and 38-byte patches remain supported.

A version 2 patch appends FX, FX_PARAMS, FX_MIX and FX_BASE to the 19 words of decision 022, for 46 bytes total. The preview guest reads the four original tables, then four extensions. ARAM contains the sequence at zero followed immediately by the sample bank in channel order. Patch offsets refer to that layout. Active effect buffers allocate downwards from the top of ARAM. The playback disk includes all three components.

CT02 editor disks keep the CT01 two-sector song and screen locations. Bytes 840–943 hold four consecutive 26-byte records. Each has eight little-endian words in order resonance, crush, hold, fx, paramA, paramB, wet, extra, followed by two little-endian u32 byte offsets for sample start and exclusive end, then a u16 loop flag. Equal offsets mean synth. Bytes 944–1023 are zero. Nonempty banks use SAMPLE.PCM at LBA 704, loaded at ARAM offset zero after the chime. The live editor reserves the top 32 KiB for switching effects, leaving 96 KiB for samples. Guest saves update only SONG.DAT. A CT01 song upgrades when an extension field is edited. Existing CT01 disks can be imported and exported again on the Mac to install the newer guest executable.

## 029 · Clover output, controls and autonomous sequencing

The idle noise measurement, coefficient selection, indexed voice controls, program slots, native events and ARAM priority rules are specified in [Clover implementation notes](Clover.md). These extend decisions 007 and 027. The original 48-byte voice stride stays fixed. Two indexed registers carry 18 more controls per voice. Selecting mode zero and default controls preserves the legacy filter and oscillator path. The output changes deliberately. Zero mix is silent, the DAC (now 12-bit under decision 042) feeds a bypassable 8 kHz stereo filter and the host retains fractional output. The eight-byte event layout is unchanged. The chip supplies 128 programmable slots and automatic allocation only for explicit automatic-note events.

## 030 · Tracker v3, instruments and editable disks

Version 3 appends 18 little-endian words in [X_INDEX order](Reference.md) to the v2 patch. The three sizes are 38, 46 and 82 bytes. F_DEPTH uses two's complement. The preview guest loads four old tables, then four effect extensions, then four control extensions. An omitted extension uses reset values. Each v3 JSON voice gains the lower-case control names without the X_ prefix plus loopStart and loopEnd. Both markers count frames relative to that voice's PCM. Zero end means the full sample length. Looping plays from the beginning through the exclusive end, then repeats from loopStart. Disabled looping retains the markers. A .clovervoice file holds one JSON voice object including its name and optional base64 PCM. Import validates the resulting whole project before replacing the selected voice.

CT03 retains CT02 offsets through byte 1023. Starting at byte 1024, four consecutive 44-byte records hold the 18 control words and two little-endian u32 markers in start/end order. Zero-fill bytes 1200–1535. New editor disks reserve all three sectors at LBA 200–202 even for CT01 and CT02, initializing the third sector with reset controls and zero markers. An indexed edit upgrades the signature to CT03. Panel and sample files remain at LBAs 204 and 704. The Mac importer accepts the original two-sector CT01 and CT02 disks. Re-export them to install the new guest. Saving in FuryOS only writes the three allocated song sectors.

## 031 · FuryLink Mono Sampler and native recording disk

The [Mono Sampler profile](audio/CloverSampler.md#programming-the-device) assigns device 2, maker 0x4616, revision 1 to a receive-only FuryLink input. It reuses the existing IN endpoint, fixed-source word DMA, event and removal paths. Each word holds two signed 8-bit samples in chronological little-endian order. The 256-word FIFO advances at the Clover frame clock when input is available. The app stages new takes in DRAM so failed transfers leave the last complete ARAM take intact.

The Mac adapter is opt-in and opens the selected AVFoundation device only while the guest requests recording. AVFoundation supplies mono 22,050 Hz signed little-endian 16-bit PCM. The adapter keeps the high byte and hands bounded batches to the simulation thread. Emulated DMA never runs on a host callback. Live input timing is external. Tests supply known batches at deterministic tick boundaries.

The boot disk reserves CAPTURE.PCM at LBA 200, 44,100 bytes in 22 clusters. Guest I/O transfers 87 sectors including the original final-sector padding. PANEL.IMG starts at LBA 288 and occupies 500 sectors. Save requires the original media generation and a writable mount. FuryStudio and the SDK read the raw take through the existing FuryFS catalog. No new sample container or Clover voice register is required.

## 032 · Continuous FuryLink sampling and selection length

[Mono Sampler revision 2](audio/CloverSampler.md) adds CTRL mode 2 for continuous monitoring. The host keeps the selected input open while the guest switches between monitor and record. A mode write resets buffered PCM so preview bytes stay out of a new take. Monitor mode keeps the most recent 256 words on overflow. Mode 1 retains the original capture overflow rules. Bit 14 of STATUS means either input mode is active. The read-to-clear peak latch at port offset 0x20 tracks magnitude independently from FIFO occupancy. Native code reads it at video cadence and draws the meter with Prism palette writes. Audio input is never automatically routed to the speakers.

Recording uses fixed-source DMA 3. Early finish uses the committed prefix measured by D3_LEFT. Trim controls set non-destructive ARAM bounds. A save copies the selection into the existing CAPTURE.PCM allocation and clears the unused tail. A separate two-byte TAKE.LEN at LBA 788 stores the even length from 2 through 44100 in little-endian order. The first sector of its own cluster holds the word and zero padding. The PCM and panel locations stay unchanged. The two disk writes are sequential, so wait for SAVED before ejecting. Original disks without TAKE.LEN still import as full takes.

**Named saves update.** The fixed sectors above remain for startup audio
and older images. Current CloverSampler saves a new 1–8 character name
plus `.PCM` on the writable disk present when S is pressed. It checks
media generation again after name entry, stages only the selected bytes
in low DRAM and uses FuryOS INT 3 create, write and close. Each directory
entry records the exact length. A blank formatted data disk works without
a boot executable. Existing files remain untouched.

## 033 · Prism scanout, layers and drawing extensions

This extends 004, 009, 010, 015 and 018. Existing descriptors stay eight words. All graphics addresses below are VRAM byte offsets. The [generated reference](Reference.md) lists registers and command fields. [Prism.f32 source](../tests/prism.asm) shows setup under FuryOS.

**Display.** Each 400,000-tick frame has 400 physical lines. At the start of line zero, latch a pending BACK snapshot before reading the display. STRIDE is the byte distance between logical rows. Zero selects tight packing. Nonzero pitches must be multiples of four and cover the visible width. Validate through the last visible byte, excluding final padding. Reserve one slot per aligned four-byte group touched. Invalid framebuffer or raster configuration repeats the previous application pixels for that physical row. Indicators and cursor remain live. VIDEO_ERR accumulates bits 0 framebuffer, 1 rejected LUT write, 2 layer or line budget, 3 raster table. Each raises event 12. Any write clears VIDEO_ERR. A malformed drawing command stops its list with GPU=4 and event 12.

**Layers.** Flags 12–13 select 0 indexed8, 1 packed indexed4 (high nibble first), 2 little-endian RGB565 (even art base), 3 invalid. Bit 14 disables keying. Otherwise compare the raw sample before palette banking, including RGB565 key zero by default. For indexed4 use the low nibble of the key. Sprite key word bits 8–11 and map entry flags 4–7 select the respective 16-color banks. TILE0_KEY and TILE1_KEY default to zero. TILE0_STRIDE and TILE1_STRIDE give map row bytes, zero for tight or a four-byte multiple at least four times the column count. Art remains tightly packed. At equal priority, map 1 wins over map 0, then sprites win in ascending index order. A bad descriptor skips that layer. A bad tile stops that map for the line. Exhausting the 1,000 slots drops further layer fetches per 009.

**Transforms.** A matrix is six signed 16.16 coefficients in row order, low word first. Sample at integer centers, round half toward positive infinity. Sprite flag bit 7 enables the matrix at the offset in words 6–7 (zero-based). Work inside the original sprite rectangle in local coordinates, transform, optionally wrap with flag bit 15, then flip source axes. Nonwrapped samples outside the source are transparent. Every external matrix is four-byte aligned and costs six slots when loaded.

**Raster commands.** RASTER and RASTER_H select a four-byte aligned table with 400 rows. RASTER_SLOTS=0 disables it. Values 1–32 specify the fixed number of four-byte commands per physical row. Each slot costs one fetch before framebuffer scanout. Validate the whole row before applying writes. Later commands to the same target win. Update inactive storage or finish writes before the line starts.

|First word (hex)|Second word|Effect|
|---|---|---|
|0000|ignored|No operation|
|0100–01FF|RGB565|Write palette entry in low byte, persistent across lines, without advancing PAL|
|0200–020F|matrix offset low|Map 0 inverse transform for this line, offset high in opcode low nibble|
|0210–021F|matrix offset low|Same for map 1|

Map input is logical screen x,y. Transform first, then add signed scroll, apply wrap or clip, and fetch the tile. Unspecified transforms reset to identity each line. Other opcodes fault.

**Drawing.** Opcode 9 accepts the original 24 words or 25 with a final 0 (transparent outside) or 1 (wrap both axes). Opcode 12 fills a clipped signed rectangle with exclusive right and bottom edges. Empty rectangles draw nothing. Commands remain byte-oriented per 004. COPY visits bytes backward when destination base exceeds source, forward otherwise, giving memmove behavior for linear or equal-pitch copies. With unequal pitches use that traversal order or stage overlapping rows. COMBINE visits forward, holds VRAM through each pixel update and backpressures LUT DMA until command completion. A rejected CPU LUT_DATA write leaves LUT_INDEX unchanged.

**Overlay.** ICON_X and ICON_Y are signed physical coordinates of the first slot, initially (620,380). Clip each slot separately. CUR_PAL and ICON_PAL select independent 16-entry palettes. CUR_COLOR and ICON_COLOR read or write RGB565 and advance modulo 16. Cursor index zero stays transparent. Index 1 resets to white, the others to black. Indicator index zero stays opaque and the default colors and ROM resources are unchanged.

## 034 — Returning to FuryOS and native file calls

The [FuryOS reference](FuryOS.md) defines the assembly convention, trap
table, executable limits and directory format. It supersedes the initial
loader restrictions in 006, 008 and 011 within those bounds. Preserve the
old fast path and byte-for-byte SDK output. Use the native FAT walker for
other placements. INT 1 terminates a Core 0 application. HALT keeps its
architectural meaning. RUN revalidates the last successful file on the
same insertion to restore initialized and zero-filled segments. RESET
clears the monitor. DEL and FORMAT require the literal confirmation YES.

## 035 — Peripheral access and time

DISK 4 (read) and 5 (write) use CHANNEL's prepared DMA descriptor. Stage
the control word with start and abort clear. The FIFO end must be fixed,
word wide and on the correct side. Length equals SECTORS × 512. FIFO_STATUS
bits 0–8 count words, bit 14 permits reads and bit 15 permits writes.
A disk write reduces LEFT at each committed sector. An abort discards the
partial sector. Prism COLOR, LUT_DATA, CUR_DATA, CUR_COLOR, ICON_DATA,
ICON_COLOR and Clover X_DATA accept fixed word transfers. LUT contention
stalls DMA. Clover takes an exclusive ARAM burst at the sample edge,
latches reads then and retires effect writes on their individual slots.

FuryLink IRQ is write-one-to-clear. MASK enables data, consumption, overflow
and presence events in bits 0–3, initially all enabled. Acknowledge the CPU
event separately. CMD 1 clears queued data. DMA bits 0 and 1 enable receive
and transmit respectively, initially both enabled. Loopback CTRL latches
a word. Sampler CTRL retains its device-specific meaning.

RTC and RTC_H read virtual seconds since 1992-01-01. Default base zero.
Only a recorded tick-zero clock event can supply a different base. Advances
once per 24 million ticks, independent of host pacing.

## 036 — Reproduction and inspection

FuryDbg state format 1 serializes explicit little-endian fields and a
checksum, including ROM, disk, queues, CPU and device progress. Restore
checks version, checksum, ROM and any mounted image before replacing the
machine. Use trusted local files. Debugger counters and host stream
pointers are external. Control recording is opt-in. Mac recordings exclude
microphone data and disk contents. See [FurySDK](FurySDK.md) for replay.

## 037 — FuryStudio host tools and interchange

FuryStudio keeps CloverTracker as the initial window. The other eight
roadmap views share a local WebKit window with AppKit file panels.
The app bundles its scripts, demo, emulator, FuryOS and FuryDbg. A local
Python 3.9+ interpreter runs the SDK worker. No HTTP server is needed.
The debugger mounts a disk read-only in its own process. Budget values
measure preloaded segments. Profile counters come from FuryDbg.

The version 1 artwork project is plain UTF-8 JSON. Arrays of bytes and
words use unsigned decimal values. All coordinates and sample offsets
are zero-based. The top-level keys are as follows.

| Key | Interpretation |
|---|---|
| version | Integer 1 |
| colors, locks | 256 RGB565 words and a list of protected palette indices |
| image | width, height and row-major indexed8 pixels |
| sprite | size, frames of indexed8 pixels, key, hotX, hotY, x, y, offset, priority and fps |
| map | size, width 24, height 16, flips, atlas of tile pixel arrays and two row-major planes of atlas indices |
| lut | 65,536 output indices, address = source × 256 + destination |
| audio | pcm bytes in signed two's-complement representation, start, exclusive end and loop switch |

Exports use the existing raw SDK formats. Project metadata such as
animation speed, palette locks and audio selection stays in JSON.
Sprite records store the anchor position minus the hotspot. Both tile
planes share a deduplication pass. Export the atlas and both maps after
changes. The standalone PCM editor auditions the raw clip. Use
CloverTracker to hear a patch through the emulated chip.

Disk edits use exclusive creation of separate files. The flat SDK writer
can add a resource or replace BOOT.EXE without moving other extents.
The tree reader supports extraction from hierarchical and fragmented
volumes. These tools do not write to the mounted image or implement a
host substitute for native FuryOS applications.

## 038 — PrismPaint and native Studio disks

PrismPaint boots from `BOOT.EXE`. `STUDIO.EXE` and `SYSTEM.EXE` are named
FuryOS applications. The guest uses INT 3 for files and verifies media
generation before saving. The Mac writes a new copy of a bundled starter
disk. Import follows the FuryFS tree. Canvas and palette transfer by
default, with optional frame, tile and LUT transfer. The disk resource
layouts and Mac conversion limits are in the [native guide](studio/12-Native.md).
Files use the established raw formats. There is no multi-file transaction.
Native system inspection uses guest-visible state and measurements.
Host debugger counters remain on the development machine.

## 039 — Experimental near compiler ABI

FuryCC and FuryC++ use Clang to generate opaque-pointer IR with the
MSP430 data layout. The backend emits FuryASM. This experimental ABI
is private to one translation unit. The assembly convention and machine
address width are unchanged. See the [compiler guide](FuryCC.md).

- Little-endian byte and word operations use DRAM bank 16. Static storage
  starts at offset 0400 hex. Core 0 frames descend from FFFE to C000 and
  Core 1 frames from C000 to 8000. Frame overflow exits that core with
  R7 set to BAD0. CPU stack space remains a separate constraint.
- R6:R7 is the near frame base. CALL saves a PC on the hardware stack,
  and the callee pushes R6 before allocating frame storage. R14:R15 starts
  at 13FC00 on Core 0 and 13F000 on Core 1. Avoid deep recursion.
  R8:R9 holds console position, R12:R13 the MMIO base. R0–R3 carry up
  to four argument words in order, least significant first. Return in
  R0 or R0:R1. R4–R5 and R10–R11 are scratch. Flags are volatile.
- The loader preloads static data including zeros. Startup invokes
  supported global constructors once on Core 0. The return value of
  the main entry is copied to R7 and INT 1 exits. Workers use their
  own stack and the native hardware pipe instructions.
- The restricted near model leaves far pointers, general relocations,
  atomics, library support and broader IR coverage for later milestones.

## 040 — Splashdown story execution and media

The [Splashdown demo](Splashdown.md) runs one guest application. A
native FuryASM interpreter executes the original Version 5 bytecode.
Host-side work is confined to preparing assets and building the disk.
Prism combines two 8 × 8 tiles per character for 80 × 25 output. Manual
navigation pans a 640 × 800 overview or two overlapping 640 × 1440
columns with the FRONT register.

The loader starts a small PRAM executable. DRAM bank 16 holds VM
state, the Z-stack, tile map and save staging. Banks 17–19 hold the
story and the native stack. Disk DMA uses channel 1. Channel 2 handles
map uploads, menu selection and snapshots. With no open ROM file
handle, the guest can use bank 18 throughout execution.

The SDK builds a fixed contiguous volume and checks every resource
start. Before raw writes the guest checks the initial root records
and the media generation. Each of four 32 KiB slots includes 8 KiB
of interpreter state and the first 24 KiB of story memory covering
the complete dynamic region. The signature and additive check word
detect empty slots and common incomplete writes. The single undo
slot occupies VRAM. These choices apply only to this story revision.

## 041 — FuryLink device profiles and native capture disks

The [peripheral guide](peripherals.md) defines revision 1 of IDs 3–7.
All use existing slot windows and guest DMA endpoints. The shared bus,
address spaces, IRQ bit, disk rates and CPU instructions are unchanged.
The Mac owns external permission and resource selection. The emulator
queues bounded payloads and schedules progress on the virtual clock.
Snapshot version 2 adds card state and pixel events. Version 1 remains
readable with matching ROM and media.

The serial peer and switch are offline. The printer spools in memory and
only the Mac user can export or submit the last job. The camera and
scanner present RGB565 or gray8. Still images use FIM1. Silent and mono
two-second clips share FCL1. The native camera uses a single display page
and separate capture storage. Incomplete audio can be discarded without
losing the video. A missing video interval invalidates a fixed-rate take.

FuryOS INT 3 writes complete, aligned sectors directly from the validated
low DRAM buffer through the existing disk controller and DMA 1. Partial
sectors and odd buffer addresses keep the staged read-modify-write path.
The single handle, FAT traversal, generation checks and create limit
are unchanged. Large output slots are allocated by the SDK disk builder.

## 042 — Clover 12-bit stereo DAC

The final conversion to eight bits added audible dither to quiet passages.
Send the existing master-scaled, clipped signed 12-bit mix to the DAC
directly. Keep the noise generator’s four advances per frame for waveform
compatibility. The 22,050 Hz clock, four voices, 8-bit PCM assets, ARAM
budget, filter options and register interface are unchanged.

Mac playback and stereo WAV exports share the signed 16-bit line signal.
Bypass scales each DAC code by 16. Filtering can use the low four bits.
A stereo WAV frame now occupies four bytes. See the
[output measurements](Clover.md) for the reference boot and filter results.

## 043 — FuryOS 2.0 and optional FuryDrive storage

The revision 1 machine retains its internal drive, 32 KiB ROM, guest
memory and clock schedules. External storage is an optional ID 8
[FuryLink profile](peripherals.md). The ROM uses Core 0, DMA 1 and the
existing file workspace. A repeating 32-pixel dither pattern and a packed
startup wordmark make space for the drivers. To regenerate the checked-in
asset table, install ImageMagick and run
`python3 firmware/resources.py firmware/assets.inc`.

External images use synchronous sector I/O with a one-sector staging
buffer. A failed write retains that sector for retry. Flush and eject
require successful host synchronization. This avoids queued generations
and bounds memory on Pi. It does not provide filesystem transactions.
Snapshot v3 embeds test media and records a digest of file-backed images.
Restore requires the same media contents, generation and access already
mounted in that slot. No host path is restored from the snapshot. Older
versions still require matching ROM bytes. Input recordings alone do not
contain backing images, host insertions or host I/O failures.

## 044 — Assembly source maps and pre-fetch checkpoints

The disk packer can emit a host-side `fm16-debug-map-v1` file from
FuryASM's resolving pass. A map identifies the boot executable separately
from writable save data and can also identify the ROM. The disk layout,
instruction encoding and PRAM protection remain unchanged. See the
[SDK guide](FurySDK.md#source-map-contract) for validation and usage.

A bus grant can retire an instruction on the same tick as the next fetch.
When the debugger pauses at that fetch, snapshot v4 records that the
tick's device and arbitration work has already run. Restoring resumes
at the CPU step so the machine performs that work exactly once. Saves
at whole-tick boundaries still use v3. The reader accepts v1 through v4.
Breakpoints, watchpoints and trace history belong to the host session.

## 045 — Bind confirmed file changes to their media

The original INT 3 v1 write request resolves the named path at call time. An
eject and insert after the caller's last generation check can redirect a
confirmed change to a different disk. The updated 2.1 ROM advertises
[guarded v2 mutations](FuryOS.md#guarded-file-management-request-v2) via
selector 19. Selectors 15–18 retain v1 compatibility. V2 binds each mount
to the caller's saved physical index and generation. A cross-volume copy
checks its source and destination independently.

The internal controller clears SECTORS and SECTORS_H on media removal or
replacement. The ROM stages the count before its final generation read.
A swap before the read fails the comparison. A swap after the read leaves
the command with a zero count. FuryDrive already clears the count on
ejection. There are no new registers. Tests inject swaps at the trap and
controller stores and check replacement images byte for byte.

FuryDesk 0.5 uses v1 for reads and requires v2 for writes. Older ROMs keep
the desktop read-only. This change does not add application handoff.

## 046 — Launch one application and reload the desktop

The reviewed [INT 5 v1 service](FuryDesk_Plan.md#int-5-version-1) ships
in the standard FuryOS 2.1 ROM. A named root BOOT.EXE can probe for
support and request a single child. The loader checks the reviewed
directory record and media generation before committing. A normal Core 0
exit consumes the return record before reloading the original desktop.
An unavailable home disk falls back to READY. Earlier ROMs still allow
manual launch from READY. No desktop code stays resident during a launch.

FuryDesk 0.7 keeps its [preferences](../demos/furydesk/README.md#desktop-preferences)
on the guest system disk. The ROM compares the generation captured by
BOOT:/, HOME:/ or SAVE:/ with the actual insertion at mount. This also
protects the initial creation of DESK.CFG against a disk swap between
alias resolution and mount. Host setup and startup order remain independent.
