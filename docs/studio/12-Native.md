\clearpage

# Art Studio on FuryOS

On a PrismPaint disk, press Esc to get to `READY.` and enter
`RUN STUDIO.EXE`. Press Return after the instructions. **H** brings the
help screen back. **Esc** exits. From FuryOS, `RUN` repeats the last
program and `RUN BOOT.EXE` opens PrismPaint again.

![](native-art.png){width=72%}

1. **E** edits a 16 × 16 frame. Pick ink from the right and paint in
   the enlarged area. Choose frames with **1–4** or the thumbnails.
   **A** starts or stops playback. The four frames also form the tile set.
2. **M** opens a 12 × 12 map. Choose **1–4** and click to stamp a tile.
   Edit a frame to change every copy of that tile.
3. **L** loads the combiner table. Press a key after the instructions.
   Each quadrant has 128 rows of source indices and 128 columns of
   destinations. Keys **1–4** select top left, top right, bottom left
   and bottom right. Choose the output ink and click the cell. For
   source 7 and destination 12 use quadrant 1, row 7, column 12,
   counting from zero.
4. **S** saves `FRAMES.ART`, `SCENE.MAP` and, if opened, `MIX.LUT`.
   Wait for confirmation. Reopen with `RUN` to discard unsaved edits.

\clearpage

## Transfer the whole art set

![](native-map.png){width=74%}

For a first round trip, start with a saved PrismPaint disk and unmount
it. In Mac PrismPaint check **Include Studio** before **Import disk**.
This replaces the frame set, both tile layers, atlas and lookup table
along with the painting and palette. Save a project copy first.

The four frames become both the sprite frames and the first four tiles.
The native map occupies the upper left of Layer 1. The rest of Layer 1
uses tile zero. Layer 2 starts blank. After import the Mac sprite
frames and tile atlas are separate. On **New boot disk** the four
sprite frames supply the native tile artwork again.

To build a new set on the Mac use **Sprites → 16 → New frame set**.
Duplicate until you have four frames. In Tile Maps use only indices
0–3 in the upper left 12 × 12 cells of Layer 1. Check **Include Studio**
when exporting. Each map entry uses a little-endian tile number and
a zero flags word. Animation metadata, the rest of the map, extra
layers, audio and other files stay outside this transfer. Keep the
original disk and the Mac project.

The **Disk** tool also extracts individual files. `FRAMES.ART` contains
four consecutive 256-byte squares. `SCENE.MAP` contains 576 bytes.
`MIX.LUT` contains 65,536 bytes in Prism order.

\clearpage

# System Desk on FuryOS

At the FuryOS prompt on a PrismPaint disk, enter `RUN SYSTEM.EXE`.
Use **D**, **M** and **P** to switch views. **Esc** exits.

![](native-disk.png){width=78%}

**Disk.** Browse the first 64 root slots, eight at a time. **N** moves
to the next slot and **U** moves up. The arrow marks the selection.
Head is the first cluster. Size is the byte count in hexadecimal.
**C** creates `SNAP.BIN` from a regular file of at most 60 KiB on a
writable disk. The operation requires a free name. Rename an earlier
copy at the prompt with `REN SNAP.BIN KEEP.BIN` before making another.
Use FuryOS commands for directories and larger copies.

**Memory.** **B** cycles through DRAM banks 10–13 and PRAM banks 00–03
in hexadecimal. **N** and **U** move by 256 bytes. The left column is
the address and each row contains eight words. Press **M** to refresh.
The running program occupies some of the displayed memory.

**Timing.** **P** measures a multiply and add loop and a DMA copy on
this machine. Divide each hexadecimal result by 22,050 for elapsed
seconds. The readings include setup and loop overhead. For breakpoints,
symbols, another program's registers and per-core or bus activity,
open the Mac debugger and profiler.
