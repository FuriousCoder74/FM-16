\clearpage

# Combiner

Choose **Tools → Combiner** (Command-4). Prism looks up an output
color index for every source and destination pair. The initial table
uses index XOR. The generator controls describe the next operation.

![](combiner.png){width=84%}

1. Choose **alpha** and enter 50 for the source percentage. Keep
   **Source 0 passes through** on to leave the destination unchanged
   under a transparent source pixel. Choose **Generate**.
2. Each row represents a source index. Each column represents a
   destination index. Click a cell or enter the two numbers. The three
   chips show the input colors and resulting palette color.
3. Try source 7 and destination 12. The byte offset is `7 * 256 + 12`,
   or hexadecimal 070C. Enter a different **Result** index and press
   **Set cell** to override just that pair. Undo reverses the edit.
4. **Export .lut** saves 65,536 bytes in hardware order. **Open .lut**
   accepts an existing table of that exact size. Transfer the complete
   table to LUT memory at bus address 320000 hexadecimal.

**Source**, **destination** and **xor** use indices directly. **Add**
and **multiply** can use indices or RGB565 color arithmetic. Alpha
always uses the palette. Color operations match the result to the
nearest available entry. Regenerate after a palette change if you want
to recompute the blends. Generation replaces manual cell overrides.

