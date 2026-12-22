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
   320 × 200 canvas and colors. Save it outside the build directory.
   Leave **Include Studio** off for the starter frames, map and LUT.
   The next chapter covers transferring your own.

\clearpage

## Paint on the FM-16

Copy `build/PrismPaint.f32` outside the build tree. In FM-16 choose
**Disk → Mount FuryDisk**, select the copy or a Mac export and
enable **Allow guest writes to this image**. Restart with Command-R. The canvas
fills the screen. Press **H** for controls.

![](native-palette.png){width=73%}

| Control | Action |
|:---|:---|
| Left drag | Draw connected pencil strokes |
| Right button | Sample ink from the picture |
| Space | Show the palette. Click a swatch or press Space again |
| R / G / B | Increase one ink component by one step, wrapping at the maximum |
| F | Fill a connected region on the next left click |
| C | Cover the canvas with ink |
| U | Restore the single snapshot before the last edit |
| O | Reload the disk image and palette |
| S | Write `CANVAS.IMG` and `ART.PAL` |
| Esc | Exit to FuryOS. Unsaved work is discarded |

A large fill or disk write takes time. Wait for **SAVED** before ejecting.
Press a key to resume. The disk must stay inserted throughout. A save
updates separate files and interruption can leave a partial update.

To return to the Mac, **unmount with Command-E** to flush the disk.
Choose **Import disk** in PrismPaint. It replaces the canvas and shared
palette and clears the locks. Use Undo to restore the previous project.
