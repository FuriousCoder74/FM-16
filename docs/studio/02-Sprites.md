\clearpage

# Sprites and animation

Choose **Tools → Sprites & Animation** (Command-2). The example skiff
is a 32 by 32 indexed8 sprite. The checkerboard marks transparent pixels.

![](sprites.png){width=84%}

1. Select an ink color and drag on the canvas. Choose the **Key**
   index as ink to erase. **Duplicate** the current frame and change
   the flag or sail in the copy. Use the arrows to compare frames.
2. Set **FPS** and press **Play**. **Stop** returns to the edit frame.
   A sequence can contain up to 64 frames. **Delete** removes the
   current frame when another remains.
3. For new artwork select 8, 16, 32 or 64 pixels per side. **New frame
   set** starts blank. **Import sheet** slices a PNG or BMP left to
   right, then down, using the shared palette. Both replace the sequence.
4. Scroll to **Descriptor**. Set the decimal position and hotspot.
   X 90, Y 117 with hotspot 2,1 puts the top left at 88,116. Choose
   priority 0–15, the transparency key and the first art byte's offset
   inside VRAM. The export must fit in 1 MiB.

**Export .art** saves consecutive frames. **Export .sprite** saves one
16-byte Prism record per frame. Transfer art to the declared offset.
To animate one object, select one record at a time or update its source
offset each frame. Enabling every record draws every frame together.
FPS belongs to the project. The guest controls playback timing.

