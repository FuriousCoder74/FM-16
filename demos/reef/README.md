# Reef for FM-16

## Play

This disk requires FuryOS 2.1. Press **M** while sailing for the chapter chart. The boat shows your position, H marks a harbor and gold beads mark unfished schools. Left-click a bead, then press **M** or **Esc** to sail toward the gold marker. Right-click on the chart to clear it. The marker disappears after the catch or a level load.

On Windows, copy `build\Reef.f32` outside the build folder. Mount the copy writable with **Ctrl+Shift+O** or read-only with **Ctrl+O**. Press **Ctrl+R** to reboot or enter `DISKLOAD` at the FuryOS prompt. **Ctrl+E** saves completed writes and unmounts the disk.

Copy the [locally built](#build) disk image `build/Reef.f32` outside the build directory. In FM-16 press ⌘O, choose the copy and enable **Allow guest writes to this image** to save checkpoints and scores. Press ⌘R to boot, or enter `DISKLOAD` at the FuryOS prompt. Eject with ⌘E or quit normally to flush writes. Read-only play is supported.

Select **New Game** with Return. Steer right to the jumping fish beside the starting harbor and let go. When **Fish Here** appears, press Space. Tap Space when the gold bead crosses either green arc. Both arcs shift after each hit. A centered hit fills half the meter and an edge hit fills a quarter. Harder fish have smaller arcs. An upgraded rod widens the arcs or the sweet spot. Three misses lose the fish. Each chapter’s first catch starts a 45–65 second hunt countdown. Docking and menus freeze it.

| Input | Action |
|---|---|
| WASD or arrows | Steer. Release to stop. Look for jumping fish and ripples. The edge anchor points to the nearest pier and disappears when the pier comes into view. |
| Space | Fish, reel or dock. Leave harbor with Space or Esc. |
| Mouse, left button | Aim and fire. Hold for repeat fire. |
| Right button | Drop one buoy astern. Stay clear once it arms. |
| Tab | Inspect cargo. Drag to move, R to rotate. Click to place a new fish. Press X twice to release it. |
| Harbor | Click a fish to sell it or use the numbered shop actions. 9 or S saves. |
| Esc | Cancel fishing, close the current menu or pause at sea. L from pause loads with confirmation. |
| Victory | S returns to sea to sell fish. Return opens departure again. Confirm departure to discard any remaining fish. |

Hunters can follow you around islands. After a damaging attack, watch for the splash and a brief dive. While submerged they cannot take damage or set off buoys. Expect the next approach from a different direction.

The next chapter restores five hull units and carries over your credits, upgrades and unused ammunition. The first harbor pays 104–136% of base value depending on the chapter. The second pays 131–179%. The Rainline’s third harbor pays 190%. Repairs cost 10 per point and buoys cost 20. Rod, engine, harpoon, hold and rack upgrades begin at 50, 75, 80, 60 and 55. Higher tiers cost three and five times base. You score 25 per catch, one point per credit from fish sales and 500 times the chapter number per victory, capped at 30,000. The top five results record chapter and score.

| Chapter | World | Hunter | HP | Tactic |
|---|---|---|---:|---|
| Sunspun Lagoon | 1280 × 800 | Reef shark | 6 | Sidestep the marked charge. |
| Coral Maze | 1600 × 1024 | Hammerhead | 9 | Dodge across its path as soon as the target appears. |
| Trade Winds | 1792 × 1152 | Mako | 10 | Watch for porpoises near the windmill. Dodge early and exploit the long recovery. |
| Ember Isles | 1920 × 1216 | Great white | 12 | Keep moving after its second aim. |
| Wreckwater | 2112 × 1344 | Ironjaw | 13 | Sail over three gold chests for 60 credits each. Hold fire during the armored charge. |
| The Rainline | 2240 × 1408 | Wake hunter | 14 | Watch the wake lock through the squalls. Change course late. |
| Serpent's Reach | 2240 × 1408 | Sea serpent | 15 | Dodge early and fire after it surfaces. |
| The Drowned Crown | 2560 × 1600 | Crown ray | 16 | Alternate vertical and horizontal dodges. Aim at the crown during recovery. |
| The Hollow Atoll | 2560 × 1600 | Kraken | 20 | Move vertically out of the marked sweep. Shoot the heart during recovery. The second phase shortens the warning. |

| Trade Winds | Wreckwater |
|---|---|
| ![Mako and porpoises](../../docs/reef/boss6.png) | ![Ironjaw alongside the wreck](../../docs/reef/boss7.png) |
| **The Rainline** | **The Drowned Crown** |
| ![Wake hunter in the rain](../../docs/reef/boss8.png) | ![Crown ray beneath the boat](../../docs/reef/boss9.png) |

## Build

On Windows, [build the emulator](../../BUILDING.md#windows-x64) first. From the repository root with Python 3.14, run

```bat
python demos/reef/windows.py --check
```

The helper installs pinned Pillow and NumPy in `build\reef-env`, downloads the official LLVM 21.1.8 archive (943 MB), verifies its SHA-256 and keeps only Clang under `build\llvm`. Set `CLANG` to an existing compatible compiler to skip the download. Omit `--check` to build without running the disk and gameplay checks. The resulting image is `build\Reef.f32`.

### macOS

For a local disk, use Python 3.9 or later and Clang with MSP430 LLVM IR support. The requirements file selects compatible Pillow and NumPy wheels for Python 3.9–3.11. From the repository root, run

```sh
python3 -m venv build/reef-env
build/reef-env/bin/python -m pip install -r demos/reef/requirements.txt
build/reef-env/bin/python demos/reef/build.py
```

For subsequent rebuilds, run just `build/reef-env/bin/python demos/reef/build.py`. It rebuilds all art, audio, native executable, manifests, checksum and disk. Use `--code` only when reusing existing generated packs. `--probe` builds a separate C/assembly test disk under `build/reef/probe`. Its successful writable run returns R7 = 600D. The project-local compiler adapter handles optimized scalar operations, switch edges, near address constants and redundant frame traffic. It assumes this single translation unit and the current FuryCC register conventions.

To match release CI, use Python 3.14 and set `CLANG` to the absolute path of LLVM Clang 21.1.8 before building Reef. Apple Clang 17 produces a different guest executable that fails the timed harbor save replay.

For gameplay checks, build the emulator and ROM with Xcode using the release preset.

```sh
cmake --preset release
cmake --build --preset release --parallel 4
```

### Editing

- `game.c` defines input, globals and the main loop. `sea.h` handles steering and worker simulation, `lanes.py` builds safe connections between sea cells, `pursuit.h` runs pathfinding on Core 1, `market.h` the economy and cargo, `menus.h` screen transitions, `files.h` loading and checkpoints.
- `drivers.asm`, `video.h` and `scene.h` implement display and device access. `details.py` generates wake animation, navigation art and the reel dial. `assets.py` draws the original indexed artwork and holds the authored routes. Each island has an elliptical collision envelope. Positive Y points down. Mast and cabin heights are projected upward. Light comes from upper left. The first 16 colors serve the interface, 16–39 water, 40–127 environment and actors, 128–183 sky and title, 184–247 reflections and 248–255 animated waves.
- `music.py` builds five arrangements for each pack. `sound.h` programs Clover and schedules the reserved effects voice. Replace a WAV under `audio_samples_source/` with a short integer PCM take of the same name. Rebuild. The converter trims quiet ends, scales peak to 112, and resamples to 7,350 Hz signed 8-bit mono using the SDK sinc filter. Playback uses RATE 1365 with interpolation. All 20 originals are converted. Each bank selects 11 cues. See `build/reef/voice*.json` for byte ranges. Keep the score and clips below 114,688 bytes per bank to leave the chorus workspace free.
- `build/reef/disk_budget.json` lists actual file positions, sizes and checksums. Keep resource order and fixed bank sizes when repacking. The game uses verified contiguous extents for bulk reads and FuryOS INT 3 for all saves.

## Test

From the repository root after building, run the following. The campaign pilot takes several minutes. It reads guest variables for timing and schedules keyboard and mouse input through the same Machine API as the frontend. It never writes guest memory. The loss variant deliberately stays still. The detour variant loads a disposable checkpoint with a wide island between the shark and the boat. It checks the route, hit, dive and return.

```sh
build/reef-env/bin/python demos/reef/checks.py
python3 demos/reef/detour.py
python3 sdk/furydisk.py check build/Reef.f32
cd build
shasum -a 256 -c Reef.f32.sha256
clang++ -O2 -std=c++20 -I. -I../core ../demos/reef/voyage.cpp libmachine.a -o reef/voyage
reef/voyage --detour
reef/voyage --sink
reef/voyage
```

The CLI checks include `harbor.events`, an isolated full-capacity checkpoint fixture, a damaged level bank, and corruption of the newest journal slot. The pilot writes native PPMs, input recordings and a separate played disk under `build/reef/`. Use a writable copy for exact timing because the read-only path skips save I/O. The following command requires a fresh output filename.

```sh
./fm16 furyos.bin 320000000 --disk Reef.f32 --require pram --replay ../demos/reef/harbor.events --frame reef/harbor.ppm --audio reef/harbor.wav --save-copy reef/replay-copy.f32
```
