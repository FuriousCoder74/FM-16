---
title: "FM-16 Assembly Language Programmer's Reference Manual"
subtitle: "Gemini-16 • Prism • Clover • System peripherals"
author: "Furio Systems"
date: "December 2026 — consolidated reference, edition 1"
lang: en-US
fontsize: 10pt
documentclass: article
geometry: margin=0.8in
toc: true
toc-depth: 2
numbersections: true
colorlinks: true
linkcolor: blue
header-includes:
  - \usepackage{microtype}
  - \setlength{\emergencystretch}{3em}
---

# Preface and navigation

This is the bench reference for writing native assembly-language software
for the 1992-style FM-16 personal computer. It combines the revision-1
Gemini-16/system guide, Prism graphics guide and Clover audio guide into
a self-contained volume, with a Mac-to-FuryDisk workflow, annotated
assembly examples, instruction encodings, bitfields, register addresses
and troubleshooting. It is meant to be read alongside a checkout of the
FM-16 emulator and SDK, not as a replacement for their canonical contract.

**Edition baseline.** The detailed programmer guides are dated December
20, 2026. They describe revision 1 and FuryOS 0.1. Those guides take
precedence here over the earlier proposed hardware specification and SDK
roadmap. For example, this edition uses 128 KiB ARAM, not the earlier
192 KiB concept. The later FuryDrive/FuryFS2 expansion is separately
identified as a proposed extension. The live repository was not available
in this workspace: command examples are transcribed from the guides, not
executed against a fresh checkout. Verify additions or changes in your
current branch against the files listed at the end of this manual.

