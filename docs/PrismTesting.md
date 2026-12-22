# Prism verification matrix

The section 9 extensions are implemented. Read [decision 033](Decisions.md#033--prism-scanout-layers-and-drawing-extensions) and the [generated reference](Reference.md) before changing the ABI. The new [native guest](../tests/prism.asm) boots as `build/Prism.f32`. It draws a three-color prism above a perspective grid and halts both cores while scanout continues.

|Feature|Proof|
|---|---|
|Six formats and resolutions, scaled rows, last VRAM byte, stride and scanline events|[prism](../tests/prism.cpp) checks padded surfaces, timing, faults and repeated output|
|VBLANK flip, list submission, clipped rectangles, masked and overlapping copies, triangle faces|[Prism.f32](../tests/prism.asm) changes BACK after FLIP and keeps copy checks offscreen|
|Lines, triangle coverage, affine reflection and wrapping, boolean and transparent copies, invalid lists|[shapes](../tests/shapes.asm), [devices](../tests/devices.cpp) and prism|
|Indexed4, indexed8 and RGB565 layers, banking, keys, priority, flips, matrix sampling, map stride, wrapping, line budget|prism, [Tidepool](../tests/tidepool.cpp), [graphics](../tests/graphics.py) and Orbit|
|Per-line palette and tile transforms|Prism.f32 generates a 400-row table and matrices in DRAM and sends them to VRAM with DMA 0|
|COMBINE, LUT and VRAM contention|prism checks four exhaustive tables, locked writes, DMA backpressure and atomic writeback. [lut](../tests/lut.asm) builds a nonlinear LUT on Gemini-16|
|Cursor, four indicator slots, custom storage, ROM art and busy lifecycle|prism, guest, devices, [overlay](../tests/overlay.asm), [indicators](../tests/indicators.asm) and indicator_rom|

The drawing engine retains the byte-oriented ABI. Host indexed PNG decoding, dithering, cropping and font tools remain separate roadmap items.

### Where to look

| Area | Starting points |
|---|---|
| Hardware intent | [Hardware specification](FM-16_Hardware_and_Emulator_Specification.md) §9 covers modes, composition, timing, fixed functions, combiner and system overlay. |
| Implemented contracts | [Decisions](Decisions.md) 003–004, 009–010, 014–018, 033 and [generated register map](Reference.md). Later decisions refine the original proposals. |
| Emulator | `core/video.cpp`, `core/layers.cpp`, `core/affine.hpp`, `core/input.cpp` for MMIO, `core/machine.hpp` for state, `core/machine.cpp` and `core/dma.cpp` for timing and contention. |
| Tools | `sdk/prism.py`, `furyimg.py`, `furysprite.py`, `furytile.py`, `furylut.py` in `sdk/`. See the [SDK guide](FurySDK.md) and [roadmap](FM-16_Software_and_SDK_Roadmap.md) M3, M7 and M8. |
| Native proof | `demos/tidepool/main.asm`, its CMake asset pipeline and `tests/tidepool.cpp`. [Tidepool reference frame](tidepool.png). Also inspect Orbit, Diagnostics and the FuryOS console. |
| Regression tests | `tests/devices.cpp`, `check.cpp`, `graphics.py`, `indicator_rom.py`, and guest fixtures `display.asm`, `shapes.asm`, `lut.asm`, `overlay.asm`, `indicators.asm` under `tests/`. |
