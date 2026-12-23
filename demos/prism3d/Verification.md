# Prism3D verification

The release preset built the stock ROM and emulator. All 38 CTest cases passed. The two full no-input dual-core runs produced identical output through the automatic wrap. The single-core run matched all eight capture hashes and measured page rates. The worker is active, with no measured throughput gain in this comparison. The Mac frontend mounted the release read-only and reached the title via Command-R. Visual checks of all eight scenes used headless framebuffer captures. A continuous Mac listening and visual review remains unverified.

[Library checks](../../tests/prism3d_library.cpp) call assembled PRAM routines with a synthetic return address for unit isolation. They compare sampled binary angles against host trigonometry within 0.501 table units after quantizing the angle. They also check wide signed products, rotation, matrix composition, distance and normalization, projection, near clipping, triangle bounds and rasterized coverage, a floor row and both exhaustive LUTs.

[Disk checks](../../tests/prism3d.cpp) mount through stock FuryOS. They check CPU faults, video and audio errors, disk and DMA errors, layer counts, line duplication, uploaded tables, playback, frame progress, controls and wrap. Peak is the largest absolute signed output sample observed in each measured interval. MIPS gives retired guest instructions per million master ticks multiplied by 24, separately for each core. VRAM grants count arbitrated requests serviced on the VRAM bus, excluding internal scanout and pixel work. Words are sampled at page changes and averaged using integer division. These counters do not separate CPU stalls or report exact active GPU slots.

## Release disk

SHA-256 `59502ab824bf5d91ac24c2494f2e7ab1f7c1a43c0081a1aef2872aa67afbf212`

~~~text
0 112000000 24724bdb fps 30 words 390 MIPS 2.82618 0.642704 VRAM grants 348314 peak 10641
1 264000000 ae07de21 fps 54.558 words 918 MIPS 1.45025 0.891853 VRAM grants 727822 peak 10735
2 624400000 23156e1 fps 60 words 94 MIPS 1.78756 0.254318 VRAM grants 99778 peak 12165
3 1056800000 35e8e7cd fps 60 words 458 MIPS 1.89468 1.96813 VRAM grants 506614 peak 10780
4 1489200000 5d6ddd61 fps 60 words 32 MIPS 1.86693 0.820686 VRAM grants 4740840 peak 10588
5 1969600000 e6105671 fps 30.0254 words 232 MIPS 2.95152 0.0772445 VRAM grants 136880 peak 10879
6 2454000000 ca24a911 fps 60 words 211 MIPS 3.45819 0.155057 VRAM grants 185986 peak 10813
7 2817200000 ae2bd6d1 fps 30 words 63 MIPS 2.74534 0.558664 VRAM grants 475660 peak 10247

~~~

## Single-core comparison

~~~text
0 112000000 24724bdb fps 30 words 390 MIPS 3.46847 0 VRAM grants 348314 peak 10641
1 264000000 ae07de21 fps 54.558 words 918 MIPS 2.34158 0 VRAM grants 727822 peak 10735
2 624400000 23156e1 fps 60 words 94 MIPS 2.04126 0 VRAM grants 99778 peak 12165
3 1056800000 35e8e7cd fps 60 words 458 MIPS 3.86222 0 VRAM grants 506614 peak 10780
4 1489200000 5d6ddd61 fps 60 words 32 MIPS 2.68987 0 VRAM grants 4740840 peak 10588
5 1969600000 e6105671 fps 30.0254 words 232 MIPS 3.02895 0 VRAM grants 136880 peak 10879
6 2454000000 ca24a911 fps 60 words 211 MIPS 3.61265 0 VRAM grants 185986 peak 10813
7 2817200000 ae2bd6d1 fps 30 words 63 MIPS 3.30358 0 VRAM grants 475660 peak 10247
~~~
