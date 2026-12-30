# FuryOS 2.1 program audit

The original limit was **65,024 bytes for the whole executable**. After its header, at most 64,512 bytes could hold code, initialized data and embedded assets combined. A single full Prism LUT could never fit. [FM16 v2](FuryOS.md#image-layout-and-tools) allows 1,573,376 bytes including the header. It can initialize 256 KiB of PRAM, 1 MiB of VRAM, 128 KiB of ARAM, the 64 KiB LUT and the first 64 KiB of DRAM. The remaining DRAM banks are accessible at runtime subject to firmware scratch and stack ownership.

## Measured allocations

These are bytes from release builds on macOS. The baseline is main at cc7dead. PRAM includes constant tables and assembler padding. Free space is the FuryFS1 resource area after allocation. It excludes filesystem overhead. All four disks are 32 MiB.

| Program | v1 BOOT.EXE | v1 headroom | v2 BOOT.EXE | v2 PRAM | File bytes on disk | Free disk bytes |
|---|---:|---:|---:|---:|---:|---:|
| Reef | 57,856 | 7,168 | 129,536 | 60,506 | 8,751,616 | 24,764,416 |
| LOW VISIBILITY | 50,176 | 14,848 | 319,488 | 67,134 | 1,502,456 | 31,987,712 |
| Hostile System | 61,952 | 3,072 | 882,688 | 50,544 | 882,688 | 32,634,880 |
| PrismPaint | 54,784 | 10,240 | 251,904 | 206,336 | 646,728 | 32,862,208 |

The old programs already streamed files beyond the boot allocation. Their sources establish which data lived outside the executable. They do not establish that every omitted feature was cut for code size.

## Reef

[Reef](../demos/reef/Verification.md) hardcoded sector 200 for the common bank, 328 for the title and 1100 for chapter one. A longer executable moves those addresses. Its generated layout now follows the boot allocation and validates every extent. The common bank loads directly into VRAM. The live chart reuses a back page, so nine full-resolution maps cost 2,304,000 disk bytes without displacing terrain, reflections or Clover samples.

Four new chapters join the original five. The game indexes persistent map IDs through the voyage order. Near data ends at 14,104 below the HUD at 16 KiB. The reel driver reads the dial from PRAM bank 3. A separate load segment avoids storing the intervening gap on disk.

## LOW VISIBILITY

[The cockpit](../demos/low_visibility/Verification.md) used four separate startup transfers for the air field, Bayer field, font and fog table. FuryOS now preloads the Bayer field, font and fog table. Two page-specific lists of fill commands replace the 48,000-byte air field with 800 bytes and free VRAM bank 3 for rain and snow. A 12,976-byte mesh table loads separately into PRAM bank 1. Each core builds its part of the next command list while Prism draws the previous frame. Each sector streams a different 64 KiB panoramic horizon with the same scope layout. The map records the last 32 positions and displays patrols during an active sweep. The original recordings and text-only fallback remain intact.

Walls and tanks used to turn as a unit toward the camera. The new Prism3D path projects shared world corners, culls hidden walls, clips triangles and rotates the cannon independently. More disk space can hold larger sectors, but the current 2 KiB records, near arrays and command-list cutoff still bound the active scene.

## Hostile System

[Hostile System](../demos/hostile_system/Verification.md) had the least room for another feature. The original startup loop loaded art, tables and score by sector number. The v2 executable installs all of them directly. The 1,510-tile atlas fits in six banks, freeing bank D for three more cityscapes alongside two in bank 2. The pause route follows the selected room layout and tracks cleared nodes without obscuring speech.

The tile budget is now 1,536 resident tiles. A larger art set will need a sector swap or a different layout. The existing speech, effects and music still share four Clover voices. A larger executable cannot add another voice.

## PrismPaint

[The editor](studio/11-PrismPaint.md) used only 9,216 padded PRAM bytes in v1. Embedded toolbar, palette and mixer data took 44,544 ARAM bytes. Its 256,000-byte canvas and four 256,000-byte VRAM surfaces already occupy most of their respective pools. The three new 256×256 masks use 192 KiB of PRAM. The pen reads them directly with LPMB, anchored to the image so strokes line up after panning, overlap and zoom.

Canvas size and undo depth still depend on writable memory. Further undo levels would need a change journal or disk backing. The v2 disk keeps the same canvas and palette formats for FuryStudio.
