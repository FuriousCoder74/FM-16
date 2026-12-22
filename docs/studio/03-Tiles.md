\clearpage

# Tile maps

Choose **Tools → Tile Maps** (Command-3). The two 24 by 16 maps
share a single atlas. The bundled foam sheet supplies the first tiles.

![](tiles.png){width=84%}

1. Select a tile in the atlas and drag across **Layer 1**. A highlighted
   outline shows the active tile. Switch to **Layer 2** to place details.
   Color index zero in that layer reveals the lower layer.
2. Choose **Solo** to inspect the selected layer. Change **Scroll X**
   and **Y** to check the seam. Both axes wrap in whole tiles. Painting
   follows the scrolled view. The scroll controls affect preview only.
3. To replace the art, choose 8 or 16 and **Import sheet**. Supply up to
   256 whole square tiles in a PNG or BMP. The base map repeats them
   in sheet order. The top map starts clear. A blank tile is added when
   needed. Use the blank tile to erase an upper-layer stamp.
4. Enable **Merge flips** to reuse reflected tiles. Exact matches
   always share an entry. Scroll down and export **Atlas**, **Map 1**
   and **Map 2** from the same revision. Deduplication renumbers tiles,
   so mixing a new atlas with an older map can change the picture.

Each raw map contains 384 four-byte entries (1,536 bytes). Each entry
holds a tile number and a flags word. The atlas stores indexed8 pixels.
Configure matching tile dimensions, map sizes, VRAM offsets, scroll and
layer keys in the guest. A map contains the entries for one layer.

