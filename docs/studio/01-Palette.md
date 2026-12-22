\clearpage

# Palette

Choose **Tools → Palette** (Command-1). Start with the sunset to see
how a single palette entry can change many pixels at once.

![](palette.png){width=85%}

1. Choose a colored swatch. The number below the grid is its index.
   The four hexadecimal digits show its RGB565 word. Click the large
   color well and choose a new shade. The preview shows the result
   after quantization to five red, six green and five blue bits.
2. **Lock** a color to protect it during imports, swaps and edits.
   Locked colors have a dot. **Unlock** releases the entry.
3. Enter another index in **Swap** and choose **Move**. This exchanges
   the two color values. All images keep their pixel indices. Check the
   sprite and tile tools before committing a palette change.
4. **Map image** matches pixels to the existing colors. **Quantize**
   derives new colors from the image while retaining locked slots.
   Use non-interlaced 8-bit RGB or RGBA PNG, or uncompressed 24-bit BMP,
   up to 76,800 pixels. PNG alpha must be fully opaque or transparent.
   Transparent pixels use index zero.

**Export .pal** writes 256 little-endian RGB565 words (512 bytes).
**Open .pal** accepts that layout. **Export .img** writes one index per
pixel, row by row. Record the width and height separately. To display the
image, upload the palette through PAL and COLOR and copy the pixels
to an indexed8 framebuffer. A 320 by 200 image uses 64,000 bytes.

