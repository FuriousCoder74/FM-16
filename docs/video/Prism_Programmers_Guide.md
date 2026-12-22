---
title: "Prism Video Processor"
subtitle: "FM-16 graphics and Gemini-16 programming guide"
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
---

<!-- Run from docs/video with Pandoc and a LaTeX engine installed.
pandoc Prism_Programmers_Guide.md --toc -N -o Prism.pdf
pandoc Prism_Programmers_Guide.md --toc -N -s --embed-resources -o Prism.html
-->

\clearpage

# Meet Prism

The picture below takes one framebuffer, a repeating tile, two sprites and
a table of instructions for each display line. The triangles are drawn once.
Prism makes the floor recede into the distance by changing the scale of
the tile as it reads each line. Neither CPU needs to keep drawing.

![Output of the native Prism disk at 54 million ticks.](prism.png){width=83%}

Start with [your first picture](#first) to draw on a hidden page and
show it at the next frame boundary. Try [the beacon](#beacon) to animate
a sprite by changing one palette entry. For a specific register or
operation, go to the [register map](#registers) or [command layouts](#commands).

## At a glance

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

## How a picture reaches the screen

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

## Three units to keep separate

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

# Your first picture {#first}

## Build and boot the examples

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

## Draw a panel on a hidden page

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

\begingroup\small\setlength{\baselineskip}{10.7pt}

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

\endgroup

The command count is 36 words, including the two-word END. Label
subtraction gives **bytes**, so the program divides by two. Polling GPU
protects the unfinished page. Polling FLIP protects the previous page
until scanout has switched. Those are two different completion points.

Try changing the rectangle's left edge to -40. The visible width becomes
240 pixels. Changing the destination base instead would relocate the
whole target, including the origin used for clipping.

\clearpage

# Display memory and timing

## Choose a mode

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

## Set the palette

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

## Budget VRAM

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

## Present a frame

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

## Wait for an event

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

## What costs a bus slot?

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

# Register reference {#registers}

Addresses below are hexadecimal **bus addresses**. Each row represents
one 16-bit register or a low/high pair. R means read only, RW means
read/write. A command register retains a written value, so use the
specified status register to check progress. Leave unassigned addresses
alone.

## Display controller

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

## Layers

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

## Drawing and combiner

| Address | Symbol | Access and meaning |
|:-------------|:------------------|:-------------------------------------|
| F20440/42 | LIST, LIST_H | RW, command list offset |
| F20444 | WORDS | RW, maximum words to fetch, including END |
| F20446 | SUBMIT | Write 1 to start when idle |
| F20448 | GPU | R, 0 reset, 1 busy, 2 done, 4 invalid |
| F20460 | LUT_INDEX | RW, byte index into local SRAM |
| F20462 | LUT_DATA | RW, low byte with index advance |

## System overlay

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

# Drawing commands {#commands}

## Submit a list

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

## Common prefix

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

## Byte operations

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

## Lines, triangles and rectangles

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

## Affine copy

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
16 at the far edge. See [matrix conventions](#matrix).

\clearpage

# The programmable pixel combiner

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

## Program one pair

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

## Synchronization and streaming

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

# Sprites and tilemaps

## Composition and priority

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

## Sprite descriptor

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

## Tilemap descriptor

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

## Example 2 — A flashing beacon {#beacon}

In `beacon.asm`, a one-cell map wraps to cover the display. Its opaque
bit makes index zero cover the framebuffer, so no clearing pass is
needed. The map uses palette entries 0 and 1. The sprite uses bank 1
and skips raw zero. Its two visible colors are entries 17 and 18.

The descriptor at offset 0 points to the sprite at 36. The map
descriptor at 16 points to an entry at 32 and art at 68. The final
`.org` zero-pads the tile through byte 99. The loop writes entry 17 every frame and changes its
color every 32 refreshes. The white center stays fixed.

### Follow a pixel through the layers

At logical (159, 99) the local sprite coordinate is (3, 3). Its
packed byte is 0x22. The right nibble selects raw color 2. Bank 1
adds 16, giving 18, which the palette maps to white. Try the same
calculation at (159, 96). The packed byte is 0x01, so the selected
entry is 17 and the pixel flashes.

Outside the sprite, the map repeats every eight logical pixels. Only
the first pixel of its tile is nonzero. This creates a dotted field
with a spacing of 16 physical pixels. A one-cell map plus a single
32-byte tile covers the entire screen.

### Check the animation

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

### Change the layering

Try moving the sprite by editing 156 and 96 in the first record. To
make it disappear behind the map, give the map priority 2 by changing
`0x5003` to `0x5203`. To expose the underlying framebuffer instead,
clear the map's opaque flag. The underlying bytes include graphics
data, so expect to see their contents if the front page starts at zero.

\clearpage

**Complete listing — `beacon.asm`**

\begingroup\small\setlength{\baselineskip}{10.7pt}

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

\endgroup

\clearpage

# Affine transforms and raster effects

## Matrix conventions {#matrix}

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

## A table of line commands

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

## Reconstruct the perspective floor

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

# System overlay

Indicators and the cursor are composed after application layers. They
use physical coordinates in every mode. They occupy no sprite slots,
survive replacement of VRAM and remain live if an invalid display
configuration causes Prism to repeat previous application pixels.

## Hardware cursor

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

## Activity indicators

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

## Design a custom animation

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

# Preparing assets and moving data

## Convert artwork with the SDK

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
file. Use the [streaming fragment](#synchronization-and-streaming) in
a guest that needs the table.

\clearpage

## Upload a changing list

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

# Troubleshooting and verification

## Decode a fault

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

## Reproduce the reference frames

~~~sh
build/fm16 build/furyos.bin 54000000 \
  --disk build/Prism.f32 --frame build/prism.ppm
build/fm16 build/furyos.bin 57200000 \
  --disk build/Tidepool.f32 --frame build/tidepool.ppm
ctest --preset release \
  -R 'prism|tidepool_native|graphics|devices|indicator_rom'
~~~

The first disk should show the opening illustration. The second shows
a sunset, boat and wave layer. The Tidepool test compares every output
pixel against independently decoded assets. The Prism test exercises
all six modes, faults, bus timing and four tables across all 65,536
input pairs.

## Repository references

Paths are relative to the repository root. To rebuild this guide, keep
the Markdown file and `prism.png` together. For a PDF, install Pandoc
and a LaTeX engine. The HTML version needs only Pandoc.

~~~sh
cd docs/video
pandoc Prism_Programmers_Guide.md --toc -N -o Prism.pdf
pandoc Prism_Programmers_Guide.md --toc -N -s \
  --embed-resources -o Prism.html
~~~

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
