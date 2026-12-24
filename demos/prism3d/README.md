# PRISM — Beyond the Horizon

A looping 124-second native FM-16 production. All geometry, scene animation, raster tables, compositing and audio playback run on the stock machine.

![Eight emulator captures in running order](preview.png)

## Boot

From the repository root, build the standalone 32 MiB disk with Python 3.9 or newer.

~~~sh
python3 demos/prism3d/build.py
~~~

On a fresh Mac checkout, build the ROM, host and disk together with the release preset.

~~~sh
cmake --preset release
cmake --build --preset release -j 8
open build/FM-16.app
~~~

Press **⌘O**, choose **build/Prism3D.f32**, leave guest writes off and press **⌘R**. Allow the RAM check and opening fanfare to finish. There is no installation or second disk. The CMake disk target is `prism3d`.

| Input | Action |
|---|---|
| Space or Return | Pause or resume visuals. Clover continues playing. |
| Left or Right, or joystick horizontal | Previous or next scene |
| H | Toggle a cyan timing bar on the six low-resolution scenes. Eight pixels represent one elapsed refresh, with an eight-pixel minimum. |
| Escape | Return to Spectrum |

## Running order and measurements

Each row gives nominal scene duration, observed new pages per virtual second and one full-run checkpoint. The monitor stays at 60 Hz. The pilot counts changes of FRONT_H at 400,000-tick intervals starting 30 refreshes into each scene. The first scene sample starts at 112 million ticks. Endpoints include the handoff to the next scene, so rates are approximate. Hashes use 32-bit FNV-1a over RGB565 words. See [verification](Verification.md) for both core profiles.

| Scene | Seconds | Pages/s | Tick | Hash | Technique |
|---|---:|---:|---:|---|---|
| Spectrum | 8 | 30 | 112000000 | 24724bdb | 640×400 raster bands, rainbow ink and animated perspective grid |
| Vectors | 15 | 54.6 | 264000000 | ae07de21 | Wire cube, orbital ring and delta ship |
| Solid State | 18 | 60 | 624400000 | 023156e1 | Lit bipyramid, spire and swept wings |
| Orbital | 18 | 60 | 1056800000 | 35e8e7cd | Ring station, orbiting solid, scrolling stars and affine planet |
| Horizon | 20 | 60 | 1489200000 | 5d6ddd61 | Wrapping circuit plane, moving skyline and paired inverse matrices |
| Light Lab | 20 | 30 | 1969600000 | e6105671 | Quantized relief, moving light, edge fog and rippling reflection |
| Elemental | 15 | 60 | 2454000000 | ca24a911 | Rounded average of two moving wave fields, strip shear and palette cycling |
| Color & Credits | 10 | 30 | 2817200000 | ae2bd6d1 | High-resolution indexed lettering, scrolling sign-off and restart |

The average table combines a moving window with seventeen independently displaced strips of a source texture. This is plasma. There is no heat feedback simulation. The optional packed depth proof, signed trig LUT, cellular automaton, mouse torch and direct RGB565 showcase are omitted. Painter ordering is per mesh. Cards use indexed mode 4. All six middle scenes use mode 1. Transitions blank the palette while loading. The credits reuse the title treatment.

## Implementation

* [main.asm](main.asm) schedules from the 22,050 Hz sample counter. It maintains the fractional remainder of 367.5 samples per refresh. Input and scene changes occur only between completed jobs. The four Clover voices play the original eight-bar score in [assets.py](assets.py), with a scene-dependent arpeggio waveform. Score timing continues independently of rendering.
* [scenes.asm](scenes.asm) builds lists using the [Prism3D library](../../sdk/prism3d/README.md). One outstanding job uses a one-word serial and a two-word serial/byte-count response. A zero length signals failure. Core 0 can build the independent planet descriptor during the job. It waits for the reply before DMA, waits for DMA before GPU submission, then waits for completion and the page latch before releasing the workspace. A single reusable DRAM list plus a VRAM submission copy keeps ownership simple. The worker never touches display registers. The centered sprite and raster tables alternate between two VRAM ranges. There is no speculative next-frame job.
* [build.py](build.py) uses FuryASM, boot.pack_segments and disk.build. The first pass asks the allocator for resource positions. The second checks the catalog against the generated constants. The 26-sector executable includes its header. The two 128-sector tables are separate raw files and use the same LUT aperture at different times. Read errors return to FuryOS. The generated build/prism3d/manifest.json lists padded sector counts, original lengths, destination addresses, alignment and hashes.
* VRAM bank 0 holds the list at zero and alternating 8,040-byte table areas at 0x4000 and 0x7000. Banks 1 and 2 hold low-resolution pages. Banks 3–6 hold the atlas, stars, relief planes and waves. Bank 7 is scratch. Banks 8–11 and 12–15 hold high-resolution pages. The score streams to ARAM zero after the fanfare. DRAM mirrors the two table areas, uses offset 48000 for sprite staging and reserves separate stacks at 0x130000 and 0x140000. The shared workspace layout is in [layout.asm](../../sdk/prism3d/layout.asm).

## Repeatable runs

~~~sh
ctest --preset release -R prism3d --output-on-failure
build/fm16 build/furyos.bin 1489200000 --disk build/Prism3D.f32 --frame build/horizon.ppm
(cd build && ./prism3d_checks --full)
python3 demos/prism3d/build.py --single
(cd build && ./prism3d_checks --single --full)
~~~

The optional single-core comparison generates a separate diagnostic image. The release needs only Prism3D.f32. The pilot uses the fixed schedule and seed. Without --full it skips ahead with key events. It writes scene0.ppm through scene7.ppm under build/prism3d or build/prism3d-single. Run full twice and compare stdout for determinism. The preview montage uses the eight full-run captures. No capture is part of the disk.