| If you want to… | Go to |
|:---|:---|
| Write and assemble your first program on macOS | [Mac workflow](#mac-workflow) |
| Look up a Gemini-16 instruction or opcode | [Instruction set](#sys-isa) |
| Access memory, interrupts, timers, DMA, disks and I/O | [System reference](#system-reference) |
| Draw sprites, tiles, shapes or raster effects | [Prism reference](#prism-reference) |
| Synthesize sound, play PCM or sequence music | [Clover reference](#clover-reference) |
| Inspect a stuck program or capture a reproducible test | [Inspecting a running system](#sys-inspecting-a-running-system) |
| Add hard-drive support | [FuryDrive extension status](#furydrive-extension) |

## How to create a printable manual on your Mac

The source is standalone Markdown. There are no relative image
dependencies. Install Pandoc and a LaTeX distribution if you do not
already have them. For example, Homebrew can install Pandoc; MacTeX or
BasicTeX provides a PDF engine. Open Terminal in the directory containing
this file:

~~~sh
pandoc FM-16_Assembly_Language_Programmers_Reference.md \
  --pdf-engine=xelatex --toc --number-sections \
  -o FM-16_Assembly_Language_Programmers_Reference.pdf
~~~

For a browser-readable edition without LaTeX:

~~~sh
pandoc FM-16_Assembly_Language_Programmers_Reference.md \
  --standalone --toc --number-sections \
  -o FM-16_Assembly_Language_Programmers_Reference.html
~~~

\clearpage

# Mac development workflow {#mac-workflow}

The FM-16 is its own instruction-set architecture. The Mac runs the
host assembler, packaging tools and emulator; it does **not** run
Gemini-16 machine code directly. A bootable FuryDisk image is the most
convenient delivery mechanism because the real guest ROM performs the
load, initialization and transfer of control.

## Install or verify host prerequisites

Use your existing FM-16 clone on your Mac mini or MacBook Air. In
Terminal, install Apple's Command Line Tools if absent
(`xcode-select --install`), and install CMake and Python 3 if needed
(for example `brew install cmake python` if you already use Homebrew).
Use a C++20-capable toolchain. The commands need a normal shell, not
an FM-16 guest terminal.

~~~sh
cd /path/to/FM-16
git status --short
git rev-parse --short HEAD
clang++ --version
cmake --version
python3 --version
cmake --list-presets
~~~

The first two commands identify your exact source revision without
changing it. Preserve uncommitted work. If the release preset exists,
use the documented build:

~~~sh
cmake --preset release
cmake --build --preset release --parallel 4
~~~

The Clover guide also documents an explicit Release build using
`cmake -S . -B build -DCMAKE_BUILD_TYPE=Release` followed by
`cmake --build build --target fm16 furyos`. Prefer the preset if
available. Do not mix incompatible build generators in one build
directory. A full build is preferable for the debugger, examples and
diagnostics. Confirm the paths on your branch:

~~~sh
ls -l build/fm16 build/furyos.bin
ls -l sdk/disk.py sdk/furydisk.py
ls -l build/furydbg
~~~

If your configured binary directory differs, substitute its paths below.
The documented CLI executables are separate from the Mac graphical app.

## Create an ordinary assembly source file

Use VS Code or any plain-text editor. Save as UTF-8 plain text
with an `.asm` extension, not rich text or `.asm.txt`. Avoid smart
quotes. Use a separate project directory for original work. Here is a
shell method that also works without an editor; do not overwrite
an existing `main.asm`.

~~~sh
mkdir -p ~/FM16Projects/Hello
cd ~/FM16Projects/Hello
cat > main.asm <<'ASM'
.section PRAM
ldi r12,MODEL&65535
ldi r13,MODEL>>16
ldi r10,greeting&65535
ldi r11,greeting>>16
int 0
int 1
greeting: .string "HELLO FROM GEMINI-16\n\0"
ASM
~~~

`MODEL` is the canonical symbol at address F20000, not the model
number returned by reading that address. R12 and R13 point to the
system I/O window; R10 and R11 point to the greeting. INT 0 prints
through FuryOS and INT 1 returns to the monitor.

## Assemble, package and run

Return to your repository root. Use a new image name or back up your
existing image. The documented `sdk/disk.py` pipeline accepts the
assembly source directly, assembles it and produces the bootable image
with BOOT.EXE. You do not need to manually encode instructions or
write a sector loader.

~~~sh
cd /path/to/FM-16
python3 sdk/disk.py "$HOME/FM16Projects/Hello/main.asm" \
  build/MyHello.f32
python3 sdk/furydisk.py check --tree build/MyHello.f32
build/fm16 build/furyos.bin 51000000 \
  --disk build/MyHello.f32 --frame build/myhello.ppm
open build/myhello.ppm
~~~

The runtime argument 51000000 is a bounded master-tick budget,
not a CPU clock frequency or a real-time delay. At 24 MHz virtual
master clock it represents 2.125 guest seconds. The expected screen
contains the greeting and READY. Mount MyHello.f32 in the FM-16 Mac
app instead if you want interactive execution; use DISKLOAD or boot
with the disk inserted. RUN repeats the last program. Hold Shift on
restart to stay in the monitor.

The build path in the current system documentation is the supported
end-to-end workflow used here. For independent assembly, symbol
listing, linking, disassembly or direct executable extraction, inspect
your checkout's `docs/FurySDK.md`, executable tools under `sdk/`,
and `--help` output. The older roadmap's furyasm, furyld and
furydis CLI names were proposals; this manual does not invent their
current standalone invocation or flags.

## Assembly source conventions

| Form | Meaning |
|:---|:---|
| `label:` | Name the current address |
| `; comment` | Ignore the rest of a source line |
| `ldi r0,0x600d` | Load an immediate 16-bit value |
| `ld r0,[r2],2` | Read a word two bytes from address pair R2:R3 |
| `label&65535`, `label>>16` | Split a global address into two words |
| `.section PRAM` | Executable code and constants |
| `.section DRAM` | Initialized shared data |
| `.section VRAM` | Preloaded display data or drawing commands |
| `.word 1,2,3`, `.byte 0,1` | Emit literal words or bytes |
| `.string "text\0"` | Emit a string with explicit NUL termination |
| `.org 0x200064` | Advance location to address (VRAM example) |
| `.incbin` | Include raw binary assets (see Prism chapter) |

Section placement and executable size are constrained by the ROM
loader, not just the total memory map. See the executable-format
chapter before adding large resources. Use the repository's own examples
for other directives and exact include syntax.

Keep the source, converted assets and build script under Git. Treat
the disk image and captures as derived outputs unless distributing a
release disk. For larger resources, package them as files rather than
preloading all assets. A documented example is:

~~~sh
python3 sdk/disk.py docs/video/panel.asm build/data.f32 \
  --raw LIGHT.LUT=build/guide-light.lut
~~~

The input LUT must exist. The guest must explicitly read it. See
the Prism chapter for the command that generates the table. Do not
rebuild a disk containing the only copy of a savegame.

## A practical edit-build-test loop

1. Edit the assembly source in VS Code; save all files.
2. Run the disk packer, treating diagnostics and nonzero exit status
   as build failures. Validate the disk.
3. Launch the new image or remount it in the Mac app. Do not assume
   a mounted image automatically reloads changed host bytes.
4. For tests write a distinctive result into a register or memory word,
   capture frames or audio, and retain the source revision and tick count.
5. Use FuryDbg for exact breakpoints, state and reproducibility; see
   the debugger chapter and the companion implementation plan.
6. Keep old known-good images and input recordings for regression tests.

## Quick rules that prevent most programming errors

- All pointers are byte addresses, represented by an even/odd register
  pair (low word in the even register).
- Use LPM/LPMB for code-space data; LD/ST for DRAM and word I/O.
  DMA transfers to/from dedicated video, audio and lookup memories.
- Device addresses can be global bus addresses or region-relative
  offsets; consult the relevant register before writing it.
- Initialize both words of a pointer, even when the upper word is zero.
- Give each core a nonoverlapping stack and explicitly assign shared
  RAM, DMA channels, buffers and event ownership.
- Publish a buffer only after DMA and other asynchronous device writes
  are complete. Wait for the recipient's reply before reusing it.
- Keep interrupts, CPU execution, DMA and scanout on their documented
  virtual-clock timeline. Avoid wall-clock based guest logic.
- Use INT 1 to exit a FuryOS program, not RET or a permanent HALT.

\clearpage
# Gemini-16 and system hardware {#system-reference}

## Meet the FM-16 {#sys-meet-the-fm-16}

In a typical game, one Gemini-16 core reads the controls. The other
calculates where the boat and waves should appear. A DMA channel moves
the results into video memory. Prism draws the next frame while Clover
plays the soundtrack. Each part of the machine has a job, and the program
decides when to hand over the results.



### At a glance {#sys-at-a-glance}

| Resource | What a program can use |
|:-------------------|:--------------------------------------------|
| Gemini-16 | Two 12 MHz cores, 16 registers each, 56 instructions |
| Communication | Two 32-word pipes, shared DRAM, atomic operations |
| Memory | 256 KiB each of program and data RAM, 32 KiB ROM |
| Transfers | Four DMA channels with independent descriptors |
| Prism | 1 MiB video RAM, 64 KiB lookup memory, 60 Hz |
| Clover | Four voices, 128 KiB audio RAM, 22,050 stereo frames/s |
| FuryDisk 32 | 32 MiB removable medium with 512-byte sectors |
| Input and expansion | Keyboard, mouse, two joysticks, four FuryLink ports |

Start with [a complete program](#sys-first), or turn to the [instruction
tables](#sys-isa) and [system registers](#sys-system). This edition covers the
revision 1 machine and FuryOS 0.1. Addresses and opcode IDs in tables
are hexadecimal. Counts and time intervals are decimal unless marked.

\clearpage

## Your first program {#sys-first}

The six complete programs are in `docs/system/examples/`. Start with
`hello.asm`. The loader puts the program and its
message in PRAM. The console draws the characters on the current
screen. A second software interrupt returns control to the monitor.

```asm
.section PRAM
ldi r12,MODEL&65535
ldi r13,MODEL>>16
ldi r10,greeting&65535
ldi r11,greeting>>16
int 0
int 1
greeting: .string "HELLO FROM GEMINI-16\n\0"
```

### Assemble and boot {#sys-assemble-and-boot}

Run these commands from the repository root with CMake, Python 3 and
a C++20 toolchain. Use a new filename for the disk.

```sh
cmake --preset release
cmake --build --preset release --parallel 4
python3 sdk/disk.py docs/system/examples/hello.asm build/Hello.f32
build/fm16 build/furyos.bin 51000000 --disk build/Hello.f32 \
  --frame build/hello.ppm
```

The last command runs 51 million master ticks and saves the screen.
In the Mac app, mount the disk and type `DISKLOAD` at the prompt.
Press Return. You should see the greeting, `READY.` and another prompt.
Enter `RUN` to repeat it. A cold boot with the disk inserted launches
the program automatically. Hold Shift during restart to stay in FuryOS.

### What the six instructions do {#sys-what-the-six-instructions-do}

R12:R13 holds the I/O base. R10:R11 points at the first character.
Each pair stores its low word first. The assembler knows `MODEL` from
the register registry. It resolves `greeting` from the label. The string
ends with an explicit line feed and zero byte.

`INT 0` prints through the ROM, using R8:R9 as its cursor. `INT 1`
ends the application. Use `HALT` only when a core should stay stopped.
A top-level `RET` would try to pop a return address the loader never pushed.

\clearpage

## Addressing the machine {#sys-addressing-the-machine}

The FM-16 has a 24-bit byte address space. A 16-bit word occupies
two bytes, least significant byte first. Align words and instructions to
even addresses. Byte operations can address either half of a word.

### Global memory map {#sys-global-memory-map}

| Bus range | Contents | How to reach it |
|:----------------|:-------------|:-------------------------------|
| 000000–03FFFF | PRAM | Fetch, LPM, LPMB. Loader DMA writes while unlocked |
| 100000–13FFFF | DRAM | Shared CPU data, stacks, atomics and DMA |
| 200000–2FFFFF | VRAM | Prism and DMA |
| 300000–31FFFF | ARAM | Clover and DMA |
| 320000–32FFFF | LUT | Prism combiner, indexed port and DMA |
| F00000–F07FFF | System ROM | Fetch, LPM, LPMB and DMA reads |
| F10000–F103FF | FuryLink | Four 256-byte slot windows |
| F20000–F200FF | System | Identity, core control, events and timers |
| F20100–F201FF | DMA | Four 32-byte channel blocks |
| F20200–F202FF | Storage | Disk command and FIFO registers |
| F20300–F203FF | Input | Joysticks, keyboard and mouse |
| F20400–F204FF | Prism | Video, drawing and overlay ports |
| F20500–F205FF | Clover | Global controls and four voice blocks |

Only defined registers within each window are usable. Ordinary CPU
data loads and stores address DRAM and word-wide I/O. Never probe holes
to discover hardware. Read the defined identification registers.

### One location, two ways to name it {#sys-one-location-two-ways-to-name-it}

Suppose a framebuffer begins 65,536 bytes into VRAM. Program Prism's
`BACK` and `BACK_H` with 0000 and 0001. Program a DMA destination
with 0000 and **0021**. Prism expects an offset from its own memory
base. DMA expects the global address 210000. The same distinction
applies to Clover sample offsets and the ARAM bus base 300000.

\clearpage

## Inside a Gemini-16 core {#sys-inside-a-gemini-16-core}

### Registers and pointers {#sys-registers-and-pointers}

Each core has its own R0–R15, program counter, flags, event mask and
pending state. R0 is an ordinary writable register. An address operand
names the even register in a pair. `[r4]` uses R4 as bits 0–15 and R5
as bits 16–31. Keep the upper eight bits zero. An optional displacement
is a signed **byte** count added without changing the pair.

```asm
ldi r4,0xfffe
ldi r5,0x10
ldi r0,0x1234
st r0,[r4]       ; 10FFFE gets 34, 10FFFF gets 12
ldb r1,[r4],1    ; R1 = 0012
st r0,[r4],2     ; address calculation carries to 110000
```

Arithmetic on one register wraps at 16 bits. To advance the pointer
itself, add to its low word and increment its high word if carry is set.
Use `LPM` or `LPMB` for constants embedded beside the instructions.

### Flags and comparisons {#sys-flags-and-comparisons}

| Bit | Name | Meaning |
|:----|:------|:------------------------------------------------|
| 0 | Z | Result is zero. CAS sets this on a match |
| 1 | N | Bit 15 of the result |
| 2 | C | Carry on addition, no borrow on subtraction, or pipe success |
| 3 | V | Signed overflow |
| 4 | IE | Hardware interrupt delivery enabled |

`CMP A,B` computes A minus B for flags alone. For unsigned numbers
use `JNC` for below and `JC` for greater than or equal. For signed
numbers use `JL` and `JGE`. For example, FFFF compared with 0001
is above it as an unsigned number and below it as a signed number.

A conditional branch reads the current flags. Loads and stores can
separate a compare from its branch. An intervening `INC` would replace
the comparison flags. Signed less-than uses N exclusive-or V so that
the comparison still works when subtraction overflows.

\clearpage

## The instruction set {#sys-isa}

### Encoding and notation {#sys-encoding-and-notation}

Each instruction begins with a 16-bit word. Some forms add one extension
word immediately after it. The six-bit opcode selects the operation.

| Bits | Field | Use |
|:------|:------|:-----------------------------------------------|
| 15–10 | Opcode | 00–37 are assigned |
| 9–6 | A | Usually the destination or first operand |
| 5–2 | B | Source, even address register or literal core number |
| 1–0 | M | 1 selects signed math or a memory displacement. Otherwise 0 |

Set unused fields to zero. An immediate, branch distance, event mask,
interrupt number or CAS replacement register occupies the extension.
For example, `LDI R3,0x1234` encodes as words 08C0 1234 and bytes
C0 08 34 12. `ADD R3,R2` encodes as 20C8. The assembler supplies field
bits and rejects misaligned branch destinations and odd address pairs.

### Moving data {#sys-moving-data}

In the tables, A and B stand for registers. W is instruction length in
words. The optional `,d` after a memory operand adds a signed extension
and changes W from 1 to 2. These operations preserve all flags.

| ID | Form | W | Result |
|:---|:-----------------|:---|:---------------------------------|
| 00 | `NOP` | 1 | Advance the PC |
| 01 | `MOV A,B` | 1 | Copy B into A |
| 02 | `LDI A,n` | 2 | Load the 16-bit immediate into A |
| 03 | `LD A,[B]` | 1+ | Read a data word into A |
| 04 | `ST A,[B]` | 1+ | Write A to a data word |
| 05 | `LDB A,[B]` | 1+ | Read and zero-extend a DRAM byte |
| 06 | `STB A,[B]` | 1+ | Write the low byte of A to DRAM |
| 07 | `LPM A,[B]` | 1+ | Read a PRAM or ROM word |
| 37 | `LPMB A,[B]` | 1+ | Read and zero-extend a program byte |

FuryASM accepts decimal, `0x` hexadecimal and expressions such as
`table&65535`. An immediate can range from -32768 to 65535. A signed
displacement ranges from -32768 to 32767.

\clearpage

### Arithmetic, logic and shifts {#sys-arithmetic-logic-and-shifts}

All instructions on this page occupy one word. Binary operations write
A and leave B alone unless both operands name the same register. CMP
and TEST leave both inputs alone. IE is unchanged.

| ID | Form | Operation |
|:---|:-----------------|:----------------------------------------|
| 08 | `ADD A,B` | A plus B |
| 09 | `SUB A,B` | A minus B |
| 0A | `MUL A,B` | Low word of the product |
| 0B | `DIV A,B` | Integer quotient |
| 0C | `MOD A,B` | Remainder |
| 0D | `NEG A` | Zero minus A |
| 0E | `INC A` | Add one |
| 0F | `DEC A` | Subtract one |
| 10 | `AND A,B` | Bitwise intersection |
| 11 | `OR A,B` | Bitwise union |
| 12 | `XOR A,B` | Bitwise exclusive-or |
| 13 | `NOT A` | Invert every bit |
| 14 | `SHL A,B` | Shift left, fill with zero |
| 15 | `SHR A,B` | Shift right, fill with zero |
| 16 | `SAR A,B` | Shift right, replicate the sign bit |
| 17 | `CMP A,B` | Set flags as for SUB |
| 18 | `TEST A,B` | Set flags as for AND |

**Arithmetic.** Addition and subtraction, including NEG, INC and DEC,
set Z, N, C and V. MUL, DIV and MOD are unsigned by default. Append
`.S` for signed operands. They set Z and N and normally clear C and V.
Unsigned product overflow sets C. Signed product overflow sets V.
Signed division truncates toward zero. The remainder follows the
dividend's sign. Dividing -32768 by -1 yields 8000 and sets V. A zero
divisor in DIV or MOD raises fault 3.

**Bits.** Logic operations and TEST set Z and N and clear C and V.
Shifts use B's low four bits. A count of zero preserves the operand and
flags, so a count of 16 also does nothing. Other counts update Z and N,
set C to the last bit shifted out and clear V.

\clearpage

### Branches, calls and the stack {#sys-branches-calls-and-the-stack}

Relative instructions take a label in FuryASM. The encoded displacement
is a signed count of words from the **next** PC. A branch at 001000
to 001000 has extension FFFE because its next PC is 001004.

| ID | Form | W | Action or condition |
|:---|:----------------|:---|:-----------------------------------|
| 19 | `JMP label` | 2 | Always branch |
| 1A | `JZ label` | 2 | Z set |
| 1B | `JNZ label` | 2 | Z clear |
| 1C | `JC label` | 2 | C set |
| 1D | `JNC label` | 2 | C clear |
| 1E | `JL label` | 2 | Signed less |
| 1F | `JG label` | 2 | Signed greater |
| 20 | `JLE label` | 2 | Signed less or equal |
| 21 | `JGE label` | 2 | Signed greater or equal |
| 22 | `CALL label` | 2 | Push next PC and branch |
| 23 | `RET` | 1 | Pop PC |
| 24 | `JMPR [B]` | 1 | Jump to the address in pair B |
| 25 | `CALLR [B]` | 1 | Push next PC and jump through pair B |
| 26 | `PUSH A` | 1 | Push one word |
| 27 | `POP A` | 1 | Pop one word into A |

All preserve flags. An indirect jump takes its destination directly from
the pair. There is no intervening memory read. Use it when a relative
branch cannot reach a distant routine.

**Stack layout.** R14:R15 points at the top word of a descending DRAM
stack. PUSH subtracts two before storing. POP advances the pair before
writing its result. CALL pushes the high PC word and then the low word.
At callee entry, `[r14]` holds the low return word and `[r14],2` the high.

**Assembly convention.** Pass arguments in R0–R5 and return a word in
R0 or a pair in R0:R1. Treat those six registers and flags as volatile.
Save any R6–R13 you change. Give each core a separate stack, with room
for calls and interrupt frames. FuryOS traps have their own conventions.

\clearpage

### Machine control and communication {#sys-machine-control-and-communication}

| ID | Form | W | Effect |
|:---|:-------------------|:---|:--------------------------------|
| 28 | `INT n` | 2 | Enter software vector 16 + n, n = 0–239 |
| 29 | `IRET` | 1 | Restore flags and PC |
| 2A | `DI` | 1 | Clear IE |
| 2B | `EI` | 1 | Set IE |
| 2C | `HALT` | 1 | Stop this core |
| 2D | `WAIT mask` | 2 | Wait for any selected pending bit |
| 2E | `COREID A` | 1 | Write 0 or 1 to A |
| 2F | `XCHG A,[B]` | 1+ | Exchange A with a DRAM word |
| 30 | `CAS A,[B],Rn` | 2 | Compare with A, replace with Rn on a match |
| 31 | `SIGNAL k,mask` | 2 | Latch mask on literal core k, 0 or 1 |
| 32 | `SEND A` | 1 | Queue A to the other core, wait for space |
| 33 | `RECV A` | 1 | Wait for a word, remove it into A |
| 34 | `TRYSEND A` | 1 | Send if possible, C indicates success |
| 35 | `TRYRECV A` | 1 | Receive if possible, C indicates success |
| 36 | `PIPESTAT A` | 1 | Incoming count low byte, outgoing count high |

XCHG takes the optional displacement. CAS uses its extension for the
replacement register number. Both return the old memory value in A.
CAS changes only Z, setting it if the store happened. XCHG preserves
flags. A failed TRY operation clears C and leaves the pipe and data
register unchanged. The blocking pipe operations preserve flags.

**A safe increment.** R2:R3 points to an aligned counter. On failure
CAS supplies the newer value in R0. Only a successful comparison writes.

```asm
ld r0,[r2]
retry:
mov r1,r0
inc r1
cas r0,[r2],r1
jnz retry
```

Keep the retry loop short. For a stream with one producer and one
consumer, the pipes already provide ordering and backpressure.


\clearpage

## The system controller {#sys-system}

Load R12 with zero and R13 with 242 (F2 hex). Then
`ld r0,[r12],CORE_STATUS-MODEL` reads the word at F2001A.
The table gives absolute addresses. R means read, W write and RW both.

### Identification and core control {#sys-identification-and-core-control}

| Address | Register | Access and meaning |
|:----------|:----------------|:------------------------------------|
| F20000 | `MODEL` | R, 4616 hex |
| F20002 | `REV` | R, revision 1 |
| F20004 | `LOCK` | R, 1 when PRAM is locked for execution |
| F20006 | `PROTECT` | W, ROM loader only. 0 unlocks, 1 locks |
| F20008 | `FAULT0` | R, Core 0 fault code |
| F2000A | `FAULT1` | R, Core 1 fault code |
| F2000C / 0E | `RTC`, `RTC_H` | R, virtual seconds, low then high |
| F20010 / 12 | `BOOT_PC`, `PC_H` | RW, Core 1 entry, low then high |
| F20014 / 16 | `BOOT_SP`, `SP_H` | RW, Core 1 initial SP |
| F20018 | `CORE_CTL` | W, 1 start, 2 halt, 3 reset |
| F2001A | `CORE_STATUS` | R, 1 while Core 1 runs or waits |

At power-on Core 0 fetches at F00000 with SP 140000 and flags clear.
Core 1 starts stopped. Only Core 0 writes the worker boot registers or
control. To start a worker, supply an executable even PC and an even
DRAM stack pointer. A stack may begin one byte past the last DRAM byte.
Write control last. Starting a running worker is an access fault.

**Halt versus reset.** Halt stops the worker. Start initializes the core
from its boot registers. Reset also clears both pipes and latches peer
reset on Core 0. A blocked receive still needs a word. Use a reset
interrupt or wait on both data and reset if a peer can disappear.

**Loader protection.** Only Core 0 executing in ROM with Core 1 stopped
can change protection. A pending DMA write to PRAM prevents relocking.
Fetching instructions from unlocked PRAM raises an address fault.

\clearpage

## Working with both cores {#sys-working-with-both-cores}

Each core has one outgoing FIFO and sees its peer's FIFO as incoming.
Each holds 32 words. Write a shared buffer first, then send its index.
Let the receiver send the index back before reusing the buffer. A DMA
producer must also wait for the transfer to finish before sending.

### A complete request and reply {#sys-worker}

Package `square.asm` like `hello.asm`. Core 0 sends 12.
Core 1 squares it and returns 144. The primary checks the reply and
prints the result. Interrupts and polling are unnecessary here.

```asm
.section PRAM
ldi r12,0
ldi r13,242
ldi r0,worker&65535
st r0,[r12],BOOT_PC-MODEL
ldi r0,worker>>16
st r0,[r12],PC_H-MODEL
ldi r0,0
st r0,[r12],BOOT_SP-MODEL
ldi r0,18                ; worker stack starts at 120000
st r0,[r12],SP_H-MODEL
ldi r0,1
st r0,[r12],CORE_CTL-MODEL
ldi r0,12
send r0
recv r7
ldi r1,144
cmp r7,r1
ldi r10,bad
jnz show
ldi r10,good
show:
ldi r11,0                ; both strings are below 010000
int 0
int 1
worker:
recv r0
mul r0,r0
send r0
halt
good: .string "12 SQUARED IS 144\n\0"
bad:  .string "CHECK THE REPLY\n\0"
```

Two cores can deadlock if both try to send more than 32 words before
receiving. Bound the outstanding work or use the TRY instructions.

\clearpage

## Events, interrupts and faults {#sys-events-interrupts-and-faults}

### Pending events {#sys-pending-events}

Each core has a pending word, an enable mask and an acknowledge port.
For Core 0 these are `PENDING0` at F20020, `MASK0` at F20022 and `ACK0`
at F20024. Add eight bytes for Core 1. Read pending, read or write the
mask, and write ones to ACK to clear selected latched events.

| Bit | Mask | Source |
|:----|:-----|:------------------------------------------------|
| 0 | 0001 | Incoming pipe contains data |
| 1 | 0002 | Outgoing pipe has room |
| 2 | 0004 | Conventional software signal |
| 3–6 | 0008–0040 | DMA channels 0–3, one bit per channel |
| 7 | 0080 | Frame boundary (VBLANK) |
| 8 | 0100 | Timer 0 or 1 |
| 9 | 0200 | Disk completion, error or media change |
| 10 | 0400 | Keyboard, joystick or mouse |
| 11 | 0800 | FuryLink |
| 12 | 1000 | Prism |
| 13 | 2000 | Clover |
| 14 | 4000 | Reserved for the synchronous fault vector |
| 15 | 8000 | Peer reset |

Device events latch on both cores. `SIGNAL 1,4` latches bit 2 only on
Core 1. ACK clears latched bits. A pipe condition stays pending while
true, and unread keys keep input pending. An enabled outgoing-space
interrupt can therefore fire continuously on an idle pipe.

### Waiting for the next frame {#sys-waiting-for-the-next-frame}

`WAIT` tests pending bits directly, even with IE clear. It leaves events
pending. Clear a stale frame before waiting for a **new** one.

```asm
ldi r0,128
st r0,[r12],ACK0-MODEL
wait 128
```

Use one owner for each event. If an interrupt handler clears the same
event that a WAIT is testing, the resumed WAIT may block again.

\clearpage

### Interrupt entry and return {#sys-interrupt-entry-and-return}

With IE set, the core chooses the lowest numbered eligible pending
bit at an instruction boundary. DMA also requires its channel IRQ enable.
An interrupt can preempt WAIT, SEND or RECV while blocked. The return
PC then points back to that instruction so it can retry.

The ROM vector table occupies F00100–F004FF. Entry n is a little-endian
absolute address at F00100 + 4n. Entries 0–15 are hardware vectors.
Software `INT n` uses entry 16 + n and saves the following PC. Neither
software interrupts nor synchronous faults require IE.

The processor pushes PC high, PC low and flags, then clears IE for the
handler. At entry SP points to flags, SP + 2 to PC low and SP + 4 to PC
high. A raw handler in a custom ROM finishes with `IRET`. A FuryOS
callback runs inside a ROM handler and finishes with **RET**.

### Application handlers {#sys-application-handlers}

Use `INT 2` with R0 equal to the hardware vector and R2:R3 pointing at
an even PRAM address. Address zero removes the handler. Install on the
core that will receive it. Vector 14 belongs to the ROM. Check R0 for
zero before enabling the MASK bit and executing EI.

The dispatcher supplies the vector in R0 and its bit mask in R1. It
restores R0–R5. Save any other registers you change. Service the device,
acknowledge the event and return promptly. Avoid blocking pipe writes
and file operations in an interrupt handler.

### Diagnosing faults {#sys-diagnosing-faults}

| Code | Meaning | First thing to inspect |
|:----|:----------------|:---------------------------------------|
| 1 | Illegal instruction | Opcode, unused bits, extension, INT range |
| 2 | Address or access | Alignment, mapped region, register direction, target PC |
| 3 | Division | Zero divisor in DIV or MOD |
| 4 | Stack | SP range, return PC and saved flags |

A fault saves the offending PC. Returning without correcting the cause
can repeat it. FuryOS stops the faulting core. A bad vector or an unusable
trap stack can also stop the core. Inspect FAULT0 and FAULT1 separately.

\clearpage

## Clocks and timers {#sys-clocks-and-timers}

At 24 million master ticks per second, a millisecond is 24,000 ticks.
A frame lasts 400,000 ticks. Each physical line takes 1,000. Clover
emits 22,050 stereo frames per second, averaging 367.5 per video frame.
Use its sample counter for audio scheduling instead of assuming every
display frame contains the same number of samples.

### Timer registers {#sys-timer-registers}

| Timer 0 | Timer 1 | Purpose |
|:---------|:---------|:------------------------------------------|
| F20030 | F20038 | `TIMER0` or `TIMER1`, period low word |
| F20032 | F2003A | `PERIOD_H0` or `PERIOD_H1`, period high word |
| F20034 | F2003C | `TIMER_CTL0` or `TIMER_CTL1`, bit 0 start, bit 1 periodic |
| F20036 | F2003E | `TIMER_STATUS0` or `TIMER_STATUS1`, bit 0 expired, write to clear |

Writing control loads the staged 32-bit period. Write zero to stop,
one for a single expiration or three for repeated expirations. Both
timers share event 8. Check both status words when both are in use.
Repeated expirations can coalesce into one pending bit.

### A complete one-millisecond delay {#sys-a-complete-one-millisecond-delay}

The program in `delay.asm` assumes exclusive use of the timer event and enters from
FuryOS with interrupts disabled. The status read distinguishes the
timer from a software signal using the same event bit.

```asm
.section PRAM
ldi r12,0
ldi r13,242
ldi r0,256
st r0,[r12],ACK0-MODEL
ldi r2,24000
ldi r3,0
ldi r0,3
int 4
wait 256
ld r7,[r12],TIMER_STATUS0-MODEL
int 1
```

`INT 4` function 1 returns virtual seconds since 1992-01-01 in R1:R2.
The clock starts at zero unless a boot-time replay event sets its base.

\clearpage

### A complete frame interrupt {#sys-a-complete-frame-interrupt}

A common mistake is to acknowledge VBLANK in a handler and then wait
for that very same VBLANK in the main program. Here the handler clears
the hardware event and signals a separate bit. The signal remains pending
even if the interrupt arrives between EI and WAIT.

```asm
.section PRAM
ldi r12,0
ldi r13,242
ldi r7,0xdead
ldi r0,7                 ; hardware vector for VBLANK
ldi r2,frame_irq
ldi r3,0
int 2
test r0,r0
jnz finish
ldi r0,132               ; clear frame and signal
st r0,[r12],ACK0-MODEL
ldi r0,128
st r0,[r12],MASK0-MODEL
ei
wait 4                   ; wake on the callback's signal
di
ldi r0,0
st r0,[r12],MASK0-MODEL
ldi r0,7
ldi r2,0
ldi r3,0
int 2                    ; remove the callback
ldi r7,0x600d
finish:
int 1
frame_irq:
st r1,[r12],ACK0-MODEL
signal 0,4
ret
```

Run `frame_irq.asm` as a boot program. On a normal launch, R7 reads 600D
after the first frame interrupt. If registration fails it reads DEAD.
The interrupt mask enables only VBLANK. The signal wakes WAIT without
dispatching another handler. R12:R13 stays fixed throughout this example.
If other code uses that pair, save it and load the I/O base inside the
handler, then restore it before RET.

\clearpage

## Timing a program {#sys-timing-a-program}

Core 0 uses even master ticks. Core 1 uses odd ticks. Each has 12 million
execution slots per second, or 200,000 per display frame. Stopping a
worker leaves its slots idle. A core fetches one instruction word per
slot and spends additional slots executing it.

### Counting slots {#sys-counting-slots}

| Instruction class | Fetch slots | Execution and additional work |
|:-------------------|:----------|:----------------------------------|
| NOP, MOV, ADD, logic, shifts | 1 | 1 execute slot |
| LDI, relative branch | 2 | 1 execute slot, taken or untaken |
| MUL | 1 | 4 execute slots |
| DIV, MOD | 1 | 16 execute slots |
| LPM, LPMB | 1 or 2 | 2 execute slots |
| Data loads and stores | 1 or 2 | 1 execute slot, then bus grant |
| CALL, CALLR, RET | 2, 1, 1 | 1 execute slot, two stack transfers |
| XCHG, CAS | 1 or 2 | 1 slot, read and possible write |
| INT | 2 | 1 slot, 2 vector reads, 3 stack writes |

A NOP fetched on tick 0 retires on tick 2. The next fetch starts on
tick 4. Counting from fetch to fetch avoids an off-by-one error when
estimating throughput. A loop of `ADD`, `DEC` and `JNZ` uses seven
slots per iteration, or 14 master ticks, without interrupts.

### Contention {#sys-contention}

A new data request becomes eligible on the following tick. Each memory
controller rotates priority after a grant. Successful CAS and XCHG reserve
the following DRAM slot for the write. Other controllers continue.
A failed CAS only reads. Stack words move in separate transactions.

Prism reserves VRAM bandwidth for scanout before normal traffic. Its
combiner can hold the LUT. Clover reserves audio memory for sample
reads and effect writes. A slow device can stall one side of a DMA
channel while an unrelated channel continues. Measure elapsed ticks
when an operation touches memory shared with a device.


\clearpage

## Direct memory access {#sys-dma}

Each channel moves data independently through a 16-byte buffer. Use a
channel to transfer data between memory regions or stream through a
supported device port. Reserve the channel until its operation finishes.

### Channel registers {#sys-channel-registers}

The base addresses of channels 0–3 are F20100, F20120, F20140 and
F20160. Substitute the channel number for the zero in each symbol.

| Offset | Channel 0 symbols | Use |
|:-------|:------------------------|:--------------------------------|
| 00, 02 | `D0_SRC`, `D0_SRC_H` | Source bus address |
| 04, 06 | `D0_DST`, `D0_DST_H` | Destination bus address |
| 08, 0A | `D0_LEN`, `D0_LEN_H` | Length in bytes. Words require even length |
| 0C | `D0_CTRL` | Descriptor options and command |
| 0E | `D0_STATUS` | Bit 0 busy, 1 done, 2 error |
| 10, 12 | `D0_LEFT`, `D0_LEFT_H` | Bytes still to commit |
| 14 | `D0_ERR` | 0 success, 1 descriptor, 2 abort, 3 endpoint lost |

### Control word {#sys-control-word}

| Bits | Meaning |
|:------|:-----------------------------------------------------------|
| 0 | Start an idle channel using the staged fields |
| 1 | Abort, takes precedence over start |
| 2 | 0 byte units, 1 word units |
| 3–4 | Source step, 0 increment, 1 fixed, 2 decrement |
| 5–6 | Destination step, same encoding |
| 7 | Permit interrupt delivery for this channel |
| 8–11 | Reserved, write zero |
| 12–15 | Activity icon selection, zero hides it |

Step code 3 is invalid. Increment and decrement move one transfer unit.
Both addresses and the count must be even for words. A range must stay
inside one controller. A zero length completes immediately. Clear sticky
done and error bits with a write of 6 before starting another transfer.
ACK the CPU event separately. Staging registers retain programmed values.
Read LEFT to track progress.

\clearpage

### A complete DMA round trip {#sys-a-complete-dma-round-trip}

This program copies four words from DRAM to VRAM at 280000 and back
to another DRAM location. It uses channel 2 and waits for event bit 5.
Use `roundtrip.asm`. After the program exits, inspect R7 for 600D
on success or DEAD on failure. The console leaves this video area unused.

```asm
.section PRAM
ldi r12,0
ldi r13,242
ldi r7,0xdead
ldi r0,0
st r0,[r12],D2_LEN_H-MODEL
st r0,[r12],D2_SRC-MODEL
st r0,[r12],D2_DST-MODEL
ldi r0,8
st r0,[r12],D2_LEN-MODEL
ldi r2,16
ldi r3,40
call copy_words
jnz finish
ldi r0,8
st r0,[r12],D2_DST-MODEL
ldi r2,40
ldi r3,16
call copy_words
jnz finish
ldi r2,0
ldi r3,16
ld r7,[r2],14
finish:
int 1
copy_words:
st r2,[r12],D2_SRC_H-MODEL
st r3,[r12],D2_DST_H-MODEL
ldi r0,6
st r0,[r12],D2_STATUS-MODEL
ldi r0,32
st r0,[r12],ACK0-MODEL
ldi r0,5
st r0,[r12],D2_CTRL-MODEL
wait 32
ld r0,[r12],D2_ERR-MODEL
test r0,r0
ret
.section DRAM
.word 1,2,3,0x600d
```

\clearpage

### Choosing endpoints {#sys-choosing-endpoints}

| Source or destination | DMA access |
|:---------------------|:-------------------------------------------|
| DRAM, VRAM, ARAM, LUT | Read or write in byte or word units |
| ROM | Read only. Useful for fixed-source fills |
| PRAM | Loader writes while unlocked. No DMA source reads |
| Prism | COLOR, LUT_DATA, CUR_DATA, CUR_COLOR, ICON_DATA and ICON_COLOR |
| Clover | X_DATA, using X_INDEX to select the first field |
| FuryLink | IN as source and, on a loopback, OUT as destination |
| Disk | FIFO on the disk controller's selected channel |

Port addresses must be fixed and transfers word-wide. Set the device's
index before starting the channel. The port may advance its internal
index even though its bus address stays fixed. Keep other writers away
from both the index and data port until completion.

### Useful control values {#sys-useful-control-values}

| Hex | Operation |
|:------|:---------------------------------------------------------|
| 0001 | Forward byte copy |
| 0005 | Forward word copy |
| 0009 | Repeat one byte from a fixed source |
| 000D | Repeat a word or read a word stream from a fixed port |
| 0025 | Send successive words to a fixed destination port |
| 0055 | Backward word copy, starting at the last word of each range |
| 0085 | Forward word copy with interrupt delivery enabled |

To fill a page with a 16-bit color, put the color in an aligned DRAM word
and use 000D. To upload a 256-entry palette, set PAL to zero and send
512 bytes to COLOR with 0025. A LUT transfer can stall while Prism
holds the combiner. A FuryLink transfer can wait indefinitely for input.
Keep an abort path for a disconnected or silent producer.

**Ownership rule.** The transfer buffer allows reads to run ahead of
writes. Wait for completion before recycling the source or publishing the
destination. Use separate buffers for overlapping production and playback.
An abort cannot undo bytes already committed.

\clearpage

## FuryDisk 32 {#sys-furydisk-32}

A disk has 65,536 sectors numbered 0–65535. The controller transfers
512 bytes per sector at 524,288 bytes/s. A first or nonsequential access
adds 720,000 master ticks (30 ms). Sequential reads are particularly
valuable for streamed music and animation.

### Disk registers {#sys-disk-registers}

| Address | Name | Meaning |
|:----------|:------------------|:----------------------------------|
| F20200 | `MEDIA` | Bit 0 present, bit 1 writable |
| F20202 | `LBA` | First sector |
| F20204 / 06 | `SECTORS`, high | 32-bit sector count |
| F20208 / 0A | `TARGET`, high | Global memory address |
| F2020C | `DISK` | Command below, icon in bits 12–15 |
| F2020E | `DISK_STATUS` | 1 busy, 2 complete, 4 error |
| F20210 | `FIFO` | DMA data endpoint |
| F20212 | `DISK_ERR` | 1 invalid, 2 aborted, 3 removed, 4 busy |
| F20214 | `CHANNEL` | DMA channel 0–3 |
| F20216 | `MEDIA_GEN` | Insertion or removal generation |
| F20218 | `FIFO_STATUS` | Bits 0–8 word count, bit 14 readable, bit 15 writable |

### Issuing a transfer {#sys-issuing-a-transfer}

1. Check MEDIA, save MEDIA_GEN and choose an idle channel. Check that
   the disk is idle. Serialize disk access between the cores.
2. Write CHANNEL, LBA, SECTORS and SECTORS_H. Count must be positive
   and fit before the end of the disk.
3. Set TARGET and TARGET_H to an even memory address. Write 1 to DISK
   to read or 2 to write. Add 1000 hex for the rotating disk icon.
4. Check DISK_STATUS, DISK_ERR and the saved generation. Event 9 also
   reports a media change. Command 3 aborts an active transfer.

Commands 4 and 5 read and write using a prepared descriptor. Use FIFO
as the fixed source or destination, respectively, with control 000C or
0024 hex. Leave start and abort clear. The disk controller starts DMA.
Set length to sector count times 512. Disk writes advance LEFT only
after each sector commits. Leave media mounted until completion.

\clearpage

## FuryOS and storage formats {#sys-furyos-and-storage-formats}

### Launching a file {#sys-launching-a-file}

`DISKLOAD` starts the root BOOT.EXE. `RUN NAME` starts a file in the
working directory. `RUN` reopens the last successful launch on the same
disk insertion, restoring its declared segments. Other memory may retain
earlier data. `RESET` clears the monitor screen. `HELP FILES` lists file
commands. Use `DIR`, `CD`, `TYPE`, `COPY`, `REN` and `MD` to work with
files. `DEL NAME YES` deletes a resource. `FORMAT YES` rebuilds filesystem
metadata and loses access to existing files. Test on disposable copies.

### The executable {#sys-the-executable}

An FM16 version 1 image contains 2–127 whole sectors. The first sector
holds a 32-byte header and up to 20 descriptors of 24 bytes. Fields are
little-endian. Offsets below are hexadecimal and relative to the record.

| Offset | Header | Segment descriptor |
|:------|:--------------------------|:-----------------------------|
| 00 | Four ASCII bytes FM16 | Type byte, flag byte, two zero bytes |
| 04 | Version 1 and size 32, u16 each | Region-relative byte offset |
| 08 | Entry PC, u32 | Source file byte offset |
| 0C | Initial SP, u32 | Stored byte count |
| 10 | Count and flags, u16 each | Resident byte count |
| 14 | Table offset 32, u32 | Reserved zero |
| 18 | File size in bytes, u32 | Outside descriptor |
| 1C | Reserved zero | Outside descriptor |

Header flags are zero. Region IDs 0–4 select PRAM, DRAM, VRAM,
ARAM and LUT. Descriptor flag 1 requests zero-fill with stored size zero.
Otherwise stored and resident sizes match. Keep destination and stored
ranges sorted and disjoint. Payload starts at or beyond byte 512.
The entry must name an aligned word of stored PRAM. The default stack
is 140000. Preload DRAM only in its first 64 KiB.

### Memory to reserve {#sys-memory-to-reserve}

Keep 13FC80–13FEFF available to FuryOS. A stack at 140000 has 256
bytes above this area. Place a deeper stack below it. File services use
120000–1297FF and DMA 1. INT 0 uses DMA 0. Check both stacks and
all active buffers before giving a worker a new task.

\clearpage

### ROM service directory {#sys-rom-service-directory}

| Instruction | Interface |
|:------------|:--------------------------------------------------|
| `INT 0` | Print a NUL-terminated PRAM or ROM string at R10:R11. R12:R13 = F20000. Keep cursor R8:R9. R0–R7 are scratch |
| `INT 1` | Return Core 0 to the monitor or reload the desktop after an INT 5 launch. On Core 1 stop the worker |
| `INT 2` | Install a per-core interrupt callback, preserving R1–R13 |
| `INT 3` | Core 0 file operation selected by R0 |
| `INT 4` | Core 0 hardware function selected by R0 |
| `INT 5` | [Single-tasking launch and return](FuryDesk_Plan.md#int-5-version-1) on Core 0. Probe first. Earlier ROMs return FFFF |
| `INT 6` through `INT 239` | Unsupported, R0 returns FFFF |

INT 3 and INT 4 preserve R3–R13. R0 returns 0 on success or 1 for
failure. INT 3 can also return 2 for busy. Check only the low status
byte for metadata. The table uses decimal function numbers.

| R0 | INT 3 file call | INT 4 hardware call |
|:---|:---------------------------|:-------------------------------|
| 0 | Open name at R2:R3 | MEDIA in R1, disk status in R2 |
| 1 | Read to R2:R3, R4 bytes | RTC seconds in R1:R2 |
| 2 | Write from R2:R3, R4 bytes | Slot R2 returns ID in R1, caps in R2 |
| 3 | Seek absolute position R2:R3 | Timer 0 one-shot for R2:R3 ticks |
| 4 | Close | DMA 2 copy R2:R3 to R4:R5, R6:R7 bytes |
| 5 | Begin aligned 512-byte read | Set display mode from R2 |
| 6 | Poll asynchronous read | Release voices, set MASTER from R2 |
| 7 | Create name at R2:R3, R4 bytes | Dequeue a key into R1 |
| 8 | Read timestamp and flags | Unassigned |

**File calls.** One file can be open. Use uppercase NUL-terminated names,
at most 12 characters. Names and synchronous buffers reside in the first
64 KiB of DRAM. Open and create return length in R1:R2. Reads, writes
and seeks return position in R1:R2. Writes stay within the allocated
length. For asynchronous reads set R4 to 512, use an even destination
in one bank of low DRAM, VRAM, ARAM or LUT, and poll until complete.
Metadata returns seconds in R1:R2 and flags in R0's high byte.

\clearpage

### A complete file read {#sys-a-complete-file-read}

The program in `readboot.asm` reads the first four bytes of its own boot file. It expects
the letters FM followed by 16. The little-endian words are 4D46 and
3631. Build it as the disk's BOOT.EXE using the same procedure as the
greeting. R7 returns 600D on a match or DEAD on error.

```asm
.section PRAM
ldi r7,0xdead
ldi r2,0
ldi r3,16
ldi r0,0
int 3
test r0,r0
jnz finish
ldi r2,32
ldi r3,16
ldi r4,4
ldi r0,1
int 3
test r0,r0
jnz finish
ldi r0,4
int 3
test r0,r0
jnz finish
ldi r2,32
ldi r3,16
ld r0,[r2]
ldi r1,0x4d46
cmp r0,r1
jnz finish
ld r0,[r2],2
ldi r1,0x3631
cmp r0,r1
jnz finish
ldi r7,0x600d
finish:
int 1
.section DRAM
.string "BOOT.EXE\0"
```

The name stays at 100000. The read goes to 100020. Reload R2 before
each use because R1:R2 also carries the result. INT 1 ends the session
on an error path. A continuing application should close the file before
opening another and handle media changes explicitly.


\clearpage

### FuryFS on disk {#sys-furyfs-on-disk}

The first sector contains the superblock. All multiple-byte fields use
little-endian order. Use the public file calls when possible. Raw disk
code must also handle allocation, partial sectors and removal.

| Offset | Size | Superblock value |
|:-------|:-----|:-----------------------------------------------|
| 00 | 8 | ASCII FURYFS1 followed by a zero byte |
| 08 | 2 | Version 1 |
| 0A | 2 | 512 bytes per sector |
| 0C | 4 | 65,536 sectors |
| 10 | 2 | First allocation table sector, 1 |
| 12 | 2 | Allocation table length, 64 sectors |
| 14 | 2 | Root cluster, 2 |
| 16 | 2 | First data sector, 68 |

A cluster holds four sectors. Cluster n begins at sector 60 + 4n.
Valid numbers run from 2 through 16368. The allocation table stores
one word per cluster. Entries 0 and 1 contain FFFE. A zero link means
free space. FFFF terminates a chain. The SDK boot area begins at cluster
3, sector 72. Ordinary resource allocation starts at cluster 35, sector
200. Follow links to find the next cluster of a fragmented file.

**Directory records.** Each cluster holds 64 records of 32 bytes.
An empty record contains zeros. A child directory starts with a `..`
record pointing to its parent's first cluster. Directory length is 2048
even when additional pages are linked through the allocation table.

| Offset | Size | Record contents |
|:-------|:-----|:------------------------------------------------|
| 00 | 12 | Uppercase ASCII name including extension, NUL padded |
| 0C | 1 | Bit 0 directory, 1 read-only, 2 hidden |
| 0D | 1 | Reserved zero |
| 0E | 2 | First cluster |
| 10 | 4 | Length in bytes |
| 14 | 4 | Timestamp in virtual seconds from 1992-01-01 |
| 18 | 8 | Reserved zeros |

Run `python3 sdk/furydisk.py check --tree work.f32` before editing an
unfamiliar image. The checker detects cycles, shared clusters and lost
allocations. Keep a backup. The filesystem has no journal.

\clearpage

## Reading input {#sys-reading-input}

The controller supplies both events and current state. Use an event to
open a menu once. Use held state to move a character every frame.

| Address | Register | Reading or writing the word |
|:---------|:------------------|:----------------------------------|
| F20300 | `JOY` | First joystick state |
| F20302 | `JOY2` | Second joystick state |
| F20304 | `KEY` | Remove one key event. Zero means empty |
| F20306 | `KEYS` | Number of pending events, up to 64 |
| F20308 | `KEY_INDEX` | Select a nine-bit key code |
| F2030A | `KEY_DOWN` | 1 while the selected key is held |
| F2030C / 0E | `MX`, `MY` | Absolute position, 0–639 and 0–399 |
| F20310 | `BUTTONS` | Bits 0, 1 and 2 for left, right and middle |
| F20312 / 14 | `DX`, `DY` | Signed accumulated motion. Each read clears that axis |
| F20316 | `KEY_OVERFLOW` | Sticky lost-event flag, write to clear |

**Keyboard.** KEY bit 15 marks release. Codes include uppercase ASCII,
Return 13, Backspace 8 and Escape 27. Right, left, down and up are
335–338 respectively. Control, Shift and Option are 480–482. The most
recent eligible key repeats after half a second and every 50 ms thereafter.
Drain the queue before acknowledging input. An overflow can lose a
release event. Resynchronize from KEY_DOWN.

**Joystick.** Bits 0–3 are up, down, left and right. Bits 4–7 select
actions A–D. Combine direction bits for diagonals. The Mac keypad uses
the eight outer digits for direction and 0, 5, decimal and Enter for
actions. The Hardware menu can redirect the keypad to joystick 2.

**Mouse.** A 320 by 200 program divides absolute coordinates by two.
Read each motion register once per update and share the saved values.
The next reader would otherwise see zero.

```asm
ld r0,[r12],JOY-MODEL
ldi r1,16
test r0,r1
jz no_fire           ; branch if action A is up
```

\clearpage

## FuryLink expansion {#sys-furylink-expansion}

Slot numbers are 0–3 in code and 1–4 in the Mac menus. Slot n begins
at F10000 + 256n. Read ID before touching device-specific registers.
The current devices are a loopback and the Mono Sampler.

| Offset | Name | Meaning |
|:------|:----------|:------------------------------------------------|
| 00 | ID | FFFF absent, 1 loopback, 2 sampler |
| 02 | MAKER | 4616 for both built-in profiles |
| 04 | VER | Device revision |
| 06 | CAPS | Capability word |
| 08 | STATUS | Queue count plus device flags |
| 0A | CTRL | Loopback latch or sampler mode |
| 0C | CMD | Write 1 to flush queued data and clear IRQ state |
| 0E | IN | Receive one word |
| 10 | OUT | Send one loopback word |
| 12 | SIZE | Queue capacity in words |
| 14 | IRQ | Latched causes, write ones to clear |
| 16 | MASK | Enable corresponding causes, initially 000F |
| 18 | DMA | Bit 0 permits receive, bit 1 transmit, initially 3 |
| 20 | PEAK | Sampler peak since last read, clears on read |

IRQ bits 0–3 indicate data arrival, consumption, overflow and a presence
change. Use event 11 to wake the CPU, check the slots and acknowledge
the CPU event separately. Recheck ID if a transfer fails. Removing a
device terminates its active DMA transfers with endpoint error 3.

**Loopback.** An OUT write places a word in the 16-word FIFO. IN
removes the oldest word. An empty read or full write stalls. During
development, send a known word to an empty loopback and read it back
before connecting DMA. Poll STATUS first if the producer can stop.

**Mono Sampler.** Revision 2 uses CTRL values 0 off, 1 record and
2 monitor. A mode change clears buffered audio. STATUS bit 14 means
active and bit 15 indicates overflow. IN packs two successive signed
8-bit samples, earlier sample in the low byte. For one second of mono
audio use a fixed word source and 22,050 bytes. Monitor mode keeps
recent audio when full. Record mode reports dropped input. Install and
select an input explicitly in the Mac app before recording.

\clearpage

## Prism and Clover in a program {#sys-prism-and-clover-in-a-program}

### Plan the display {#sys-plan-the-display}

Prism scans 640 by 400 physical pixels at 60 Hz. Modes 0–2 double each
logical pixel horizontally and vertically. These sizes assume tight rows.

| Modes | Format | 320 by 200 bytes | 640 by 400 bytes |
|:------|:---------------|-----------------:|------------------:|
| 0, 3 | Indexed4 | 32,000 | 128,000 |
| 1, 4 | Indexed8 | 64,000 | 256,000 |
| 2, 5 | RGB565 | 128,000 | 512,000 |

Select MODE at F20400. Write the visible page offset to FRONT and
FRONT_H at F20402 and F20404, high word last. STRIDE at F20412
selects the row pitch in bytes. Zero selects tight rows. PAL at F20420
selects a palette entry. COLOR at F20422 transfers RGB565 and advances.

For double buffering, render into a hidden page. Finish all writes,
set BACK and BACK_H at F20406 and F20408, then write 1 to FLIP at
F2040A. This captures the offset. Wait for the frame boundary and
confirm FLIP has cleared before recycling the old page. LINE at F2040C
reports the physical scanline. SCAN at F2040E selects a line event.

### Hand work to the drawing engine {#sys-hand-work-to-the-drawing-engine}

Place a command list in VRAM. Write its byte offset to LIST and LIST_H
at F20440 and F20442 and its **word count** to WORDS at F20444.
Write 1 to SUBMIT at F20446. GPU at F20448 reads 1 busy, 2 done
or 4 invalid. Check VIDEO_ERR at F20410. Keep the list and source
data stable until completion.

Drawing operations address bytes. A 40-pixel RGB565 span occupies
80 bytes. Two tightly packed 640 by 400 RGB565 pages leave only
24,576 bytes of VRAM for everything else. Switching to indexed8 leaves
536,576 bytes, enough for much larger tile and sprite sets.

The [Prism reference](#prism-reference) covers command
records, sprites, tilemaps, raster effects, lookup tables, cursor and
activity overlays. Its complete examples build with the same disk tool.

\clearpage

### Schedule the sound {#sys-schedule-the-sound}

Clover mixes four voices. Each can synthesize a tone or play signed
8-bit PCM. Move sample data into ARAM before triggering playback.
For example, a sample uploaded to bus address 301000 starts at offset
001000 in Clover. End points one byte beyond the last sample.

| Address | Register or block | Use |
|:---------|:-------------------|:---------------------------------|
| F20500 | `MASTER` | Overall volume, 0–255 |
| F20502 / 04 | `SAMPLES`, high | Free-running output frame count |
| F20506 / 08 | `SEQ`, high | Sequence offset in ARAM |
| F2050A | `PLAY` | Sequence playback control |
| F2050C | `SOUND_ERR` | Check after configuration or playback errors |
| F2050E | `OUTPUT_MODE` | Post-DAC filter selection |
| F20510 / 12 | `X_INDEX`, `X_DATA` | Indexed synthesis and effect parameters |
| F20540 | Voice 0 | First 48-byte voice block |
| F20570 | Voice 1 | Second voice block |
| F205A0 | Voice 2 | Third voice block |
| F205D0 | Voice 3 | Fourth voice block |

**Triggering a note.** Program oscillator frequencies in sixteenths of
a hertz. A4 at 440 Hz uses 7040. Configure waveform, mix, pan,
envelopes and level before writing the voice GATE. Bit 0 starts a note
and resets phase. Bit 1 releases it. For PCM, bit 2 selects samples,
bit 3 loops, bit 4 interpolates and RATE 4096 gives normal speed.

**Reading a running counter.** Read the high word, then low, then
high again. Repeat if the high words differ. This avoids combining
a low word after rollover with the previous high word.

```asm
again:
ld r3,[r12],SAMPLES_H-MODEL
ld r2,[r12],SAMPLES-MODEL
ld r0,[r12],SAMPLES_H-MODEL
cmp r0,r3
jnz again
```

Reserve separate ARAM ranges for PCM, scores and delay history.
The [Clover reference](#clover-reference) gives complete
patches, sequencer instructions, voice layouts and effect memory sizes.

\clearpage

## Inspecting a running system {#sys-inspecting-a-running-system}

Use the Mac Debug menu to pause, inspect the cores and devices, and
step one core. The other core and devices continue to advance during a
step. For a reproducible test, run the same disk with FuryDbg from the
repository root.

```sh
build/furydbg build/furyos.bin --disk build/Diagnostics.f32
```

Enter one command per line. Commands return JSON. Use a new filename
for the snapshot and load only trusted local state files.

```text
until 0 0 50000000
state
save build/diagnostic-start.fmstate
profile 1000000
hash
restore build/diagnostic-start.fmstate
run 1000000
hash
quit
```

The first stop is just before Core 0 fetches at PRAM address zero.
The two checksums should agree. Profiling reports activity over the
same virtual interval as run. A snapshot includes memory, device queues,
disk state and in-flight transfers. Restore checks format, checksum,
ROM and any mounted disk.

### When something goes wrong {#sys-when-something-goes-wrong}

| Symptom | Check first |
|:---------------------|:--------------------------------------------|
| Monitor never returns | Core 0 HALT, a blocked pipe, missing event or fatal fault |
| Worker never starts | Entry and SP pairs, CORE_STATUS and FAULT1 |
| DMA stays busy | Fixed port direction, device readiness, channel ownership |
| Wrong page appears | Global address versus VRAM offset, pitch and FLIP |
| First interrupt repeats | Live pipe level, unread keys or missing ACK |
| Second run differs | Uninitialized RAM, old file data and external input |

Use `when 0 7 0x600d 50000000` to catch the diagnostic result,
`watch 0x100000 50000` to stop on a changed byte, or `peek 0x100000 16`
to read memory without touching device ports. A bounded command can
report `limit` when the condition never occurs.

\clearpage

### Record and reproduce an input sequence {#sys-record-and-reproduce-an-input-sequence}

In the Mac Debug menu, choose **Restart and Record Controls** and
select a new file. Choose **Stop and Save Controls** when finished.
Replay with the original disk, permissions and output filter. Disk
swaps and live microphone data are outside the Mac control log.

```sh
build/fm16 build/furyos.bin 54400000 --disk build/Orbit.f32 \
  --replay demos/orbit.events --frame build/orbit.ppm
```

Rows use decimal master ticks in nondecreasing order. Events at a shared
tick retain file order. These are examples of the accepted forms.

| Row | Effect |
|:------------------------|:----------------------------------------|
| `0 clock 10 0` | Start virtual time ten seconds after the epoch |
| `0 link 2 1` | Install a loopback in zero-based slot 2 |
| `0 sampler 1 1` | Install the synthetic sampler in slot 1 |
| `46000000 key 65 1` | Press A |
| `46200000 key 65 0` | Release A |
| `46400000 mouse 4 -2 1` | Move right four and up two, left button held |
| `46800000 joy 0 24` | First joystick right and action A |
| `47000000 pcm 1 255` | Supply one byte to an active sampler |

### Where to go next {#sys-where-to-go-next}

- **Machine diagnostics.** Boot `build/Diagnostics.f32`. The native
  checks report 600D in R7 on success or DEAD on failure. Use `RUN`
  to repeat them without another startup.
- **Performance.** Boot `build/benchmark/disk.f32` to measure six
  intervals with the sample counter. Compare the same tick window and
  input sequence between runs.
- **A complete application.** Study `demos/tidepool/main.asm` for
  frame scheduling, asset streaming and worker synchronization.
- **Reference material.** See the FuryOS reference (`docs/FuryOS.md`),
  SDK guide (`docs/FurySDK.md`) and generated register list (`docs/Reference.md`).
  The emulator and assembler share `spec/contract.py`. Check it before
  assigning names or encoding instructions by hand.

\clearpage

# Prism video processor {#prism-reference}

## Meet Prism {#prism-meet-prism}

A typical scene takes one framebuffer, a repeating tile, two sprites and
a table of instructions for each display line. The triangles are drawn once.
Prism makes the floor recede into the distance by changing the scale of
the tile as it reads each line. Neither CPU needs to keep drawing.



Start with [your first picture](#prism-first) to draw on a hidden page and
show it at the next frame boundary. Try [the beacon](#prism-beacon) to animate
a sprite by changing one palette entry. For a specific register or
operation, go to the [register map](#prism-registers) or [command layouts](#prism-commands).

### At a glance {#prism-at-a-glance}

| Resource | Capacity or behavior |
|:------------------|:-----------------------------------------------|
| Physical display | 640 by 400 at 60 Hz. Low resolution doubles each axis. |
| Video memory | 1 MiB for pixels, graphics data, tables and commands |
| Color | Indexed4, indexed8 or RGB565. One shared application palette of 256 colors. |
| Layers | Two tilemaps and 64 sprites, independent of framebuffer format |
| Combiner | 64 KiB of dedicated, programmable lookup memory |
| System overlay | Four activity slots and one 16 by 16 hardware cursor |
| Timing | 24 million ticks per second, 1,000 ticks per physical line |

\clearpage

### How a picture reaches the screen {#prism-how-a-picture-reaches-the-screen}

Prism has two jobs that run concurrently. The **drawing engine** reads
a command list and writes VRAM. The **display controller** reads VRAM
at the start of each physical line and produces the picture. Drawing a
triangle changes memory. Showing a sprite leaves the pixels underneath
intact. Moving it requires changing its descriptor, with no background
repair.

~~~text
Gemini-16  -->  registers       DRAM or disk  -->  DMA
                    |                               |
                    v                               v
              drawing engine  <--------------->   VRAM
                    |                               |
             combiner SRAM                   line snapshot
                                                    |
                              raster commands and palette
                                                    |
                                    framebuffer + layers
                                                    |
                                  indicators, then cursor
                                                    |
                                             640 by 400
~~~

A double-buffered program uses two pages. Draw into the hidden one while the
visible one is scanned. Let the hardware scroll scenery and position
objects. Use a line table for changes that must happen at a precise
vertical position, even if both cores are waiting.

### Three units to keep separate {#prism-three-units-to-keep-separate}

* **Bus addresses** select a region for DMA. VRAM spans `0x200000`
  through `0x2FFFFF`. Combiner SRAM spans `0x320000` through `0x32FFFF`.
  Ordinary CPU loads and stores cannot directly access either region.
* **VRAM offsets** start at zero. For the byte at bus address `0x250000`,
  give Prism `0x50000`, split into low word 0 and high word 5. DMA needs
  low word 0 and high word `0x25`. All offset pairs in this guide put
  the low word first.
* **Coordinates** are logical pixels for sprites and maps, physical pixels
  for overlays, and byte columns for drawing commands. Rows advance
  downward. The upper left is (0, 0).

FuryASM labels in `.section VRAM` are bus addresses. Subtract
`0x200000` before splitting one into Prism words. Masking the low word
alone works only when you also supply the correct high offset word.

\clearpage

## Your first picture {#prism-first}

### Build and boot the examples {#prism-build-and-boot-the-examples}

From the repository root, build the emulator and ROM. The two source
files are beside this guide. The listings below also work when saved under
the indicated names. Each creates a normal FuryOS boot disk.

~~~sh
cmake --preset release
cmake --build --preset release --parallel 4
python3 sdk/disk.py docs/video/panel.asm build/panel.f32
python3 sdk/disk.py docs/video/beacon.asm build/beacon.f32
build/fm16 build/furyos.bin 60000000 \
  --disk build/panel.f32 --frame build/panel.ppm
build/fm16 build/furyos.bin 60000000 \
  --disk build/beacon.f32 --frame build/beacon.ppm
~~~

These runs include the firmware startup and capture one frame after
2.5 emulated seconds. Look for `fault 0`. Open the PPM files in an image
viewer, or mount an example disk in the Mac emulator and restart to watch
it run. The first program halts with R7 equal to `600d` on success or
`dead` on a drawing error. The second stays in a frame loop.

### Draw a panel on a hidden page {#prism-draw-a-panel-on-a-hidden-page}

In `panel.asm` the ROM installs a list at offset zero. The destination
begins at `0x50000`, above the boot screen. Mode 1 makes one byte equal
one logical pixel. A fill clears the page, a rectangle paints 160 by 100
pixels cyan, and a white line joins its lower left and upper right corners.

R12:R13 holds the bus address `MODEL`, or `0xF20000`. The low word is
in R12. The assembler resolves `GPU-MODEL` to the byte displacement
`0x448`. Use word instructions for these registers. An unsupported
access can fault the CPU.

The first `LDI R0,1` before submission also supplies the comparison
value for BUSY, the display mode and the flip request. The code assumes
a normal cold FuryOS boot with default stride, raster and layer counts.
Explicitly disable inherited layers when taking over from another program.

\clearpage

**Complete listing — `panel.asm`**

~~~{=latex}
\begingroup\small\setlength{\baselineskip}{10.7pt}
~~~

~~~text
.section PRAM
ldi r12,0
ldi r13,MODEL>>16
ldi r0,0
st r0,[r12],CURSOR-MODEL
st r0,[r12],PAL-MODEL
st r0,[r12],LIST-MODEL
st r0,[r12],LIST_H-MODEL
st r0,[r12],BACK-MODEL
ldi r0,0x0846
st r0,[r12],COLOR-MODEL
ldi r0,0x47ff
st r0,[r12],COLOR-MODEL
ldi r0,0xffff
st r0,[r12],COLOR-MODEL
ldi r0,(finish-commands)//2
st r0,[r12],WORDS-MODEL
ldi r0,1
st r0,[r12],SUBMIT-MODEL
poll:
ld r1,[r12],GPU-MODEL
cmp r1,r0
jz poll
ldi r2,2
cmp r1,r2
jnz failed
ldi r2,5
st r2,[r12],BACK_H-MODEL
st r0,[r12],MODE-MODEL
st r0,[r12],FLIP-MODEL
pending:
ld r1,[r12],FLIP-MODEL
cmp r1,r0
jz pending
ldi r7,0x600d
halt
failed:
ldi r7,0xdead
halt

.section VRAM
commands:
.word 1,10,0,5,320,200,320,0,0,0
.word 12,12,0,5,320,200,320,1,80,50,240,150
.word 10,12,0,5,320,200,320,2,80,149,239,50
.word 0,2
finish:
~~~

~~~{=latex}
\endgroup
~~~

The command count is 36 words, including the two-word END. Label
subtraction gives **bytes**, so the program divides by two. Polling GPU
protects the unfinished page. Polling FLIP protects the previous page
until scanout has switched. Those are two different completion points.

Try changing the rectangle's left edge to -40. The visible width becomes
240 pixels. Changing the destination base instead would relocate the
whole target, including the origin used for clipping.

\clearpage

## Display memory and timing {#prism-display-memory-and-timing}

### Choose a mode {#prism-choose-a-mode}

All modes share the same physical output and refresh rate. The byte
counts assume tight packing. Mode 4 is the reset and FuryOS console mode.

| MODE | Logical pixels | Encoding | Bytes/row | Bytes/page |
|----:|:---------------|:----------|----------:|-----------:|
| 0 | 320 × 200 | Indexed4 | 160 | 32,000 |
| 1 | 320 × 200 | Indexed8 | 320 | 64,000 |
| 2 | 320 × 200 | RGB565 | 640 | 128,000 |
| 3 | 640 × 400 | Indexed4 | 320 | 128,000 |
| 4 | 640 × 400 | Indexed8 | 640 | 256,000 |
| 5 | 640 × 400 | RGB565 | 1,280 | 512,000 |

**Indexed4.** Begin at `base + y * pitch + (x >> 1)`. Even x uses the
high nibble and odd x uses the low nibble. Byte `0x3A` displays palette
entries 3 then 10. The framebuffer always uses entries 0 through 15.
To change just one pixel, preserve its neighbor.

**Indexed8.** Address `base + y * pitch + x`. Each byte selects any
of the 256 entries. Palette zero is a visible framebuffer color. A layer
can independently use zero as a transparency key.

**RGB565.** At `base + y * pitch + 2*x` store a little-endian word.
Red occupies bits 15–11, green 10–5, blue 4–0. Pure red is `0xF800`,
stored as bytes `00 F8`. To convert three eight-bit components use

~~~text
((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3)
~~~

### Set the palette {#prism-set-the-palette}

Write the starting index to PAL, then stream RGB565 words through COLOR.
Reads also advance the index. Address selection uses the low eight bits.
An indexed sprite, tile and framebuffer sharing an entry all change color
together. Reserve separate ranges if you want to cycle water colors
without recoloring a character. The overlay palettes are independent.

~~~text
ldi r0,32
st r0,[r12],PAL-MODEL
ldi r0,0xf800
st r0,[r12],COLOR-MODEL   ; entry 32, red
ldi r0,0x07e0
st r0,[r12],COLOR-MODEL   ; entry 33, green
~~~

\clearpage

### Budget VRAM {#prism-budget-vram}

STRIDE is the distance in bytes between successive logical rows. Zero
selects the table value. A custom pitch must cover the visible row and
be a multiple of four. Check the exclusive end with wide arithmetic.

~~~text
end = base + (height - 1) * pitch + visible_row_bytes
end <= 0x100000
~~~

The last row needs no trailing padding. Two mode 5 pages leave 24,576
bytes. Two mode 4 pages leave 536,576 bytes. The LUT, cursor, indicators
and palettes consume none of that space.

One possible mode 1 layout keeps the high words easy to remember.
Unused gaps let the program grow its tables without moving the pages.

| Offset range, inclusive | Use |
|:-----------------------|:--------------------------------------------|
| `00000–003FF` | 64 sprite descriptors |
| `00400–0041F` | Two tilemap descriptors |
| `00420–00FFF` | Command lists and small tables |
| `01000–01C7F` | Two raster slots per line |
| `02000–0457F` | One matrix per physical line |
| `10000–1F9FF` | Visible page, 64,000 bytes |
| `20000–2F9FF` | Hidden page, 64,000 bytes |
| `30000–FFFFF` | Maps, art, staging and other application data |

### Present a frame {#prism-present-a-frame}

1. For an immediate base change write FRONT, then FRONT_H. The high
   word commits the pair. A mid-frame change affects subsequent lines.
2. For a scheduled change write BACK and BACK_H. Once drawing finishes,
   write 1 to FLIP. This captures the pair. Editing BACK afterward leaves
   the pending address intact. Writing 0 cancels the request.
3. At the next line zero, Prism installs the captured base, updates FRONT
   and FRONT_H and clears FLIP. Reuse the old page only after this.
   Software must set BACK again for the return trip.

Only the base is latched. MODE, STRIDE, palette, descriptor bases and
raster settings are live. A flip cannot change them as one transaction.
Coordinate such changes separately. Keep the same mode and pitch for
smooth double buffering.

\clearpage

### Wait for an event {#prism-wait-for-an-event}

A frame lasts 400,000 master ticks. VBLANK signals event bit 7 at
rollover. There is no long blank period for copying a page. LINE runs
from 0 through 399, even in low resolution. Two physical lines can show
the same logical row with different palette settings.

SCAN is compared at each line start. Select 0 through 399 or set
`0xFFFF` to avoid matches. Its reset value of zero can signal at the
same frame boundary as VBLANK. A matching line has already been sampled
when the CPU responds. Schedule exact changes with the raster table.

~~~text
; Core 0, R12:R13 = MODEL. Discard an old VBLANK.
ldi r0,128
st r0,[r12],ACK0-MODEL
wait 128
~~~

WAIT observes pending events independently of interrupt masks. It leaves
the event latched. Core 1 uses ACK1. Event bit 12 (mask `0x1000`) is
shared by scan compare, list completion and video errors. Check GPU,
VIDEO_ERR and LINE to identify the source. When waiting for a particular
operation, acknowledge old edges **before** starting it and recheck its
status before sleeping again. A short job can finish before WAIT.

### What costs a bus slot? {#prism-what-costs-a-bus-slot}

Prism takes a coherent line snapshot before drawing or DMA writes on
that tick. Scanout has first claim on the 1,000 VRAM slots for the line.

* Each aligned four-byte group touched by the visible row costs one
  slot. An aligned mode 1 row costs 80 slots and mode 5 costs 320.
  Low-resolution rows are fetched again on the second physical line.
* Add one slot per raster command, four per descriptor examined (even
  disabled ones), six per fetched matrix and one per new map entry.
  A layer reuses its last aligned four-byte art group until it changes.
  Rotating a texture can therefore cost more than reading across a row.
* Drawing uses the remaining slots, normally leaving every fourth tick
  for DMA. An in-progress pixel transaction can hold that tick too.
  A list word costs one slot. FILL takes one slot per byte, COPY two,
  COMBINE three. The local LUT does not add a VRAM read.

At 320 by 200, an indexed8 full-page COMBINE requires 192,000 pixel
slots plus command fetches. At 640 by 400 it requires 768,000, already
more than one frame. Limit effects to the affected rectangle. Check
completion instead of assuming one list per refresh.

\clearpage

## Register reference {#prism-registers}

Addresses below are hexadecimal **bus addresses**. Each row represents
one 16-bit register or a low/high pair. R means read only, RW means
read/write. A command register retains a written value, so use the
specified status register to check progress. Leave unassigned addresses
alone.

### Display controller {#prism-display-controller}

| Address | Symbol | Access and meaning |
|:-------------|:------------------|:-------------------------------------|
| F20400 | MODE | RW, 0–5. Reset 4. |
| F20402/04 | FRONT, FRONT_H | RW, visible VRAM offset. High write commits. |
| F20406/08 | BACK, BACK_H | RW, candidate page offset |
| F2040A | FLIP | RW, bit 0 requests a flip and reports pending |
| F2040C | LINE | R, current physical line |
| F2040E | SCAN | RW, physical compare line |
| F20410 | VIDEO_ERR | RW, sticky flags. Any write clears all. |
| F20412 | STRIDE | RW, framebuffer pitch in bytes, zero for tight |
| F20414/16 | RASTER, RASTER_H | RW, line table offset |
| F20418 | RASTER_SLOTS | RW, 0 off or 1–32 records per line |
| F20420 | PAL | RW, application palette index |
| F20422 | COLOR | RW, RGB565 data with index advance |

### Layers {#prism-layers}

| Address | Symbol | Access and meaning |
|:-------------|:------------------|:-------------------------------------|
| F20424/26 | SPRITES, SPRITES_H | RW, sprite table offset |
| F20428 | SPRITE_COUNT | RW, 0–64 records to examine |
| F2042A/2C | TILES, TILES_H | RW, tilemap table offset |
| F2042E | TILE_COUNT | RW, 0–2 records to examine |
| F20464 | TILE0_STRIDE | RW, map 0 row bytes, zero for tight |
| F20466 | TILE1_STRIDE | RW, map 1 row bytes, zero for tight |
| F20468 | TILE0_KEY | RW, map 0 transparent value |
| F2046A | TILE1_KEY | RW, map 1 transparent value |

### Drawing and combiner {#prism-drawing-and-combiner}

| Address | Symbol | Access and meaning |
|:-------------|:------------------|:-------------------------------------|
| F20440/42 | LIST, LIST_H | RW, command list offset |
| F20444 | WORDS | RW, maximum words to fetch, including END |
| F20446 | SUBMIT | Write 1 to start when idle |
| F20448 | GPU | R, 0 reset, 1 busy, 2 done, 4 invalid |
| F20460 | LUT_INDEX | RW, byte index into local SRAM |
| F20462 | LUT_DATA | RW, low byte with index advance |

### System overlay {#prism-system-overlay}

| Address | Symbol | Access and meaning |
|:-------------|:------------------|:-------------------------------------|
| F20480 | CURSOR | RW, 0 hidden, 1 automatic, 2 manual |
| F20482 | CX | RW, cursor hotspot x |
| F20484 | CY | RW, cursor hotspot y |
| F20486 | HOT | RW, x in bits 3–0, y in bits 7–4 |
| F20488 | TOKEN | RW, nonzero holds one disk indicator |
| F2048A | CUR_INDEX | RW, cursor RAM word selector |
| F2048C | CUR_DATA | RW, four cursor pixels, advances selector |
| F2048E | ICON_INDEX | RW, custom animation word selector |
| F20490 | ICON_DATA | RW, four icon pixels, advances selector |
| F20492 | ICON_X | RW, signed slot origin x, reset 620 |
| F20494 | ICON_Y | RW, signed slot origin y, reset 380 |
| F20496 | CUR_PAL | RW, cursor palette selector |
| F20498 | CUR_COLOR | RW, RGB565, advances modulo 16 |
| F2049A | ICON_PAL | RW, indicator palette selector |
| F2049C | ICON_COLOR | RW, RGB565, advances modulo 16 |

Counts, keys, custom pitches and raster enable start at zero. Firmware
initializes the display, cursor and custom icon before application entry.
Always set an indexed port's selector before starting a transfer.
Both cores share the selectors. Protect the entire sequence if both
cores can program the same port.

\clearpage

## Drawing commands {#prism-commands}

### Submit a list {#prism-submit-a-list}

Place little-endian words at an even VRAM offset. Use a VRAM boot
section for a static list or DMA a finished list from DRAM. Wait for
that transfer to finish before submission. Check that GPU is not 1,
write LIST, LIST_H and WORDS, then write 1 to SUBMIT. Submission
while busy is ignored. There is one engine shared by both cores.

Prism captures the base and word limit, then fetches the command data
asynchronously. Keep the active list intact. Do not draw into it.
Each command starts with an opcode and a total word count including
those two header words. End the list with `.word 0,2`. END stops
immediately, even when WORDS allows more data.

### Common prefix {#prism-common-prefix}

Every command except END starts with these seven words. Indices count
from zero. Only signed coordinates and fixed-point coefficients use
signed arithmetic in the command layouts.

| Word | Field | Interpretation |
|-----:|:--------------|:-------------------------------------------|
| 0 | Opcode | Operation from the tables below |
| 1 | Count | Entire command in 16-bit words |
| 2, 3 | Destination | VRAM byte offset low, high |
| 4 | Width | Byte columns, at least one |
| 5 | Height | Rows, at least one |
| 6 | Pitch | Byte distance between rows, at least width |

For a copy or fill, width and height describe the region to process.
For a primitive they describe the **clip surface**. For example, to copy
a 16 by 8 indexed8 patch to (20, 12) in a mode 1 page at `0x10000`,
start at `0x10000 + 12*320 + 20 = 0x10F14`. Keep pitch 320.

~~~text
; Copy from tightly packed art at offset 0x30000.
.word 2,10,0x0f14,1,16,8,320,0,3,16
.word 0,2
~~~

Validate each rectangle with the same exclusive-end formula as the
framebuffer. The command engine checks source, destination and mask
extents before touching their pixels. An invalid command stops the list.
Earlier completed writes remain in VRAM.

\clearpage

### Byte operations {#prism-byte-operations}

FILL uses word 7 as a byte and takes two unused words. For opcodes 2
through 8, words 7 and 8 give the source offset low and high. Word 9
is the source pitch. Write zero in unused fields.

| Opcode | Words | Operation | Result for source S and old destination D |
|------:|-----:|:---------------|:--------------------------------|
| 0 | 2 | END | Finish successfully |
| 1 | 10 | FILL | Repeat the low byte of word 7 |
| 2 | 10 | COPY | S |
| 3 | 10 | COMBINE | Table entry selected by S and D |
| 4 | 10 | AND | Bitwise S AND D |
| 5 | 10 | OR | Bitwise S OR D |
| 6 | 10 | XOR | Bitwise S XOR D |
| 7 | 10 | Transparent | S when S is nonzero, otherwise D |
| 8 | 13 | Masked | S when the mask byte is nonzero, otherwise D |

MASKED adds a mask offset in words 10–11 and a mask pitch in word 12.
Each mask sample is one byte. A nonzero mask copies even a zero source.

~~~text
; Copy a 32 by 16 region. The mask starts at 0x40200.
.word 8,13,0,1,32,16,320,0,4,32,0x0200,4,32
~~~

If the COPY destination starts above the source address, traversal runs
backward from the last byte of the last row. Otherwise it runs forward.
This gives memmove behavior for linear or equal-pitch copies. Stage data
for overlapping regions with differing pitches. Other rectangular byte
operations run forward, so later reads can see earlier writes.

**Format matters.** In indexed4, FILL with `0x33` paints two pixels of
index 3 per byte. Transparent copy tests the whole byte, so `0x03`
overwrites both nibbles. In RGB565, an ordinary color needs two distinct
bytes. Prepare a row of repeated color words and COPY it, or use DMA
from a fixed word source. A byte fill of `0xF8` produces `0xF8F8`.

\clearpage

### Lines, triangles and rectangles {#prism-lines-triangles-and-rectangles}

The low byte of word 7 is the color. Following words are signed 16-bit
coordinates relative to the destination. Negative coordinates are legal.
All three operations clip to the specified surface.

| Opcode | Words | Words 8 onward |
|------:|------:|:-------------------------------------------------|
| 10 LINE | 12 | x0, y0, x1, y1. Bresenham, both endpoints included. |
| 11 TRIANGLE | 14 | x0, y0, x1, y1, x2, y2. Filled, either winding. |
| 12 RECT | 12 | left, top, right, bottom. Right and bottom excluded. |

Triangles sample integer centers with the top-left rule. Two triangles
sharing an edge can meet without gaps or double coverage. A zero-area
triangle or empty rectangle leaves the surface unchanged.

~~~text
; Draw a triangle extending above the target.
.word 11,14,0,1,320,200,320,7,160,-20,80,80,240,80
~~~

The emulator walks every target candidate for a rectangle or triangle,
even when many are outside the shape. For small objects, use a smaller
clip surface, adjust the base and subtract that surface's origin from
the vertices. FILL is convenient for an already clipped solid region.

### Affine copy {#prism-affine-copy}

Opcode 9 has 24 or 25 words. The common prefix describes the output.
Words 7–9 give source offset and pitch as for COPY. Words 10–11 give
source width in bytes and height. Words 12–23 are six signed 16.16
coefficients. Optional word 24 is 0 for transparent outside the source
(the default) or 1 for wrap on both axes.

~~~text
; Enlarge a 16 by 16 byte texture at 0x30000 to 32 by 32.
.word 9,24,0,1,32,32,320,0,3,16,16,16
.word 0x8000,0, 0,0, 0xc000,-1
.word 0,0, 0x8000,0, 0xc000,-1
~~~

The translations are minus one quarter. With nearest-neighbor rounding,
destination positions 0 and 1 both sample source position 0, and 30
and 31 both sample 15. Omitting the translation would round 15.5 to
16 at the far edge. See [matrix conventions](#prism-matrix).

\clearpage

## The programmable pixel combiner {#prism-the-programmable-pixel-combiner}

COMBINE performs one lookup for each source and destination byte.
With indexed8 pixels the two bytes are palette indices. Replacing the
table changes what the command does without changing the command list.

~~~text
address = (source << 8) | destination
new_destination = LUT[address]
~~~

Think of 256 rows, each containing a complete remapping of the
destination palette. For a light map, source zero can preserve the
scene, source one can darken it, and source two can brighten it. A
palette-aware table can approximate alpha blending by selecting the
nearest available color. If you change the palette, reconsider the
table as well. Hardware has no automatic knowledge of color distance.

### Program one pair {#prism-program-one-pair}

Suppose source 5 falling on destination 7 should yield index 42. The
following fragment sets that one result. Initialize every other pair
your artwork might use before drawing.

~~~text
ldi r0,0x0507
st r0,[r12],LUT_INDEX-MODEL
ldi r0,42
st r0,[r12],LUT_DATA-MODEL
~~~

LUT_DATA transfers one byte on each word access. Reading and writing
advance the 16-bit selector, wrapping after `0xFFFF`. Set it to zero
before streaming a complete table. Here is a guest loop that populates
all pairs with the XOR of their indices. R12:R13 must point to MODEL.

~~~text
ldi r4,0
st r4,[r12],LUT_INDEX-MODEL
ldi r3,8
build_lut:
mov r1,r4
shr r1,r3
xor r1,r4
st r1,[r12],LUT_DATA-MODEL
inc r4
jnz build_lut
~~~

Use the following complete list to transform 64 by 32 bytes from
`0x30000` over the top left of a page at `0x10000`.

~~~text
.word 3,10,0,1,64,32,320,0,3,64
.word 0,2
~~~

\clearpage

### Synchronization and streaming {#prism-synchronization-and-streaming}

The source read, destination read with local lookup, and destination
write form one protected pixel update. A competing VRAM transfer cannot
split it. Other memory controllers can continue. COMBINE locks the LUT
once its command is fetched and through its final pixel. A CPU write
through LUT_DATA during the lock is rejected, sets VIDEO_ERR bit 1 and
leaves LUT_INDEX unchanged. LUT DMA waits. Use a completed transfer
before submission and wait for GPU completion before replacing the table.

A whole LUT is 65,536 bytes, or 128 disk sectors. In a DMA length pair
that is low 0, high 1. The current contiguous FuryOS boot file has only
127 sectors including its header. Package the full LUT as a resource
and stream it into the dedicated SRAM.

Tidepool puts its first resource at LBA 200. It reads 128 sectors into
bus address `0x320000`, then 125 sectors into `0x210000` for the
background. It applies the glow image with COMBINE before showing the
page. Derive LBAs from your own disk layout. The following fragment
assumes this first-resource layout, a mounted disk and idle channel 0.

~~~text
ldi r0,0
st r0,[r12],CHANNEL-MODEL
st r0,[r12],TARGET-MODEL
st r0,[r12],SECTORS_H-MODEL
ldi r0,0x32
st r0,[r12],TARGET_H-MODEL
ldi r0,200
st r0,[r12],LBA-MODEL
ldi r0,128
st r0,[r12],SECTORS-MODEL
ldi r0,0x1001
st r0,[r12],DISK-MODEL
ldi r0,1
disk_busy:
ld r1,[r12],DISK_STATUS-MODEL
cmp r1,r0
jz disk_busy
; Require R1 = 2. On error read DISK_ERR.
~~~

A source-identity table returns S for every pair. Destination identity
returns D. Try both before debugging an artistic table. They isolate
source addressing from destination addressing.

\clearpage

## Sprites and tilemaps {#prism-sprites-and-tilemaps}

### Composition and priority {#prism-composition-and-priority}

Set a table's count to zero before building it. Each table starts at a
four-byte aligned VRAM offset. Each record is eight little-endian words,
16 bytes. Set both address words and then enable the required count.
A count of 5 examines records 0 through 4, including disabled records.

Prism starts with the framebuffer. Higher numerical priority wins. At a
tie the order from back to front is map 0, map 1, then sprites from
lowest to highest index. Transparent samples leave both the previous
color and priority untouched. Map entry priority adds to its layer's
priority, so a map can reach 30 while a sprite can reach only 15.

These descriptor flag bits are shared by both layer types.

| Bits | Purpose |
|:-------|:------------------------------------------------------------|
| 0 | Enable the record when set |
| 8–11 | Base priority, 0 through 15 |
| 12–13 | 0 indexed8, 1 indexed4, 2 RGB565, 3 invalid |
| 14 | Opaque when set. Otherwise skip the transparent key. |

Art is tightly packed in rows. RGB565 art must start at an even offset.
Indexed4 tests the low nibble of the key **before** applying the palette
bank. For a raw 3 in bank 5, the resulting index is 83. Indexed8 keys
normally range from 0 to 255. An RGB565 key compares the entire word.
Key zero skips black in RGB565. Set bit 14 if black should be visible
along with all other colors. Clear unused flag bits.

### Sprite descriptor {#prism-sprite-descriptor}

| Word | Contents |
|-----:|:------------------------------------------------------------|
| 0 | Shared flags plus sprite controls below |
| 1, 2 | Signed logical x and y of the upper left corner |
| 3, 4 | Art offset low, high |
| 5 | Transparent key. For indexed4, bits 8–11 select palette bank. |
| 6, 7 | Inverse matrix offset low, high when affine is enabled |

| Flag bits | Sprite function |
|:----------|:-------------------------------------------------------|
| 1, 2 | Flip source horizontally and vertically, respectively |
| 3–4 | Width code 0, 1, 2, 3 means 8, 16, 32, 64 |
| 5–6 | Height code with the same mapping, independent of width |
| 7 | Enable the inverse matrix |
| 15 | Wrap affine samples on both axes |

\clearpage

For example, a 32 by 16 indexed8 sprite at (-4, 60) with priority 3,
horizontal flip, key 0 and art at `0x30000` uses

~~~text
.word 0x0333,-4,60,0,3,0,0,0
~~~

Four columns lie offscreen. The visible portion is clipped to the
logical viewport. A sprite always occupies its declared destination
rectangle. Rotation does not expand that rectangle. Pad the art or
scale the inverse mapping if the corners would be cut off.

To move a sprite, DMA four bytes containing x and y to the bus address
`0x200000 + table + 16*index + 2`. Updating a live record can change its
position halfway through an object. For coherent updates, prepare a
second table, wait for DMA and switch tables before the affected lines.
Only the framebuffer base has a hardware flip latch.

### Tilemap descriptor {#prism-tilemap-descriptor}

| Word | Contents |
|-----:|:------------------------------------------------------------|
| 0 | Shared flags. Bit 1 wraps both axes. Bit 2 selects 16 by 16 instead of 8 by 8. |
| 1, 2 | Signed x and y scroll in logical pixels |
| 3, 4 | Map entry array offset low, high, aligned to four bytes |
| 5, 6 | Art atlas offset low, high |
| 7 | Width in tiles in the low byte, height in the high byte, each 1–255 |

Each entry uses two words. The first is a zero-based tile number.
The second has flip X in bit 1, flip Y in bit 2, indexed4 bank in
bits 4–7 and added priority in bits 8–11. Tile 0 is real artwork.
To make an empty cell, use a tile of key-colored pixels.

For a map 40 tiles wide by 25 high with 8 by 8 tiles, the visible
area is 320 by 200 pixels. The entry array takes 4,000 bytes. A
packed indexed4 tile takes 32 bytes. Here the map starts at `0x30000`,
art at `0x31000`, and the scroll advances eight pixels to the right
in the source. The picture moves left.

~~~text
.word 0x1003,8,0,0,3,0x1000,3,0x1928
; At the start of the entry array, tile 7 uses bank 2,
; horizontal flip and a priority increment of 1.
.word 7,0x0122
~~~

Set TILE0_STRIDE or TILE1_STRIDE to zero for tight packing, otherwise
use a multiple of four at least `4 * columns`. TILE0_KEY and TILE1_KEY
select independent keys. A map without wrapping leaves out-of-range
positions transparent. With wrapping, source x of -1 selects the last
column of pixels.

~~~text
entry = map + (y / size) * pitch + (x / size) * 4
tile_bytes = size * size * bits_per_pixel / 8
art = atlas + tile_number * tile_bytes
~~~

The divisions use nonnegative integer coordinates after scrolling and
wrap or clipping. Flips apply inside the selected tile.

\clearpage

### Example 2 — A flashing beacon {#prism-beacon}

In `beacon.asm`, a one-cell map wraps to cover the display. Its opaque
bit makes index zero cover the framebuffer, so no clearing pass is
needed. The map uses palette entries 0 and 1. The sprite uses bank 1
and skips raw zero. Its two visible colors are entries 17 and 18.

The descriptor at offset 0 points to the sprite at 36. The map
descriptor at 16 points to an entry at 32 and art at 68. The final
`.org` zero-pads the tile through byte 99. The loop writes entry 17 every frame and changes its
color every 32 refreshes. The white center stays fixed.

#### Follow a pixel through the layers {#prism-follow-a-pixel-through-the-layers}

At logical (159, 99) the local sprite coordinate is (3, 3). Its
packed byte is 0x22. The right nibble selects raw color 2. Bank 1
adds 16, giving 18, which the palette maps to white. Try the same
calculation at (159, 96). The packed byte is 0x01, so the selected
entry is 17 and the pixel flashes.

Outside the sprite, the map repeats every eight logical pixels. Only
the first pixel of its tile is nonzero. This creates a dotted field
with a spacing of 16 physical pixels. A one-cell map plus a single
32-byte tile covers the entire screen.

#### Check the animation {#prism-check-the-animation}

Capture a second frame after the next color change.

~~~sh
build/fm16 build/furyos.bin 74000000 \
  --disk build/beacon.f32 --frame build/beacon-gold.ppm
~~~

The 60-million-tick capture shows cyan around the center. The
74-million-tick capture shows gold. At 2× magnification the 20
logical pixels of the rim occupy 80 output pixels. The 12 white
logical pixels occupy 48. If the rim changes the background too,
check the bank in the sprite key word.

#### Change the layering {#prism-change-the-layering}

Try moving the sprite by editing 156 and 96 in the first record. To
make it disappear behind the map, give the map priority 2 by changing
`0x5003` to `0x5203`. To expose the underlying framebuffer instead,
clear the map's opaque flag. The underlying bytes include graphics
data, so expect to see their contents if the front page starts at zero.

\clearpage

**Complete listing — `beacon.asm`**

~~~{=latex}
\begingroup\small\setlength{\baselineskip}{10.7pt}
~~~

~~~text
.section PRAM
ldi r12,0
ldi r13,MODEL>>16
ldi r0,0
st r0,[r12],CURSOR-MODEL
st r0,[r12],SPRITES-MODEL
st r0,[r12],SPRITES_H-MODEL
st r0,[r12],TILES_H-MODEL
st r0,[r12],PAL-MODEL
ldi r0,0x1010
st r0,[r12],COLOR-MODEL
ldi r0,0x31b6
st r0,[r12],COLOR-MODEL
ldi r0,17
st r0,[r12],PAL-MODEL
ldi r0,0xff80
st r0,[r12],COLOR-MODEL
ldi r0,0xffff
st r0,[r12],COLOR-MODEL
ldi r0,16
st r0,[r12],TILES-MODEL
ldi r0,1
st r0,[r12],MODE-MODEL
st r0,[r12],TILE_COUNT-MODEL
st r0,[r12],SPRITE_COUNT-MODEL
ldi r6,0
animate:
ldi r0,128
st r0,[r12],ACK0-MODEL
wait 128
ldi r0,17
st r0,[r12],PAL-MODEL
ldi r0,0xff80
ldi r1,32
test r6,r1
jz paint
ldi r0,0x07ff
paint:
st r0,[r12],COLOR-MODEL
inc r6
jmp animate

.section VRAM
; One packed sprite, one opaque wrapping map.
.word 0x1101,156,96,36,0,0x0100,0,0
.word 0x5003,0,0,32,0,68,0,0x0101
.word 0,0
.byte 0,0x01,0x10,0, 0,0x01,0x10,0
.byte 0,0x12,0x21,0, 0x11,0x22,0x22,0x11
.byte 0x11,0x22,0x22,0x11, 0,0x12,0x21,0
.byte 0,0x01,0x10,0, 0,0x01,0x10,0
.byte 0x10,0,0,0
.org 0x200064
~~~

~~~{=latex}
\endgroup
~~~

\clearpage

## Affine transforms and raster effects {#prism-affine-transforms-and-raster-effects}

### Matrix conventions {#prism-matrix}

Prism asks where each destination sample comes from. The inverse matrix
maps (x, y) to (u, v) using six coefficients in this order.

~~~text
a b c       u = a*x + b*y + c
d e f       v = d*x + e*y + f
~~~

Each coefficient is a signed 32-bit value scaled by 65,536. Store the
low word first. The hardware uses wide integer intermediates, adds
32,768 to each sum and shifts right 16 bits. Halfway cases round toward
positive infinity. Coordinates refer to integer sample centers.

| Value | Low word | High word |
|-----:|:---------|:----------|
| 0 | 0000 | 0000 |
| 0.5 | 8000 | 0000 |
| 1 | 0000 | 0001 |
| -1 | 0000 | FFFF |
| -0.25 | C000 | FFFF |
| 7 | 0000 | 0007 |

External matrices occupy 24 bytes at four-byte aligned offsets.
Command 9 embeds its matrix directly in the list.

~~~text
; Identity
.word 0,1, 0,0, 0,0
.word 0,0, 0,1, 0,0
; Rotate an 8 by 8 source clockwise. u=y, v=7-x.
.word 0,0, 0,1, 0,0
.word 0,-1, 0,0, 0,7
~~~

* **Blit.** Use local byte column and row. Wrap or skip out-of-range
  samples. An in-range zero is copied.
* **Sprite.** Subtract the sprite position, transform, wrap or clip,
  then apply flips and keying. To rotate about a center, choose the
  translations so the center maps to itself.
* **Map.** Transform the logical screen coordinates for this line, add
  the signed scroll, wrap or clip, then select the tile and apply its
  local flips. Without a line matrix the input mapping is identity.

\clearpage

### A table of line commands {#prism-a-table-of-line-commands}

RASTER and RASTER_H point to a four-byte aligned array of 400 rows,
one for each physical output line. RASTER_SLOTS selects the fixed
number of records per row, from 1 through 32. Zero disables the table.
There is no END command. Pad unused slots with zeros.

~~~text
row_start = base + physical_line * slots * 4
table_bytes = 400 * slots * 4
~~~

Each record is two little-endian words. The first word selects an
operation. The second supplies its argument.

| First word, hex | Second word | Effect |
|:---------------|:--------------|:------------------------------------|
| 0000 | Ignored | No change |
| 0100–01FF | RGB565 | Write palette entry selected by the low byte |
| 0200–020F | Offset low | Map 0 matrix, high offset nibble in opcode |
| 0210–021F | Offset low | Map 1 matrix, high offset nibble in opcode |

Palette changes persist across lines and frames and leave PAL unchanged.
Matrix selections last one physical line. Later writes to the same
target win. The entire row is validated before palette changes take
effect. An unsupported opcode or invalid matrix address faults the row.

For example, choose two slots per line. To set color 3 to yellow and
point map 1 at a matrix at offset `0x23400`, write these four words in
the selected row.

~~~text
.word 0x0103,0xffe0, 0x0212,0x3400
~~~

At logical row 100 in low resolution, physical lines 200 and 201
use rows at byte offsets 1,600 and 1,608 from the table base. Repeat
the matrix on both rows if you want doubled pixels. Restore color 3
explicitly on line 202 to limit the effect to one logical row.

### Reconstruct the perspective floor {#prism-reconstruct-the-perspective-floor}

Read `tests/prism.asm` alongside the opening illustration. The guest
builds 3,200 bytes of commands followed by 9,600 bytes of matrices.
DMA 0 copies all 12,800 bytes from DRAM to VRAM offset `0x10000`.
Each line changes palette entry 0 and selects a map 0 matrix. A
constant sample from a transparent part of the tile hides the grid
above the horizon.

For physical line numbers L from 256 through 399, the program uses positive integer
division to form the following mapping.

~~~text
depth = L - 224
step  = floor(8192 / depth)
u     = (x - 160) * step / 256
v     = floor(4096 / depth)
~~~

Near the bottom of the screen, neighboring x positions advance less
in the source. One tile spans more screen pixels. Repeating the same
16 by 16 tile makes the grid appear to extend into the distance. This
is a separate affine mapping for each line. Prism performs no perspective
division itself.

\clearpage

## System overlay {#prism-system-overlay-1}

Indicators and the cursor are composed after application layers. They
use physical coordinates in every mode. They occupy no sprite slots,
survive replacement of VRAM and remain live if an invalid display
configuration causes Prism to repeat previous application pixels.

### Hardware cursor {#prism-hardware-cursor}

Set CURSOR to 0 to hide it, 1 for automatic tracking or 2 for manual
placement. Entering automatic mode copies MX and MY into CX and CY.
Mouse motion updates the position independently of the CPUs and clamps
it to x = 0–639 and y = 0–399. The CPU can still read MX, MY, BUTTONS
and the accumulated relative motion DX and DY. Reading each delta
clears it. Divide physical positions by two for low-resolution picking.

The hotspot is the point the cursor indicates. To put image pixel
(7, 7) over the center of the screen, set HOT to `0x77` and position
the cursor at (320, 200). Pixels outside the screen are clipped.

~~~text
ldi r0,2
st r0,[r12],CURSOR-MODEL
ldi r0,0x77
st r0,[r12],HOT-MODEL
ldi r0,320
st r0,[r12],CX-MODEL
ldi r0,200
st r0,[r12],CY-MODEL
~~~

The cursor uses 128 dedicated bytes. Set CUR_INDEX to zero, then write
64 words through CUR_DATA, four words per row. Selection uses the low
six index bits. Each access advances the index. In a cursor word,
`0x1234` draws indices 1, 2, 3, 4 from left to right. Zero is always
transparent. Color 1 starts white and the other colors start black.
Change an entry by writing CUR_PAL followed by CUR_COLOR. FuryOS loads
its default arrow from ROM. Save its 64 words through the read port
before replacing it if you need to restore it later.

\clearpage

### Activity indicators {#prism-activity-indicators}

Use the top four bits of a DMA control word or DISK command. The device
captures the selection on start. For instance `0x1001` requests a
disk read with the rotating disk, and `0x4005` starts an incrementing
word DMA with the picture indicator. The icon appears while the channel
is busy and disappears on completion, error or abort. A short transfer
can finish before scanout reaches the icon.

| ID | Artwork | ID | Artwork |
|:---|:---------------------|:---|:--------------------------|
| 0 | Off | 8 | Receiving arrow |
| 1 | Rotating disk | 9 | Network |
| 2 | Musical note | A | Printer |
| 3 | Speaker | B | Camera |
| 4 | Animated picture | C | Hourglass |
| 5 | Film strip | D | Saving |
| 6 | Memory chip | E | Reserved, invisible |
| 7 | Transmitting arrow | F | Custom, initially a star |

A nonzero TOKEN holds one disk icon across a series of operations.
Clear it on both success and failure. Use indicator 0 for the individual
transfers if you want only one disk. Prism takes the token first, then
busy DMA channels in ascending order, skipping hidden IDs. At most four
appear. ICON_X and ICON_Y set the first top-left corner. Positions
default to (620, 380), (600, 380), (580, 380) and (560, 380). Each
icon clips independently. The cursor covers the icons.

### Design a custom animation {#prism-design-a-custom-animation}

Each 16 by 16 frame occupies 128 bytes. The four frames share a global
phase advancing every 3,000,000 ticks, or eight frames per second.
All 15 nonzero IDs have ROM art at `0xF04000 + (ID - 1) * 512`. ID E
stays hidden. FuryOS initializes F from `0xF05C00`. Replace F by setting
ICON_INDEX to zero and streaming 256 words through ICON_DATA. Reads and
writes advance modulo 256. No ROM write is needed.

The icon port preserves **byte order**. Each byte holds its left pixel
in the high nibble. To draw indices 1, 2, 3, 4, send bytes `12 34`,
which means writing word `0x3412`. This is the reverse byte order of
the equivalent cursor port value. Set ICON_PAL then ICON_COLOR to
change an RGB565 entry. All indicators share this palette, including
the stock artwork. Index zero is opaque.

~~~text
; Replace all four frames with alternating stripes.
ldi r0,0
st r0,[r12],ICON_INDEX-MODEL
ldi r1,256
ldi r2,0x1212
stripes:
st r2,[r12],ICON_DATA-MODEL
dec r1
jnz stripes
~~~

\clearpage

## Preparing assets and moving data {#prism-preparing-assets-and-moving-data}

### Convert artwork with the SDK {#prism-convert-artwork-with-the-sdk}

Run these examples from the repository root after a full build.
The Tidepool source images, shared palette and native sheets are
already in the demo build directory.

~~~sh
a=build/demos/tidepool
python3 sdk/furyimg.py "$a/sunset.bmp" \
  --format indexed8 --palette "$a/sea.pal" \
  -o build/guide-scene.img
python3 sdk/furysprite.py "$a/boat.img" \
  --width 32 --size 32 32 --offset 2104 \
  --position 88 116 --priority 1 \
  --art build/guide-boat.art \
  --descriptors build/guide-boat.sprite
python3 sdk/furytile.py "$a/foam.img" \
  --width 336 --tile 8 --dedup-flips \
  --atlas build/guide-foam.tiles \
  --map build/guide-foam.map
python3 sdk/furylut.py --operation alpha \
  --palette "$a/sea.pal" --opacity 0.5 --key 0 \
  -o build/guide-light.lut
~~~

Use an uncompressed 24-bit BMP or a non-interlaced 8-bit RGB or RGBA
PNG. For indexed graphics generate a palette with `--palette-out`
and reuse it with `--palette`. Use `--reserve-zero` for transparency.
Input alpha must be fully transparent or fully opaque. RGB565 needs
opaque input. Use an even width for packed indexed4.

Both sheet tools accept `--format indexed8`, `indexed4` or `rgb565`.
Sheet widths are pixels. For indexed4, use `--bank` to select the
16-entry bank. Load the matching colors at `16 * bank`. Set the
format in the tilemap descriptor yourself. The tile tool writes the
atlas and entries. It can fold flipped copies into one atlas tile.

The sprite tool writes records in sheet order. Give it the final art
offset in VRAM, not the descriptor address. The example's 2104 is
specific to Tidepool. Use `--key` for a transparent value, `--opaque`
to disable keying, or `--matrix` with a four-byte aligned VRAM offset
and optional `--wrap`. Supply the matrix separately. A shared sheet
position or matrix can be changed per record before upload.

The LUT tool supports source, destination, add, multiply and xor on
indices. With a palette, choose alpha, add or multiply. A keyed source
retains the destination. To package a raw file as the first resource
for a disk-read experiment, run

~~~sh
python3 sdk/disk.py docs/video/panel.asm build/data.f32 \
  --raw LIGHT.LUT=build/guide-light.lut
~~~

Packaging does not trigger a read. The panel program ignores the extra
file. Use the [streaming fragment](#prism-synchronization-and-streaming) in
a guest that needs the table.

\clearpage

### Upload a changing list {#prism-upload-a-changing-list}

For small static data, use `.section VRAM` and `.incbin`. For dynamic
data, build words in DRAM and use DMA. Here channel 0 copies 72 bytes
from `0x101000` to `0x200420`. The source must already contain the
complete list. Wait for the previous use of both the channel and the
target storage to finish. The fragment assumes Core 0 owns the channel.

~~~text
ldi r0,0x1000
st r0,[r12],D0_SRC-MODEL
ldi r0,0x10
st r0,[r12],D0_SRC_H-MODEL
ldi r0,0x0420
st r0,[r12],D0_DST-MODEL
ldi r0,0x20
st r0,[r12],D0_DST_H-MODEL
ldi r0,72
st r0,[r12],D0_LEN-MODEL
ldi r0,0
st r0,[r12],D0_LEN_H-MODEL
ldi r0,6
st r0,[r12],D0_STATUS-MODEL
ldi r0,8
st r0,[r12],ACK0-MODEL
ldi r0,5
st r0,[r12],D0_CTRL-MODEL
wait 8
ld r1,[r12],D0_STATUS-MODEL
; Require R1 = 2 before setting LIST to 0x0420,
; LIST_H to 0 and WORDS to 36.
~~~

DMA lengths are bytes even in word mode. Control 5 starts incrementing
word transfers, requiring even addresses and length. Status 4 indicates
an error. Read D0_ERR for the cause. Clear sticky completion bits by
writing ones. In a dual-core program, publish a ready message through
the pipe only after DMA finishes. A SEND does not wait for DMA.

\clearpage

## Troubleshooting and verification {#prism-troubleshooting-and-verification}

### Decode a fault {#prism-decode-a-fault}

VIDEO_ERR accumulates independent flags. Save its value before writing
anything to it. Any write clears all flags. Acknowledging event 12 is a
separate action. Fix persistent errors first or they can recur on the
next line.

| Mask | Meaning and recovery |
|:--------|:----------------------------------------------------------|
| 0x01 | Invalid page or stride. Check the last visible byte and pitch alignment. |
| 0x02 | CPU LUT write during COMBINE. Wait for the command, reset LUT_INDEX and retry. |
| 0x04 | Invalid layer, bad art address or line budget exhausted. Disable layers and restore them one at a time. |
| 0x08 | Invalid raster table, command or matrix. Set RASTER_SLOTS to zero, then inspect the failing row. |

A page or raster fault repeats the previous application pixels for
that physical row. The system overlay is still live. A bad layer can
be skipped. A bad tile stops that map on the affected line. Exhausting
the fetch budget discards further layer work for that line.

**GPU reads 4 with VIDEO_ERR clear.** Check the list independently.
Verify the offset is even, its declared extent fits in VRAM, each count
matches its opcode, the source and mask cover the requested area and
END is present. WORDS counts words, while DMA counts bytes.

**The page changed halfway down.** FRONT_H commits immediately. Use
BACK and FLIP for presentation. A palette or table edit can also affect
the current frame. Prepare line commands ahead of time.

**The sprite is invisible.** Verify the count includes the record,
enable bit 0 is set and priority is high enough. Check the raw key,
bank and physical art location. For affine debugging, start with the
identity matrix. For a packed sprite, inspect the left pixel first.

**WAIT returns immediately.** Clear the relevant pending edge on the
correct core. A SCAN match can also wake a wait for Prism completion.
Check GPU again. If a cursor continues moving after HALT, the overlay
is working as intended.

\clearpage

### Reproduce the reference frames {#prism-reproduce-the-reference-frames}

~~~sh
build/fm16 build/furyos.bin 54000000 \
  --disk build/Prism.f32 --frame build/prism.ppm
build/fm16 build/furyos.bin 57200000 \
  --disk build/Tidepool.f32 --frame build/tidepool.ppm
ctest --preset release \
  -R 'prism|tidepool_native|graphics|devices|indicator_rom'
~~~

The first disk should show the Prism reference scene. The second shows
a sunset, boat and wave layer. The Tidepool test compares every output
pixel against independently decoded assets. The Prism test exercises
all six modes, faults, bus timing and four tables across all 65,536
input pairs.

### Repository references {#prism-repository-references}

Paths are relative to the repository root.

| File | What to look for |
|:------------------------------|:------------------------------------|
| `docs/Reference.md` | Generated addresses and command fields |
| `docs/Decisions.md` | Decisions 004, 009, 010, 015, 018 and 033 |
| `docs/FurySDK.md` | Image, disk and build tools |
| `tests/prism.asm` | Raster table, DMA, triangles and sprites |
| `demos/tidepool/main.asm` | Streamed LUT and dual-core animation |
| `tests/indicators.asm` | Custom icon upload and readback |
| `tests/shapes.asm` | Clipped line, triangle and affine list |
| `tests/lut.asm` | Complete guest-generated nonlinear table |
| `core/video.cpp` | Scanout, command validation and drawing |
| `core/layers.cpp` | Priority, fetch accounting and sampling |
| `core/input.cpp` | Register access and indexed ports |

\clearpage

# Clover audio processor {#clover-reference}

## Meet Clover {#clover-meet-clover}

Clover gives the FM-16 four independent stereo-panned voices. Each voice can
play two oscillators or one recording. A sampled drum can use the same
resonant filter, envelope, distortion and effects as a synthesized bass.
A program can play notes immediately, leave a score running in audio memory,
or reserve one voice for live sound effects while the other three play music.

This guide describes the implemented FM-16 register contract. The musical
controls come first. The [register reference](#clover-registers) gives addresses,
units and packed fields. The [Gemini-16 examples](#clover-assembly) are complete
FuryASM programs for a normal FuryOS boot. No external audio assets are
needed.

### At a glance {#clover-at-a-glance}

| Resource | Capacity or format |
|:--------------------|:-------------------------------------------|
| Voices | Four, numbered 0 through 3 |
| Sources | Up to eight oscillators or four mono samples, in any valid combination |
| Clock | 22,050 stereo frames per second, independent of video refresh |
| Signal | Signed 12-bit stages, wider internal accumulators |
| Output | Stereo 8-bit DAC, deterministic dither, selectable output filter |
| ARAM | 128 KiB shared by PCM, score and effect buffers |
| Presets | 128 programmable slots shared by all voices |
| Control | 16-bit memory-mapped registers and eight-byte score events |

A **frame** is one instant of audio for both speakers. One millisecond
is about 22 frames. For an interval in milliseconds, multiply by 22.05
and round to the nearest frame. At 120 beats per minute a quarter note
lasts 11,025 frames. Round successive absolute event times before taking
differences to keep a long piece in time.

### Signal path {#clover-signal-path}

~~~text
Oscillator A + B, ring or sync    Mono PCM reader
                \                    /
                 One source per voice
                          |
                Resonant voice filter  <- filter ADSR
                          |
                 Amplitude envelope
                          |
                 Drive and crusher
                          |
                  One effect slot
                          |
                     Stereo pan
                          |
              Sum four voices, master
                          |
                Dither and 8-bit DAC
                          |
               Stereo output filter
~~~

Each voice also has a low-frequency oscillator (LFO). Route it to
pitch, pulse width, cutoff or amplitude. The LFO inside a chorus or
phaser runs separately.

## Building a sound {#clover-building-a-sound}

### Oscillators and pitch {#clover-oscillators-and-pitch}

Each oscillator has a 32-bit phase accumulator. Frequency words count
sixteenths of a hertz. Multiply hertz by 16 and round. A4 at 440 Hz is
7040, and a second oscillator at 442 Hz is 7072. Mix them near the
center for a slow beating sound. For MIDI key number $n$, the frequency
word is $\operatorname{round}(7040 \times 2^{(n-69)/12})$.

| Code | Wave | Musical use |
|:-----|:----------|:----------------------------------------------|
| 0 | Sine | Smooth fundamental, implemented by a rational approximation |
| 1 | Triangle | Soft lead or bass with a few upper harmonics |
| 2 | Saw | Bright ramp rich in harmonics for filter sweeps |
| 3 | Pulse | Hollow at half width, thinner as duty narrows |
| 4 | Noise | Deterministic broadband source for drums and textures |

Pack A into bits 0–3 and B into bits 4–7 of `WAVES`. For example,
`0x13` selects pulse A and triangle B. Noise draws from a shared
xorshift32 generator seeded with 1. Changing which oscillators use noise
can change subsequent noise samples.

**Tune** multiplies each base frequency by a Q12 ratio. A ratio of 2048
halves frequency, 4096 preserves it and 8192 doubles it. The final
frequency word saturates at 65535. Sequenced pitch writes both frequency
words, so use the independent ratios to preserve an interval across notes.

**Gain and mix** have distinct roles. Each oscillator's gain scales its
signal by gain/255. The mix then crossfades from A alone at 0 to B alone
at 255. A value of 128 is nearly equal.

**Pulse width** is the fraction of a cycle spent high, in units of 1/256.
Try 64 for a quarter-cycle pulse or 128 for a square wave. Both widths
remain independently adjustable when the LFO modulates them.

**Ring modulation** multiplies the two gain-adjusted signals and divides
by 2048, bypassing the crossfade. Both gains matter. Two sine waves
produce sum and difference tones. Try 143 and 161 Hz with pulse waves
for the rougher character of the disk error sound.

**Hard sync** resets B whenever A wraps. Make B audible with the mix,
hold A steady and sweep B's tuning. Sync and ring can operate together.
Either the direct gate flags or the stored synth flags can enable them.

### Playing a recording {#clover-playing-a-recording}

Clover reads signed, two's-complement, 8-bit mono PCM from ARAM. Silence
is byte `0x00`. A standard unsigned 8-bit WAV uses `0x80` for silence.
Convert the audio and remove the container header before loading it.
The SDK's `furyaudio.py` converts WAV and AIFF sources to this format.

One source frame occupies one byte. One second at native speed costs
22,050 bytes. A 96 KiB bank holds about 4.46 seconds in total. All four
voices may read the same recording at different rates.

1. Set `START` to the first byte and `END` to the first byte **after**
   playback. All three pointers are byte offsets relative to ARAM.
2. For a loop, set `LOOP` inside the playback range. The first pass
   starts at `START`. Later passes restart at `LOOP`. Choose matching
   waveform levels and slopes at the seam to reduce clicks.
3. Set `RATE` to the number of source bytes advanced per frame in Q12.
   Use 2048 for half speed, 4096 for original speed or 8192 for double
   speed. Pitch and duration change together. A zero rate holds position.
4. Select PCM and any loop or interpolation flags, then trigger the note.
   Preserve the flags when releasing it.

For a sample rooted at key $r$, play key $n$ with
$\operatorname{round}(4096 \times 2^{(n-r)/12})$. CloverTracker uses
C4, key 60, as its root. Linear interpolation blends neighboring samples
using the fractional position. At a loop boundary the next tap comes
from `LOOP`. A one-shot holds the last tap at the boundary, emits its
final frame and raises the audio event. A later PCM note-off is harmless.

**Worked example.** Place 4410 bytes at offset `0x1000`. The full
exclusive end is `0x213A`. To play an attack of 700 bytes and repeat
the following 1400 bytes, set `LOOP = 0x12BC` and `END = 0x1834`.
Bytes past that end remain available in memory. Set `GATE = 0x1D` to
start with interpolation and looping, then `0x1E` to release.

### Envelopes, filtering and modulation {#clover-envelopes-filtering-and-modulation}

Both envelopes have linear attack, decay, sustain and release (ADSR).
A note-on resets phase, playback position, envelope levels, voice filter
state and LFO phase. Attack rises from zero to 2047. Decay reaches the
sustain level, which holds until note-off. Release falls from the current
level to zero, even when triggered during attack. Each timed segment
takes at least one frame. A completed amplitude release silences the
source. An effect tail can continue.

The amplitude envelope scales the signal by level/2048. A tracker
**gate** of 50% requests note-off halfway through the row. The chip's
`GATE` word carries commands and source flags. The sequencer or CPU
decides when to issue release.

**Cutoff** is a coefficient from 0 to 255, without a direct hertz scale.
Resonance emphasizes frequencies around the cutoff. Start around 64
and increase it while listening for peaks. The effective cutoff is the
base value plus filter envelope level times signed depth divided by
2047, plus any cutoff LFO. Clamp the result to 0–255. **Zero bypasses
the filter**, so keep a downward sweep above zero for a continuously
filtered sound.

| Mode | Response |
|:------|:------------------------------------------------------|
| 0 | Classic low-pass. One pole at zero resonance, two poles otherwise |
| 1, 2, 3 | Low-pass, band-pass, high-pass respectively |
| 4, 5 | Two cascaded low-pass stages |
| 6, 7 | Two cascaded band-pass or high-pass stages respectively |

A state-variable stage gives nominal 12 dB/octave low-pass or high-pass
roll-off. Cascading gives 24 dB/octave. A band-pass has 6 or 12 dB/octave
on each skirt. The filter retains eight fractional signal bits and bounds
its integrator states. For the classic one-pole response the update is
`low += (input - low) * cutoff / 256`.

**Try a plucked bass.** Choose low-pass mode 5, cutoff 44, resonance 70
and filter depth +130. Set filter attack, decay, sustain and release
to 32, 1800, 240 and 450. The cutoff quickly reaches 174 and settles
near 59. Use a longer amplitude envelope to hear the sound darken.

#### LFO {#clover-lfo}

Select sine, triangle, saw or square and set the rate in hundredths of
a hertz. For example, 500 means 5 Hz. A zero target, rate or depth
disables modulation. The LFO restarts on note-on. Let $m$ be the
signed waveform times depth divided by 2048.

| Target | Action |
|:----------------|:------------------------------------------------|
| 0 Off | No modulation |
| 1 Pitch | Multiply both tuned frequencies or PCM rate by $(512+m)/512$ |
| 2 Width | Add $m$ to both pulse widths, limited to 1–255 |
| 3 Cutoff | Add $m$ to the envelope-adjusted cutoff |
| 4 Amplitude | Multiply by $(512-\mathrm{depth}+m)/512$ for tremolo |

Try depth 4 for gentle vibrato or depth 48 for a slow pulse-width sweep.
Width only affects pulse oscillators.

### Drive, crusher and pan {#clover-drive-crusher-and-pan}

Drive scales the signal by $(16+\mathrm{drive})/16$. A value of 0 gives
unity gain, 16 gives double and 48 gives quadruple. Hard clipping limits
the result to $-2048$ through 2047. Soft saturation first maps a driven
value $x$ to $2048x/(2048+|x|)$, rounding off peaks even at unity gain.

The crusher discards 0–11 low bits from the 12-bit signal. Dropping
four bits leaves eight effective bits. The high byte holds a value for
one plus the specified number of frames. A hold byte of 3 updates every
four frames. Updates follow the global sample clock. Zero in both bytes
preserves the full stage precision and update rate.

Pan follows effects. The left gain is $(255-p)/255$ and the right gain
is $p/255$. Center is approximately 128. The four channels sum in a wider
accumulator per speaker. Master scales each sum by `MASTER / 510`
before clipping. At master 255, two full-scale voices panned to the same
side can fill the output range. Reduce master or oscillator gains if
chords clip.

## Effects and audio memory {#clover-effects-and-audio-memory}

Each voice has one effect slot after its crusher. The low byte of
`FX_PARAMS` is A and the high byte is B. The low byte of `FX_MIX` is
wet mix, from 0 for dry to 255 for fully processed. Its high byte is
Extra. All four controls are unsigned bytes.

| Slot | A | B | Extra |
|:--------------|:-------------|:-------------|:-----------------|
| 0 Bypass | Unused | Unused | Unused |
| 1 Delay | Time | Feedback | Unused |
| 2 Reverb | Size | Decay | Damping |
| 3 Chorus | Rate | Depth | Unused |
| 4 Phaser | Rate | Depth | Feedback |

**Delay.** With $W$ allocated words, the tap is
$\max(1,\lfloor W(A+1)/256\rfloor)$ frames back. Feedback is $B/256$.
The default 4096 words allow about 186 ms. A 16 KiB ring with A = 171
gives 5504 frames, about 250 ms. For a moderate echo use
`FX_PARAMS = 0x60AB` and `FX_MIX = 0x0040`.

**Reverb.** Two damped combs use $379+4A$ and $506+5A$ frames.
Decay scales feedback by $B/256$. Higher Extra increases damping.
A 211-frame all-pass stage diffuses the result.

**Chorus.** A triangle wave sweeps an interpolated delay between 192
and $192+B$ frames. Its frequency is $(A+1) \times 22050/1048576$ Hz.
A value of 47 gives about 1 Hz.

**Phaser.** Four all-pass stages use the same modulation rate formula.
B controls sweep depth and Extra sets feedback in units of 1/256.
A partial wet mix makes the moving cancellations audible.

All slots process silence after release and preserve history across
retriggers. Changing mode, base or allocated size resets that history.
A wet mix of zero still runs an enabled effect. Select bypass to free
its workspace.

### Planning ARAM {#clover-planning-aram}

DMA uses system addresses `0x300000` through `0x31FFFF`. Clover PCM
and sequence pointers use offsets from that base, split low word first
and high word second. For example, offset `0x12000` has low word
`0x2000`, high word 1 and DMA address `0x312000`.

**Effect addresses count 16-bit words.** Multiply `FX_BASE` by two to
obtain the ARAM byte offset. Each ring stores signed stage values in
aligned words. `X_FX_WORDS = 0` requests 4096 words. An explicit
allocation must fit within the 65,536-word memory.

| Effect | Minimum words | Minimum bytes |
|:------------------|----------------:|----------------:|
| Delay | 16 | 32 |
| Reverb | 4096 | 8192 |
| Chorus | 1216 | 2432 |
| Phaser or bypass | 0 | 0 |

#### Example layout {#clover-example-layout}

This example reserves 32 KiB for effects. It leaves 96 KiB for a score
and recordings. All ranges below include their last byte.

| ARAM byte range | Use | FX base | Words |
|:---------------------|:------------------|:----------|-------:|
| `00000–00FFF` | Score | — | — |
| `01000–17FFF` | PCM bank | — | — |
| `18000–19FFF` | Chorus | `C000` | 4096 |
| `1A000–1BFFF` | Reverb | `D000` | 4096 |
| `1C000–1FFFF` | Delay | `E000` | 8192 |

Disable a slot before moving its ring. Set base and size, write its
parameters, then enable it. Keep every ring separate from other rings,
sample regions and the **whole** score. The core checks configured sample
spans, active rings and the current score record. Only the software
knows the full score length. Keep DMA away from live regions.

Clover has priority at the sample edge. Each PCM tap, effect word read or
write and sequencer word fetch reserves an additional ARAM tick ahead of
DMA. Interpolation uses two taps. Reading a score delta costs two words
and the remaining event costs two more. The emulator accounts for these
accesses together at the frame boundary.

## Stereo output {#clover-stereo-output}

The DAC quantizes each channel to signed 8-bit audio. Two deterministic
random draws supply triangular dither. Exact zero mix or zero master
produces DAC silence while still advancing the generator. Quiet nonzero
signals retain dither. Filter history may take a short time to settle
after the last sound.

A two-pole Butterworth low-pass follows the DAC. It uses Q24 coefficients
and 16 fractional bits of signal history. Mode changes clear both
channels' histories. The output filter acts on the entire mix and has no
resonance control. It reduces high-frequency energy but cannot remove
aliasing already folded into lower frequencies.

| Mode | Setting | At 6 kHz | At 10 kHz |
|:------|:--------------------|----------:|-----------:|
| 0 | 8 kHz, default | $-0.33$ dB | $-19.50$ dB |
| 1 | Bypass | 0 dB | 0 dB |
| 2 | 6 kHz | $-3.01$ dB | $-27.78$ dB |
| 3 | 7 kHz | $-1.15$ dB | $-24.63$ dB |
| 4 | 9 kHz | $-0.06$ dB | $-12.38$ dB |

These are guest PCM measurements relative to bypass. The Mac frontend
retains 16-bit line output. The CLI rounds it to unsigned 8-bit stereo
WAV. Use **Hardware $\rightarrow$ Clover Output Filter** in the emulator or pass
`--output-filter` with `off`, `6000`, `7000`, `8000` or `9000` to
`fm16`. A guest can change the setting at runtime.

## Register reference {#clover-registers}

Register addresses and voice block offsets are hexadecimal. Values and bit
numbers are decimal unless prefixed by `0x`. Use aligned 16-bit loads
and stores. Program the patch before the trigger. A group of CPU stores
can span a sample boundary. Clover processes due score commands before
rendering the voices on that boundary.

### Global registers {#clover-global-registers}

| Address | FuryASM name | Meaning |
|:---------|:------------------|:--------------------------------------|
| F20500 | `MASTER` | Low byte 0–255, zero mutes |
| F20502 | `SAMPLES` | Read frame counter bits 0–15 |
| F20504 | `SAMPLES_H` | Read frame counter bits 16–31 |
| F20506 | `SEQ` | Score start byte offset, low word |
| F20508 | `SEQ_H` | Score start byte offset, high word |
| F2050A | `PLAY` | Write 1 to start or restart, 0 to stop. Reads zero after end |
| F2050C | `SOUND_ERR` | Error flag. Write zero to clear |
| F2050E | `OUTPUT_MODE` | Global filter mode 0–4. Unknown values use mode 0 response |
| F20510 | `X_INDEX` | Voice in high byte, extended control index in low byte |
| F20512 | `X_DATA` | Read or write selected control, then increment index |
| F20514 | `PROGRAM_ID` | Select slot 0–127 |
| F20516 | `PROGRAM_CMD` | Write 0–3 to recall or 4–7 to store |
| F20518 | `SEQ_TEMPO` | Q8 speed multiplier. Both 0 and 256 mean unity |
| F2051A | `SEQ_RESERVE` | Bits 0–3 exclude voices from automatic note allocation |
| F2051C | `SEQ_ACTIVE` | Read bits 0–3 for active amplitude envelopes, including release |

The clock runs even with every voice silent. Read high, low, then high
again and retry if the two high words differ. For short delays, subtract
a saved low word from the current low word with 16-bit wraparound. Keep
the interval and polling gap within one wrap, about 2.97 seconds.

### Voice blocks {#clover-voice-blocks}

The four bases are `F20540`, `F20570`, `F205A0` and `F205D0`. Add
`0x30` per voice. Prefix each field below with `V0_` through `V3_`.
For example, `V2_PAN` is at `F205A8`. A pointer pair occupies four
bytes, with the second register carrying the suffix `_H`.

| Offset | Field | Encoding |
|:---------|:---------------|:-----------------------------------------|
| 00 | `GATE` | Trigger, release and source flags |
| 02 | `FREQ_A` | Oscillator A frequency times 16 |
| 04 | `FREQ_B` | Oscillator B frequency times 16 |
| 06 | `MIX` | B weight, 0–255 |
| 08 | `PAN` | Left to right, 0–255 |
| 0A, 0C | `START` | First PCM byte |
| 0E, 10 | `END` | Exclusive PCM end, at most 131072 |
| 12, 14 | `LOOP` | PCM loop restart byte |
| 16 | `RATE` | PCM step, unsigned Q12 |
| 18 | `ATTACK` | Amplitude attack frames |
| 1A | `RELEASE` | Amplitude release frames |
| 1C | `WAVES` | A in low nibble, B in next nibble |
| 1E | `DECAY` | Amplitude decay frames |
| 20 | `SUSTAIN` | Amplitude level 0–2047 |
| 22 | `FILTER` | Low cutoff, high resonance |
| 24 | `DRIVE` | Low byte sets additional gain in sixteenths |
| 26 | `CRUSH` | Low byte sets bits lost, high sets extra hold |
| 28 | `FX` | Low slot ID, bits 8 and 9 for score PCM and loop |
| 2A | `FX_PARAMS` | Low A, high B |
| 2C | `FX_MIX` | Low wet mix, high Extra |
| 2E | `FX_BASE` | Effect start in ARAM words |

#### GATE commands {#clover-gate-commands}

| Bit | Mask | Function |
|:----|:---------|:---------------------------------------------|
| 0 | `0x01` | Note on, restart voice and reset phases |
| 1 | `0x02` | Begin release |
| 2 | `0x04` | PCM source when set, synthesizer when clear |
| 3 | `0x08` | Loop PCM at exclusive end |
| 4 | `0x10` | Linear PCM interpolation |
| 5 | `0x20` | Ring modulation |
| 6 | `0x40` | Hard sync |

The chip consumes and clears bits 0 and 1 each frame. The remaining
flags persist until overwritten. For direct programming use `0x01/0x02`
for synth on/off, `0x05/0x06` for plain PCM, `0x15/0x16` for interpolated
PCM and `0x1D/0x1E` for interpolated loops. A zero write alone does
not issue release. For sequenced voices store ring and sync in
`X_SYNTH`, because score note commands replace the gate word.

### Indexed controls {#clover-indexed-controls}

Select `(voice << 8) + index` in `X_INDEX`. Each successful `X_DATA`
access advances by one. Select the next voice explicitly after index 17.
The index is shared. Serialize access between cores and interrupt handlers.
Invalid reads return zero and set `SOUND_ERR`. Invalid writes also set
the flag.

The index column below is **decimal**. The names label control numbers,
not separate MMIO addresses. Ranges are the SDK's accepted settings.
Use the numeric indices in FuryASM.

| Index | Name | Range or flags | Reset |
|:------|:------------------|:--------------------------|------:|
| 0 | `X_PW_A` | 1–255 | 128 |
| 1 | `X_PW_B` | 1–255 | 128 |
| 2 | `X_GAIN_A` | 0–255 | 255 |
| 3 | `X_GAIN_B` | 0–255 | 255 |
| 4 | `X_TUNE_A` | 2048–8192 | 4096 |
| 5 | `X_TUNE_B` | 2048–8192 | 4096 |
| 6 | `X_SYNTH` | 1 ring, 2 sync, 4 soft. Combine by OR | 0 |
| 7 | `X_FILTER_MODE` | 0–7 | 0 |
| 8 | `X_F_ATTACK` | 0–4410 frames | 0 |
| 9 | `X_F_DECAY` | 0–11025 frames | 0 |
| 10 | `X_F_SUSTAIN` | 0–2047 | 2047 |
| 11 | `X_F_RELEASE` | 0–11025 frames | 0 |
| 12 | `X_F_DEPTH` | $-255$ to +255, signed word | 0 |
| 13 | `X_LFO_WAVE` | 0 sine, 1 triangle, 2 saw, 3 square | 0 |
| 14 | `X_LFO_TARGET` | 0 off, 1 pitch, 2 width, 3 cutoff, 4 amplitude | 0 |
| 15 | `X_LFO_RATE` | 0–2000 hundredths of a hertz | 0 |
| 16 | `X_LFO_DEPTH` | 0–255 | 0 |
| 17 | `X_FX_WORDS` | 0 default or explicit ring length | 0 |

For example, write `0x010D` to `X_INDEX`, then 1, 2, 360 and 55 to
`X_DATA`. Voice 1 now has triangle pulse-width modulation at 3.60 Hz
with depth 55. To set voice 1 filter depth to $-64$, select `0x010C` and
write `0xFFC0`. Hardware accepts raw words. Validate ranges in software.

## Presets and autonomous playback {#clover-presets-and-autonomous-playback}

### Storing an instrument {#clover-storing-an-instrument}

Choose a program slot with `PROGRAM_ID`. Write 4 plus the voice number
to `PROGRAM_CMD` to store that voice, or just the voice number to
recall into it. For example, select slot 7, write command 4 to capture
voice 0, then command 2 to load it into voice 2.

A preset holds the 23 words following `GATE` and the 18 indexed words.
Slots are volatile and initially empty. Recall does not start a note,
copy sample data or restore oscillator phase, envelope progress or echo
history. Reassign a recalled memory effect's base before sharing the
patch across voices. Two enabled rings cannot overlap. An empty recall,
out-of-range program or invalid command sets the error flag.

### Score format {#clover-score-format}

Write eight-byte records in little-endian order to ARAM. Set the
`SEQ` pair to the first record's byte offset, select tempo and reserved
voices, clear stale events and write 1 to `PLAY`. A new start resets
the loop and logical note assignments. Set the desired tempo explicitly
when restarting. The player reads event timing autonomously.

| Byte | Size | Field |
|:------|:----------|:------------------------------------------|
| 0 | 4 bytes | Unsigned delta from the preceding event, in frames |
| 4 | 1 byte | Opcode |
| 5 | 1 byte | Physical voice 0–3, or logical ID for automatic notes |
| 6 | 2 bytes | Unsigned argument interpreted by opcode |

In assembly the four words are delta low, delta high, opcode plus
256 times channel, and argument. For example,
`.word 11025,0,0x0201,7040` waits half a second at unity tempo and
starts A4 on voice 2. Use channel zero for global commands.

| Op | Command | Argument and behavior |
|:----|:--------------|:------------------------------------------|
| 0 | End | Stop and signal the audio event |
| 1 | Note on | Set pitch or PCM rate and retrigger |
| 2 | Note off | Begin release, argument ignored |
| 3 | Retune | Change pitch or rate without retriggering |
| 4 | Tempo | Set speed for subsequent deltas |
| 5 | Program | Recall slot 0–127 on the selected voice |
| 6 | Controller | High byte selects field, low byte supplies value |
| 7 | Loop start | Total passes, 1–65535 |
| 8 | Loop end | Repeat from just after loop start until passes run out |
| 9 | Auto on | Channel is logical ID 0–255. Argument is pitch or rate |
| 10 | Auto off | Release the current owner of the logical ID |

**Timing.** With tempo $T$ a positive delta $d$ takes
$\max(1,\lfloor 256d/T\rfloor)$ frames. Tempo zero uses 256. A value
of 512 doubles speed, and 128 halves it. The first delta is fetched at
start. Changing tempo leaves already scheduled events in place. Zero
deltas execute in order on the same frame. There is one loop level and
a limit of 128 events per frame, including end. End a score outside all
loops. The SDK also bounds duration calculation to one million expanded
events.

**Source.** With `FX` bit 8 clear, notes and retunes write both synth
frequency words. With bit 8 set they write the PCM rate. Sequenced PCM
uses interpolation and takes loop enable from bit 9. For example,
`FX = 0x0301` selects looping PCM through a delay. Direct CPU triggers
use `GATE` flags independently.

**Controllers.** Selectors 0–17 write a zero-extended byte to the indexed
control. Use direct `X_DATA` writes or a preset for negative depth and
values above 255. Selectors 32–37 change mix, pan, cutoff, resonance,
drive and wet mix respectively. They preserve the neighboring byte.
For example, `0x2360` selects 35 and sets resonance to 96.

**Allocation.** An automatic note first looks for the same logical ID,
then the lowest-numbered idle unreserved voice, then the oldest eligible
note. Ties favor the lower voice number. The chosen voice keeps its patch.
A stolen ID's later release is ignored. If all voices are reserved the
automatic note is skipped. Explicit voice commands can still address
reserved voices. A direct gate write takes back ownership. For three
music voices and one dedicated effect voice set `SEQ_RESERVE = 8`.

**Stopping.** Writing zero to `PLAY` stops scheduling. Neither this
write nor an end record releases held notes. Schedule note-offs before
end or issue them directly. `SEQ_ACTIVE` includes envelope release but
excludes effect tails and the final output filter.

### Events and error handling {#clover-events-and-error-handling}

The audio event is bit 13, mask `0x2000` (8192). It signals score end,
score processing errors and one-shot PCM completion or invalid playback.
Events are shared and can coalesce. A wakeup alone does not identify
which voice finished.

1. Clear the stale edge by writing the mask to `ACK0` on core 0 or
   `ACK1` on core 1. Clear `SOUND_ERR` separately.
2. Start playback and check `SOUND_ERR` immediately. A score start
   beyond offset 131064 fails before playback and need not wake a waiter.
3. Use `wait 8192` or poll the core's pending register. Acknowledge
   the edge and inspect `PLAY`, `SEQ_ACTIVE` and `SOUND_ERR` together.
   If other one-shots are running, continue checking for the expected
   completion.

An invalid sample position silences that voice. A bad effect allocation
passes dry signal. Invalid opcodes, loops, program recalls or event
overflow during playback stop the sequencer. Register and effect errors
can set `SOUND_ERR` without generating a completion event. Correct the
fault before clearing the flag.

## Operating Clover from Gemini-16 {#clover-assembly}

### Addressing a device {#clover-addressing-a-device}

FuryASM supplies register symbols from the FM-16 contract. Use an even
register and its adjacent odd register as a pointer pair. The even
register holds the low word. In both listings R12 is zero and R13 holds
`MODEL >> 16`, or `0x00F2`. This makes the pointer `0xF20000`.
The instruction `st r0,[r12],V0_GATE-MODEL` stores R0 at byte offset
`0x0540`, reaching `0xF20540`. Use `ld` with the same addressing
form to read back a register. The examples run on core 0.

Each listing is a complete file. Both assume a fresh boot from the
current FuryOS ROM. Its startup music uses Clover and ARAM. The
`quiet` loop waits until frame 51,000, just after the release tail,
before taking control. This shortcut assumes entry before the first
low-word rollover. In a running application coordinate ownership with
the existing player, check both counter words and initialize every
setting you rely on.

### Example 1 — A lead note {#clover-example-1-a-lead-note}

Save this listing as `lead.asm`. The two oscillators differ by 2 Hz.
The filter word packs resonance 64 and cutoff 128. Index zero selects
voice 0 pulse width A. Writing 64 gives a quarter-cycle pulse.

The gate goes on **last**. The CPU waits 11,025 frames, requests release
and halts. Clover continues the roughly 150 ms release independently.
Polling keeps the example short. In a game use elapsed frames or the
sequencer so the CPU can do other work.

~~~asm
.section PRAM
ldi r12,0
ldi r13,MODEL>>16
quiet:
ld r0,[r12],SAMPLES-MODEL
ldi r1,51000
cmp r0,r1
jnc quiet

ldi r0,224
st r0,[r12],MASTER-MODEL
ldi r0,128
st r0,[r12],V0_PAN-MODEL
ldi r0,0x0013
st r0,[r12],V0_WAVES-MODEL
ldi r0,440*16
st r0,[r12],V0_FREQ_A-MODEL
ldi r0,442*16
st r0,[r12],V0_FREQ_B-MODEL
ldi r0,96
st r0,[r12],V0_MIX-MODEL
ldi r0,0x4080
st r0,[r12],V0_FILTER-MODEL
ldi r0,110
st r0,[r12],V0_ATTACK-MODEL
ldi r0,2205
st r0,[r12],V0_DECAY-MODEL
ldi r0,1500
st r0,[r12],V0_SUSTAIN-MODEL
ldi r0,3308
st r0,[r12],V0_RELEASE-MODEL

ldi r0,0
st r0,[r12],X_INDEX-MODEL
ldi r0,64
st r0,[r12],X_DATA-MODEL
ldi r0,1
st r0,[r12],V0_GATE-MODEL
ld r2,[r12],SAMPLES-MODEL
hold_note:
ld r0,[r12],SAMPLES-MODEL
sub r0,r2
ldi r1,11025
cmp r0,r1
jnc hold_note
ldi r0,2
st r0,[r12],V0_GATE-MODEL
halt
~~~

#### Variations to try {#clover-variations-to-try}

- Change `0x0013` to `0x0023` to replace triangle B with saw.
- Change the final gate pair from 1 and 2 to 33 and 34 for ring
  modulation. Try 440 and 660 Hz for an audible difference tone.
- Before note-on select index 13 and write 0, 1, 500 and 4 through
  `X_DATA`. Listen for 5 Hz vibrato. Index auto-increment lets you
  load all four parameters after one selection.

### Example 2 — A sampled instrument and a score {#clover-example-2-a-sampled-instrument-and-a-score}

Save this listing as `loop.asm`. It contains the entire recording and
score in the first DRAM section. The operating system loads those
bytes into DRAM at `0x100000`. DMA channel 3 transfers them to
`0x300000`. The length is in bytes. Control value 5 starts an
incrementing word transfer, so the length is even. DMA 3 completion
uses event mask 64. Check its own error register before enabling audio.

Seven eight-byte score records occupy offsets 0–55. The following
14 signed bytes make one cycle of a small waveform. The assembly
expressions subtract the score label to produce ARAM-relative offsets
56 and 70. Little-endian word `0x3000` contributes bytes 0 and 48.

The guest stores the PCM setup in slot 7. A program-change event recalls
it. The outer **score loop** repeats a two-pitch phrase twice. The inner
**PCM loop** repeats a single waveform cycle for as long as the voice
sounds. Rate 1024 advances one quarter byte per frame, giving
$22050 / (14 \times 4) = 393.75$ Hz. Rate 1536 raises pitch by a fifth.
Each release has 1102 frames before the loop boundary. The only expected
audio completion here is the score end. The fixed layout guarantees a
valid score start. The program halts after the wait, so it leaves the
completion edge pending.

~~~asm
.section PRAM
ldi r12,0
ldi r13,MODEL>>16
quiet:
ld r0,[r12],SAMPLES-MODEL
ldi r1,51000
cmp r0,r1
jnc quiet

; First DRAM bytes to first ARAM bytes.
ldi r0,0
st r0,[r12],D3_SRC-MODEL
st r0,[r12],D3_DST-MODEL
st r0,[r12],D3_LEN_H-MODEL
ldi r0,0x10
st r0,[r12],D3_SRC_H-MODEL
ldi r0,0x30
st r0,[r12],D3_DST_H-MODEL
ldi r0,finish-score
st r0,[r12],D3_LEN-MODEL
ldi r0,64
st r0,[r12],ACK0-MODEL
ldi r0,5
st r0,[r12],D3_CTRL-MODEL
wait 64
ld r0,[r12],D3_ERR-MODEL
ldi r1,0
cmp r0,r1
jnz failed

ldi r0,0
st r0,[r12],SEQ-MODEL
st r0,[r12],SEQ_H-MODEL
st r0,[r12],SEQ_TEMPO-MODEL
st r0,[r12],V0_START_H-MODEL
st r0,[r12],V0_END_H-MODEL
st r0,[r12],V0_LOOP_H-MODEL
st r0,[r12],V0_FILTER-MODEL
st r0,[r12],SOUND_ERR-MODEL
ldi r0,waveform-score
st r0,[r12],V0_START-MODEL
st r0,[r12],V0_LOOP-MODEL
ldi r0,finish-score
st r0,[r12],V0_END-MODEL
ldi r0,0x0300
st r0,[r12],V0_FX-MODEL
ldi r0,224
st r0,[r12],MASTER-MODEL
ldi r0,128
st r0,[r12],V0_PAN-MODEL
ldi r0,64
st r0,[r12],V0_ATTACK-MODEL
ldi r0,2047
st r0,[r12],V0_SUSTAIN-MODEL
ldi r0,512
st r0,[r12],V0_RELEASE-MODEL

ldi r0,7
st r0,[r12],PROGRAM_ID-MODEL
ldi r0,4
st r0,[r12],PROGRAM_CMD-MODEL
ldi r0,8192
st r0,[r12],ACK0-MODEL
ldi r0,1
st r0,[r12],PLAY-MODEL
wait 8192
ld r0,[r12],SOUND_ERR-MODEL
ldi r1,0
cmp r0,r1
jnz failed
ldi r7,0x600d
halt
failed:
ldi r7,0xdead
halt

.section DRAM
score:
.word 0,0,5,7
.word 0,0,7,2
.word 0,0,1,1024
.word 5512,0,3,1536
.word 5513,0,2,0
.word 1102,0,8,0
.word 0,0,0,0
waveform:
.word 0x3000,0x7058,0x5870,0x0030,0xa8d0,0x9090,0xd0a8
finish:
~~~

### Assemble, boot and check the results {#clover-assemble-boot-and-check-the-results}

Save the two files in the repository root. With Python 3, CMake and the
FM-16 build prerequisites installed, run the following there.

~~~sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target fm16 furyos
python3 sdk/disk.py lead.asm build/lead.f32
python3 sdk/disk.py loop.asm build/loop.f32
build/fm16 build/furyos.bin 96000000 \
  --disk build/lead.f32 --audio build/lead.wav
build/fm16 build/furyos.bin 96000000 \
  --disk build/loop.f32 --audio build/loop.wav
~~~

Each command runs four emulated seconds and captures 88,200 stereo
frames, including the startup fanfare. The lead begins about 2.31 seconds
in. Listen for one held note with a smooth release. The second file
should play two repetitions of a rising interval. Both programs should
report `fault 0`. In the second program core 0 leaves R7 at `600d`
on success or `dead` on detected failure. In the Mac emulator, mount
either disk and restart to hear it through the current output setting.

### Using the SDK and CloverTracker {#clover-using-the-sdk-and-clovertracker}

The SDK can prepare larger assets while the guest still controls
playback. The following commands run from the repository root after
a full build.

~~~sh
python3 sdk/clovertracker.py studio/Firefly.clover check
python3 sdk/clovertracker.py studio/Firefly.clover wav \
  -o build/firefly-guide.wav
python3 sdk/clovertracker.py studio/Firefly.clover editor \
  -o build/firefly-guide.f32
~~~

The WAV export boots a native preview player and removes the startup
portion. The editor disk boots CloverTracker under FuryOS. Press Return
to play the song. Press F to cycle through Sound, FX, Osc and Mod.
Select a field with W/E and adjust it with R/T. In FuryStudio on the
Mac, choose **File $\rightarrow$ Open Firefly Demo**. Use the Source page to set
loop markers or trim PCM. Use Mod to inspect the filter and LFO.

#### Moving a patch into a guest {#clover-moving-a-patch-into-a-guest}

A raw patch omits the gate command. Version 1 is 38 bytes from
`FREQ_A` through `CRUSH`. Version 2 is 46 bytes and includes the four
effect registers. Version 3 is 82 bytes and appends 18 indexed words.
Load the first 23 words of a v3 patch into the ordinary register block,
select the voice at index zero, then stream the remaining 18 words
through `X_DATA`. Writing all 82 bytes linearly would overwrite the
next voice. Restore default controls when loading older formats over an
existing instrument.

A raw patch references recordings by address. Install its PCM bank and
reserve effect memory before enabling playback. A Mac `.clovervoice`
instrument can carry its own PCM. The preview guest initializes slots
0–3 from its four startup voices. A custom guest can fill all 128 slots.
Standard MIDI input is converted to native events by host software.

## Troubleshooting and further reading {#clover-troubleshooting-and-further-reading}

| Symptom | What to check |
|:---------------------|:-------------------------------------------|
| Silence | Set master, pan, oscillator gains or PCM rate, sustain and a valid trigger. Check `SOUND_ERR`. |
| Sound ends immediately | Verify exclusive end, rate, envelope sustain and note-off timing. |
| Wrong sample or noisy data | Check signed PCM, header removal, DMA completion and byte offsets. |
| Click at each loop | Match amplitude and slope at the seam. Check the exclusive end and enable interpolation. |
| A preset changes another voice | Check the 48-byte stride, indexed writes and effect ring aliases. |
| Release changes the timbre | Preserve PCM, interpolation, loop, ring and sync flags in the release command. |
| Missing echo | Check wet mix, word addressing, ring size and overlap. Let the tail finish before changing the slot. |
| Score stops early | Check loop pairing, program validity, channel IDs, 128-event limit and remaining ARAM. |
| Sound persists after stop | Release held gates. Allow envelope, effect and output filter tails to decay. |
| Harsh peaks or hiss | Compare bypass and 8 kHz output, reduce master and drive, then isolate noise oscillators and crusher settings. |

### Repository references {#clover-repository-references}

Paths are relative to the FM-16 repository root. This chapter is self-contained for printing.

- `docs/Reference.md` and `spec/contract.py` give the generated names
  and addresses.
- `docs/Clover.md` records output measurements and fixed-point details.
  `docs/Decisions.md`, entries 027–030, records compatibility decisions.
- `core/clover.cpp` implements voices, effects, the sequencer and DAC.
- `firmware/chime.inc` programs the four-voice startup fanfare.
- `sdk/cloverplay.asm` loads a disk asset and four register tables.
- `tests/clover_score.asm` demonstrates reserved voices and allocation.
- `docs/FuryStudio.md` covers editing, import, export and disk exchange.
- `docs/audio/firefly.wav` is a rendered listening example.

\clearpage

# Optional FuryDrive extension {#furydrive-extension}

The December 23 expansion specification describes a design for an
external F32 and HD-256 on the FuryLink bus, not confirmed implemented
behavior. Consult your current repository before targeting either.
The existing internal FuryDisk remains the compatibility baseline.

| Feature | F32 (design) | HD-256 (design) |
|:---|:---|:---|
| Capacity | 32 MiB | 256 MiB |
| Sectors | 65,536 | 524,288 |
| Sector size | 512 bytes | 512 bytes |
| Media rate | 512 KiB/s | 2 MiB/s |
| Nonsequential seek | 30 ms | 8 ms |
| Filesystem | FuryFS1 | FuryFS2 |
| Image extension | .f32 | .f256 |

Proposed FuryLink device ID 8, slot window F10000 + 100 hex times
the slot number. Do not write to unconfirmed register assignments.
The existing common slot registers are described in the system chapter.

| Offset (hex, proposed) | Suffix | Purpose |
|:---|:---|:---|
| 40 | FD_TYPE | Medium type |
| 42 | FD_SECTOR_BYTES | Sector size |
| 44/46 | FD_CAP_LO/HI | Sector count |
| 48/4A | FD_LBA_LO/HI | Start sector |
| 4C | FD_COUNT | Requested sector count |
| 4E | FD_FLAGS | Presence, busy, ready, done, error, dirty |
| 50 | FD_ERROR | Error code |
| 52 | FD_DONE | Whole sectors completed |
| 54/56 | FD_GEN_LO/HI | Media generation |
| 58 | FD_OUT_FREE | Available write FIFO space |

The design uses a sector FIFO with CPU or DMA accesses and no
bus-master bypass. Named volumes and aliases replace drive letters.
Storage calls retain earlier compatibility where possible. The
expansion specification should govern implementation and any further
ROM or disk-format references; do not assume proposed selectors are
accepted by the current ROM.

# Reference sources and edition maintenance

The detailed tables and assembly examples in this manual are adapted
from the following saved FM-16 project documents:

- FM-16_Programmers_Guide.md — system architecture and Gemini-16,
  December 20, 2026.
- Prism_Programmers_Guide(1).md — graphics and Gemini-16,
  December 20, 2026; latest saved copy of the Prism guide.
- Clover_Programmers_Guide.md — synthesis, sampling and Gemini-16,
  December 20, 2026.
- FM-16_Hardware_and_Emulator_Specification.md — initial design.
- FM-16_Software_and_SDK_Roadmap.md — planned SDK and debugger.
- FM-16_FuryDrive_FuryFS2_and_FuryOS_Specification.md — proposed
  December 23 expansion.

In the current repository, verify against the contract rather than
changing silicon or emulation semantics to match a printed manual:

| Repository source | Role |
|:---|:---|
| spec/contract.py | Canonical opcode/register IDs and generated definitions |
| docs/Reference.md | Generated reference tables |
| docs/FurySDK.md | CLI usage, formats, toolchain |
| docs/FuryOS.md | Monitor and firmware service ABI |
| docs/Decisions.md | Architecture compatibility decisions |
| docs/system/examples/ | Known-good assembly examples |
| docs/video/ | Prism examples |
| docs/audio/ | Clover examples |
| tests/ | Executable behavioral specifications |
| firmware/ | Actual ROM routines and loader |
| core/ | Timing, CPU and peripherals |

Update the printed reference when the contract or accepted ABI changes.
Record the Git commit used to regenerate it. The debugger companion plan
describes how to connect source labels, instruction execution and
peripheral inspection without changing guest timing.
