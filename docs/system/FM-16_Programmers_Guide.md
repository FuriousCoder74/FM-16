---
title: "FM-16 Computer System"
subtitle: "System architecture and Gemini-16 programming guide"
author: "Furio Systems / FM-16"
date: "20 December 2026"
lang: en-US
fontsize: 11pt
geometry: margin=1in
toc: true
toc-depth: 2
numbersections: true
colorlinks: true
linkcolor: blue
header-includes:
  - \usepackage{microtype}
  - \setlength{\emergencystretch}{3em}
---

<!-- From docs/system
pandoc FM-16_Programmers_Guide.md --toc -N -o FM-16.pdf
pandoc FM-16_Programmers_Guide.md --toc -N -s --embed-resources -o FM-16.html
-->

\clearpage

# Meet the FM-16

In the scene below, one Gemini-16 core reads the controls. The other
calculates where the boat and waves should appear. A DMA channel moves
the results into video memory. Prism draws the next frame while Clover
plays the soundtrack. Each part of the machine has a job, and the program
decides when to hand over the results.

![Tidepool, running as a native FuryOS program.](../tidepool.png){width=78%}

## At a glance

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

Start with [a complete program](#first), or turn to the [instruction
tables](#isa) and [system registers](#system). This edition covers the
revision 1 machine and FuryOS 2.0. Addresses and opcode IDs in tables
are hexadecimal. Counts and time intervals are decimal unless marked.

\clearpage

# Your first program {#first}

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

## Assemble and boot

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

## What the six instructions do

R12:R13 holds the I/O base. R10:R11 points at the first character.
Each pair stores its low word first. The assembler knows `MODEL` from
the register registry. It resolves `greeting` from the label. The string
ends with an explicit line feed and zero byte.

`INT 0` prints through the ROM, using R8:R9 as its cursor. `INT 1`
ends the application. Use `HALT` only when a core should stay stopped.
A top-level `RET` would try to pop a return address the loader never pushed.

\clearpage

# Addressing the machine

The FM-16 has a 24-bit byte address space. A 16-bit word occupies
two bytes, least significant byte first. Align words and instructions to
even addresses. Byte operations can address either half of a word.

## Global memory map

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

## One location, two ways to name it

Suppose a framebuffer begins 65,536 bytes into VRAM. Program Prism's
`BACK` and `BACK_H` with 0000 and 0001. Program a DMA destination
with 0000 and **0021**. Prism expects an offset from its own memory
base. DMA expects the global address 210000. The same distinction
applies to Clover sample offsets and the ARAM bus base 300000.

\clearpage

# Inside a Gemini-16 core

## Registers and pointers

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

## Flags and comparisons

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

# The instruction set {#isa}

## Encoding and notation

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

## Moving data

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

## Arithmetic, logic and shifts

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

## Branches, calls and the stack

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

## Machine control and communication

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

# The system controller {#system}

Load R12 with zero and R13 with 242 (F2 hex). Then
`ld r0,[r12],CORE_STATUS-MODEL` reads the word at F2001A.
The table gives absolute addresses. R means read, W write and RW both.

## Identification and core control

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

# Working with both cores

Each core has one outgoing FIFO and sees its peer's FIFO as incoming.
Each holds 32 words. Write a shared buffer first, then send its index.
Let the receiver send the index back before reusing the buffer. A DMA
producer must also wait for the transfer to finish before sending.

## A complete request and reply {#worker}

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

# Events, interrupts and faults

## Pending events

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

## Waiting for the next frame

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

## Interrupt entry and return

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

## Application handlers

Use `INT 2` with R0 equal to the hardware vector and R2:R3 pointing at
an even PRAM address. Address zero removes the handler. Install on the
core that will receive it. Vector 14 belongs to the ROM. Check R0 for
zero before enabling the MASK bit and executing EI.

The dispatcher supplies the vector in R0 and its bit mask in R1. It
restores R0–R5. Save any other registers you change. Service the device,
acknowledge the event and return promptly. Avoid blocking pipe writes
and file operations in an interrupt handler.

## Diagnosing faults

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

# Clocks and timers

At 24 million master ticks per second, a millisecond is 24,000 ticks.
A frame lasts 400,000 ticks. Each physical line takes 1,000. Clover
emits 22,050 stereo frames per second, averaging 367.5 per video frame.
Use its sample counter for audio scheduling instead of assuming every
display frame contains the same number of samples.

## Timer registers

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

## A complete one-millisecond delay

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

## A complete frame interrupt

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

# Timing a program

Core 0 uses even master ticks. Core 1 uses odd ticks. Each has 12 million
execution slots per second, or 200,000 per display frame. Stopping a
worker leaves its slots idle. A core fetches one instruction word per
slot and spends additional slots executing it.

## Counting slots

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

## Contention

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

# Direct memory access {#dma}

Each channel moves data independently through a 16-byte buffer. Use a
channel to transfer data between memory regions or stream through a
supported device port. Reserve the channel until its operation finishes.

## Channel registers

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

## Control word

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

## A complete DMA round trip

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

## Choosing endpoints

| Source or destination | DMA access |
|:---------------------|:-------------------------------------------|
| DRAM, VRAM, ARAM, LUT | Read or write in byte or word units |
| ROM | Read only. Useful for fixed-source fills |
| PRAM | Loader writes while unlocked. No DMA source reads |
| Prism | COLOR, LUT_DATA, CUR_DATA, CUR_COLOR, ICON_DATA and ICON_COLOR |
| Clover | X_DATA, using X_INDEX to select the first field |
| FuryLink | IN as source and OUT as destination, subject to device direction |
| Disk | FIFO on the disk controller's selected channel |

Port addresses must be fixed and transfers word-wide. Set the device's
index before starting the channel. The port may advance its internal
index even though its bus address stays fixed. Keep other writers away
from both the index and data port until completion.

## Useful control values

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

# FuryDisk 32

A disk has 65,536 sectors numbered 0–65535. The controller transfers
512 bytes per sector at 524,288 bytes/s. A first or nonsequential access
adds 720,000 master ticks (30 ms). Sequential reads are particularly
valuable for streamed music and animation.

## Disk registers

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

## Issuing a transfer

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

# FuryOS and storage formats

## Expansion storage

The internal F32 remains the cold boot source. `VOLUMES` lists the
optional F32 and HD-256 cards. Use `COPY DISK:/BOOT.EXE LINK2:/DEMO.EXE`
and `RUN LINK2:/DEMO.EXE` to launch a copy. The [FuryOS reference](../FuryOS.md)
covers names, aliases, FAT geometry and extended calls.

## Launching a file

`DISKLOAD` starts the root BOOT.EXE. `RUN NAME` starts a file in the
working directory. `RUN` reopens the last successful launch on the same
disk insertion, restoring its declared segments. Other memory may retain
earlier data. `RESET` clears the monitor screen. `HELP FILES` lists file
commands. Use `DIR`, `CD`, `TYPE`, `COPY`, `REN` and `MD` to work with
files. `DEL NAME YES` deletes a resource. `FORMAT YES` rebuilds filesystem
metadata and loses access to existing files. Test on disposable copies.

## The executable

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

## Memory to reserve

Keep 13FC80–13FEFF available to FuryOS. A stack at 140000 has 256
bytes above this area. Place a deeper stack below it. File services use
120000–1297FF and DMA 1. INT 0 uses DMA 0. Check both stacks and
all active buffers before giving a worker a new task.

\clearpage

## ROM service directory

| Instruction | Interface |
|:------------|:--------------------------------------------------|
| `INT 0` | Print a NUL-terminated PRAM or ROM string at R10:R11. R12:R13 = F20000. Keep cursor R8:R9. R0–R7 are scratch |
| `INT 1` | Return Core 0 to the monitor or reload the desktop after an INT 5 launch. On Core 1 stop the worker |
| `INT 2` | Install a per-core interrupt callback, preserving R1–R13 |
| `INT 3` | Core 0 file operation selected by R0 |
| `INT 4` | Core 0 hardware function selected by R0 |
| `INT 5` | [Single-tasking launch and return](../FuryDesk_Plan.md#int-5-version-1) on Core 0. Probe first. Earlier ROMs return FFFF |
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
| 9 | Open a path at R2:R3 | Unassigned |
| 10 | Create path at R2:R3, R4:R5 bytes | Unassigned |
| 11 | Volume R2 info to 32 bytes at R4:R5 | Unassigned |
| 12 | Request flush for volume R2 | Unassigned |

**File calls.** One file can be open. Use uppercase NUL-terminated names,
at most 12 characters. Names and synchronous buffers reside in the first
64 KiB of DRAM. Open and create return length in R1:R2. Reads, writes
and seeks return position in R1:R2. Writes stay within the allocated
length. For asynchronous reads set R4 to 512, use an even destination
in one bank of low DRAM, VRAM, ARAM or LUT, and poll until complete.
Metadata returns seconds in R1:R2 and flags in R0's high byte.

\clearpage

## A complete file read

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

## FuryFS on disk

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

# Reading input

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

# FuryLink expansion

Slot numbers are 0–3 in code and 1–4 in the Mac menus. Slot n begins
at F10000 + 256n. Read ID before touching device-specific registers.
See [FuryLink peripherals](../peripherals.md) for profile-specific
registers, timing, boot disks and examples.

| Offset | Name | Meaning |
|:------|:----------|:------------------------------------------------|
| 00 | ID | FFFF absent, 1 loopback, 2 sampler, 3 modem, 4 printer, 5 scanner, 6 camera, 7 Ethernet, 8 FuryDrive |
| 02 | MAKER | 4616 for built-in profiles |
| 04 | VER | Device revision |
| 06 | CAPS | Capability word |
| 08 | STATUS | Queue count plus device flags |
| 0A | CTRL | Profile-specific control |
| 0C | CMD | Write 1 to flush queued data and clear IRQ state |
| 0E | IN | Receive one word |
| 10 | OUT | Send one word to a transmit-capable device |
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

# Prism and Clover in a program

## Plan the display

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

## Hand work to the drawing engine

Place a command list in VRAM. Write its byte offset to LIST and LIST_H
at F20440 and F20442 and its **word count** to WORDS at F20444.
Write 1 to SUBMIT at F20446. GPU at F20448 reads 1 busy, 2 done
or 4 invalid. Check VIDEO_ERR at F20410. Keep the list and source
data stable until completion.

Drawing operations address bytes. A 40-pixel RGB565 span occupies
80 bytes. Two tightly packed 640 by 400 RGB565 pages leave only
24,576 bytes of VRAM for everything else. Switching to indexed8 leaves
536,576 bytes, enough for much larger tile and sprite sets.

The [Prism programming guide](../video/Prism.pdf) covers command
records, sprites, tilemaps, raster effects, lookup tables, cursor and
activity overlays. Its complete examples build with the same disk tool.

\clearpage

## Schedule the sound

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
The [Clover programming guide](../audio/Clover.pdf) gives complete
patches, sequencer instructions, voice layouts and effect memory sizes.

\clearpage

# Inspecting a running system

For source breakpoints, build with `sdk/disk.py --debug-map` and open
**Debug → Assembly Debugger** in the Mac app. The
[SDK walkthrough](../FurySDK.md#debug-assembly-by-source-line) follows
a message from Core 0 to the worker on Core 1.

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

## When something goes wrong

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

## Record and reproduce an input sequence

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

## Where to go next

- **Machine diagnostics.** Boot `build/Diagnostics.f32`. The native
  checks report 600D in R7 on success or DEAD on failure. Use `RUN`
  to repeat them without another startup.
- **Performance.** Boot `build/benchmark/disk.f32` to measure six
  intervals with the sample counter. Compare the same tick window and
  input sequence between runs.
- **A complete application.** Study `demos/tidepool/main.asm` for
  frame scheduling, asset streaming and worker synchronization.
- **Reference material.** See the [FuryOS reference](../FuryOS.md),
  [SDK guide](../FurySDK.md) and [generated register list](../Reference.md).
  The emulator and assembler share `spec/contract.py`. Check it before
  assigning names or encoding instructions by hand.

