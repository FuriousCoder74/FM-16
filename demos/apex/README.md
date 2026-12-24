# Apex Circuit for FM-16

An original pseudo-3D racer in the style of early-1980s arcade racers.
Set a qualifying lap to earn your grid slot, then race seven cars over
three laps before the clock runs out.

| Title | Race start | Racing |
|:---:|:---:|:---:|
| ![Title](../../docs/apex/title.png) | ![Grid](../../docs/apex/grid.png) | ![A left-hand bend](../../docs/apex/race.png) |

## Play

Mount `build/Apex.f32` and restart, or type `DISKLOAD` at the FuryOS
prompt. On FM-16 OS for Raspberry Pi, pick **Apex** in the disk library.
Use a writable copy to keep your top score: it's saved to `SCORES.DAT`
at the end of a game. A read-only disk keeps it until you power off.

| Keyboard | Gamepad | Action |
|---|---|---|
| Up or W | Up or A | Accelerate |
| Down or S | Down or B | Brake |
| Left/Right or A/D | Left/Right | Steer |
| Space, G or Shift | C | Shift between LO and HI gear |
| Space or Return | A | Start (title screen) |
| Esc or P | D | Pause and resume |
| Q while paused, Esc on the title | | Return to FuryOS |

**Qualifying.** One flying lap, from a standing start, within 75 seconds.
Your lap time sets your grid slot from 1 to 8 and earns a bonus of 4,000
points on pole down to 200 in eighth. Miss the 75 seconds and you don't
qualify.

**The race.** Three laps against seven cars that start around you on
the grid. You get 75 seconds for the first lap and 58 more each time you
cross the line, shown as **EXTENDED TIME**. The race ends at the flag or
when the clock reaches zero.

**Driving.**

- **Gears:** LO pulls hard up to 153 km/h. HI is sluggish from a standstill but reaches 281 km/h. Shift down for a hairpin and the engine slows you.
- **Bends:** a bend pulls you toward its outside, more at higher speed. Chevron signs on the outside warn you that one is coming.
- **Grass:** it holds you to about 70 km/h.
- **Crashes:** touching another car or a roadside sign wrecks yours. Two seconds later you restart in the middle of the road, and the clock keeps running.

**Scoring.** 10 points for every 128 texels driven, 200 for each car you
pass, the qualifying bonus, 200 points for every second left at the flag,
and a finishing bonus from 5,000 for a win down to 200 for eighth.

## Build

The standard CMake build makes `build/Apex.f32` (target `apex`). To build
it alone, only Python 3 is needed:

```sh
python3 demos/apex/build.py
```

`assets.py` draws every picture, the palette and the track from code.
The script assembles the game with FuryASM, packs it with `furypack.py`
and builds the disk with `disk.py`. It then checks that `ART.BIN`, the
first resource after `BOOT.EXE`, landed at the sector the game streams
from.

## Test

```sh
ctest --preset release -R '^apex$' --output-on-failure
```

The test builds a variant with a test driver (`build.py --autopilot`)
that starts a game by itself and steers using a player's inputs. The
debugger runs it through the qualifying lap and the first race lap. It
then checks for CPU faults, Prism and Clover errors, a plausible lap
time and grid slot, and the lap counter.

```sh
build/fm16 build/furyos.bin 110000000 --disk build/Apex.f32 --frame build/apex.ppm
```

## How it works

The display is mode 1, 320 by 200 with 8-bit color.

- **Road.** Tilemap 0 is a 4080 by 64 texel strip of road, rumble strips and grass, cut into 16 by 16 tiles. The raster table gives each screen line its own inverse matrix, and Prism samples the texture through it. For line `dy` below the horizon, `z = 32768/dy` and the step is `128/dy` texels per pixel. The `v` coordinate picks the stripe row: `(z + camera) mod 64`.
- **Curves.** The track is a table of curvature every 64 texels. Each frame Core 0 starts at the camera, pointing straight down the road, and adds up the curvature over each line's depth into a sideways slope and offset. It then writes 121 matrices whose translation shifts the road by that offset and by the player's position. The same per-line offsets place the sprites.
- **Sprites.** Rivals and roadside objects are affine sprites scaled by `d/256`, where `d` is their distance ahead. Their position is `dy = 32768/d` and `x = 160 + (lateral + offset - player)·dy/128`. They are depth-sorted every frame. Four double-size sprites show the message strip. Only the records in use are counted, which keeps Prism's line fetch budget clear.
- **No tearing.** Road matrices, sprite descriptors and sprite matrices are built in DRAM and copied by DMA into whichever of two VRAM banks isn't on screen. The next frame switches `RASTER` and `SPRITES` to that bank well before the road begins at line 158.
- **Sky and HUD.** The sky gradient is a per-line palette write in the raster table. The mountains are tilemap 1, scrolled as the road turns. The HUD is a Prism command list of keyed glyph copies into the framebuffer, submitted after scanout has passed the top rows.
- **Sound.** Clover voice 0 is the engine, with its pitch following speed and gear. Voice 1 is tire squeal or the rumble of grass. Voice 2 is beeps and the crash. Voice 3 plays the short original jingles.

| File | Contents |
|---|---|
| `main.asm` | Memory map, startup, the frame loop, DMA and bank switching |
| `game.inc` | States, physics, rivals, laps, positions and the score file |
| `road.inc` | Curvature integration and line matrices |
| `sprites.inc` | Projection, candidates, sorting and descriptors |
| `hud.inc` | Command lists, text, numbers and the message strip |
| `sound.inc` | Engine, effects and jingles |
| `assets.py` | Art, palette, per-line tables, track and roadside objects |

To change the track, edit `segments` in `assets.py`: each entry is a
length in texels and a curvature in 1/65536 per texel, with positive
values bending right. Chevrons and trees follow automatically. Billboards
use `board_at`. Speeds, gear limits and time allowances are constants at
the top of `main.asm` and in `game.inc`.
