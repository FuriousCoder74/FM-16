---
title: "FuryStudio"
subtitle: "A practical guide to the FM-16 creative and development tools"
author: "Furio Systems / FM-16"
lang: en-US
fontsize: 11pt
geometry: margin=1in
toc: true
toc-depth: 1
numbersections: true
colorlinks: true
linkcolor: blue
---

<!-- From docs/studio
pandoc [0-9][0-9]-*.md --toc -N -o FuryStudio.pdf
-->

\clearpage

# Start a project

Build the Mac apps from the FM-16 repository. You need CMake, a C++20
toolchain with the macOS SDK, and Python 3.9 or newer. The editors use
the bundled SDK scripts without additional Python packages.

```sh
cmake --preset release
cmake --build --preset release --parallel 4
open build/FuryStudio.app
```

CloverTracker opens first. Choose **Tools** in the Mac menu bar to
open a second window. Switch tools with Command and the digits below.
The bundled Tidepool scene, boat, foam tiles, pluck and disk let you
try every view before importing your own files.

| Key | Tool | Start here when you want to… |
|:----|:---------------------|:-------------------------------------|
| 1 | Palette | Convert an image or edit its colors |
| 2 | Sprites & Animation | Draw and play a frame sequence |
| 3 | Tile Maps | Build two layers with shared tile art |
| 4 | Combiner | Define the result of blending two pixel indices |
| 5 | PCM Editor | Cut a sample or try a repeating region |
| 6 | Disk | Browse, extract or build a revised disk copy |
| 7 | CPU & Memory | Inspect a guest or stop at a label |
| 8 | Budget & Profiler | Check preload size and measure execution |
| 9 | CloverTracker | Return to the four-track music editor |
| 0 | PrismPaint | Draw or exchange a FuryOS art disk |

## What gets saved

**Save Project** in Tools writes a new JSON file with the common
palette, converted image, sprite frames, two tile layers, lookup table
and audio clip. **Open Project** brings those back together. Use
**Undo** and **Redo** across the art and PCM views. Closing Tools hides
the workspace. Save before quitting. Choose a new filename for every
export and keep working files outside `build/`.

CloverTracker uses **File → Save** and its own `.clover` songs. Disk
copies, symbol maps and debugger sessions are separate from the artwork
project. Export native files to use them in an FM-16 program. Editing
a project does not change an already built game.

