\clearpage

# PrismPaint

On the Mac, open FuryStudio and choose **Tools → PrismPaint** (Command-0).
The canvas stores one palette index per pixel. Changing a color in Palette
changes every pixel using that index, including frames and tiles.

![](paint.png){width=84%}

1. Choose a swatch. Try **Pencil** on the sunset, or choose **New
   320 × 200** for an empty canvas. **Fill all** covers the current
   canvas in your ink. Undo works across the shared project.
2. Drag with **Line** or **Box** to preview a stroke, then release.
   **Fill** recolors the connected area above, below and beside a pixel.
   Right-click or use **Pick** to sample ink.
3. To start from a picture, use **Palette → Map image** or **Quantize**.
   Use **Export .img** for the raw pixels and **Export .pal** for the
   matching 256 little-endian RGB565 words. Keep a note of the dimensions.
4. **New boot disk** writes a separate FuryOS disk with the current
   canvas and colors, up to 640 × 400. Save it outside the build directory.
   Leave **Include Studio** off for the starter frames, map and LUT.
   The next chapter covers transferring your own.

\clearpage

## Paint on the FM-16

Use FuryOS 2.1 for the native editor. Copy `build/PrismPaint.f32` outside the build tree. In FM-16 choose
**Disk → Mount FuryDisk**, select the copy or a Mac export and
enable **Allow guest writes to this image**. Restart with Command-R.

![](native-paint.png){width=84%}

Choose **New** for a blank 320 × 200 or 640 × 400 picture. For **Custom**,
type a width from 1 to 640, press Return, then enter a height from 1 to
400. Backspace corrects a digit. Esc cancels. PrismPaint uses the smaller
screen if the picture fits. The editable area starts in the upper left.

Choose **Pen** or **Erase**, then a brush width. Yellow lines show the
active tool and size. Even brushes extend one extra pixel to the right
and down. **Side** moves the panel to the other edge without
moving your picture. **Hide** gives you the whole screen. Press **J** to
bring it back. **Help** lists the keys.

| Panel | Key | Action |
|:---|:---|:---|
| Pen / Erase | D / E | Draw with ink or color zero |
| 1–5, 9 | 1–5, 9 | Set brush width in image pixels |
| Textured pen | 6 / 7 / 8 | Stipple, wood grain or weave at the selected width. D restores solid ink. |
| Fill / All | F / C | Fill a connected region or the whole image |
| Copy / Paste | X / V | Drag a rectangle, then click to place it |
| Zoom / 1X | Z / 0 | Enlarge at a point or return to full view |
| Side / Hide | T / J | Move or toggle the panel |
| New / Undo | N / U | Start a picture or undo the last edit |
| Save / Open | S / O | Write or reload the picture on this disk |

\clearpage

## Ink, selections and files

Click a small swatch on the panel or choose **Ink** (Space) to see all
256 colors. The strip at the bottom shows your ink. Click a color to
return to the picture. **Pick** (K) or the right mouse button samples a
pixel. **Sets** (A) switches between Prism, grayscale and an RGB cube.

Choose **RGB** (M) to edit the selected swatch. Drag red and blue from
0 to 31 and green from 0 to 63 to mix any of 65,536 colors. Compare
**Old** and **New**, then click **Apply** (Return) or **Cancel** (Esc).
Applying recolors all pixels using that index. **R**, **G** and **B**
still step each component directly on the canvas.

![](native-palette.png){width=42%} ![](native-rgb.png){width=55%}

- **Zoom** once, then click the spot to enlarge. Repeat for 4× and 8×.
  At 8× another zoom click recenters the view. Painting still edits the
  original pixels.
- **Copy** a rectangle in either direction. On release, **Paste** becomes
  active. Click the destination for the upper left corner. Select **Paste**
  again to reuse the copy, even on a new canvas. Pasting copies indices,
  including zero, and clips at the edges.
- **Undo** restores one snapshot of pixels, dimensions and palette.
  **I** imports a 320 × 200 grayscale scan. **P** prints a 320 × 200 canvas.
  **Esc** exits to FuryOS and discards unsaved changes.

Each disk holds one current painting. Wait for **SAVED** before ejecting.
A save updates separate files and interruption can leave a partial update.
Unmount with Command-E to flush the disk, then choose **Import disk** on the
Mac. This replaces the canvas and shared palette and clears the locks.

For raw access, `CANVAS.INF` contains `PP01` followed by little-endian
16-bit width and height. Read width times height bytes in row order from
`CANVAS.IMG` for pictures fitting 320 × 200, or `LARGE.IMG` otherwise.
Ignore trailing padding. `ART.PAL` holds 256 little-endian RGB565 words.
