# Sunstone for FM-16

An original top-down action adventure in the style of the classic
console quests. Vorrak the Ashen has broken the Sunstone that kept the
land of Aldmere green. Wren, armed with nothing at first, must explore
the overworld, find the four temples that hide the shards, and climb
Vorrak's spire.

| Title | The meadow | The Mossy Crypt | The Gloomgel |
|:---:|:---:|:---:|:---:|
| ![Title](../../docs/sunstone/title.png) | ![The overworld](../../docs/sunstone/overworld.png) | ![A dungeon room](../../docs/sunstone/dungeon.png) | ![The first boss](../../docs/sunstone/boss.png) |

## Play

Mount `build/Sunstone.f32` and restart, or type `DISKLOAD` at the FuryOS
prompt. On FM-16 OS for Raspberry Pi, pick **Sunstone** in the disk
library. Use a writable copy to keep your progress. The game saves to
`SAVE.DAT` whenever you find a treasure and when you choose **Save and
quit**. **Continue** on the title screen picks up from the last save.

| Keyboard | Gamepad | Action |
|---|---|---|
| Arrows or WASD | D-pad | Walk |
| Space, Z or J | A | Swing the sword |
| X, K or Shift | B | Use the item chosen in the inventory |
| Enter or Tab | C | Open and close the inventory. Left and Right choose an item |
| Space or Enter | A | Continue a conversation, pick a menu choice |
| Esc or P | D | Pause and resume |
| Q while paused | | Save and return to FuryOS |
| Esc on the title | | Return to FuryOS |

**The quest.** Start in the meadow. An old hermit lives in the cave on the
first screen, and he won't let you leave empty-handed.

- **The overworld** is 8 by 6 screens: meadow, the Greenwood, the
  Highcrags, Mirror Lake, the Gravemoor and the Spire Gate. Walk off an
  edge to scroll to the next screen.
- **Four temples** each hold a shard of the Sunstone, guarded by a boss,
  and a treasure that opens the way to the next: **bombs** (the Mossy
  Crypt), a **bow** (the Stone Keep), a **lantern** (the Tide Shrine) and
  the **silver sword** (the Ash Barrow).
- **Vorrak's spire** stands behind a sealed gate that opens only for all
  four shards. Only the silver sword can harm him.

**Dungeons.** Rooms full of monsters shut their doors until every one is
gone. Locked doors take a small key, found in cleared rooms. Cracked
walls fall to a bomb. Some rooms are puzzles: light every torch with the
lantern, or push the loose block. The inventory shows a map of the rooms
you've seen.

**Secrets.** Bombs open cracked rock in the overworld and the lantern
burns brush. Three hidden caves each give a heart container, and a shop
sells potions (40 gems) and bombs (20 gems, once you carry a bomb bag).
Monsters drop gems, hearts and bombs. A potion refills your life.

**Fighting.** At full life the sword throws its light across the room.
Wren turns aside seeds and spears that come straight at her face while she isn't swinging or using an item.
Some foes ignore the sword: try arrows, or a bomb.

If you fall, **Continue** returns you to the door of the dungeon you're
in, or to the meadow, with three hearts.

## Build

The standard CMake build makes `build/Sunstone.f32` (target `sunstone`).
To build it alone, only Python 3 is needed:

```sh
python3 demos/sunstone/build.py
```

`art.py` draws every sprite, tile and the font from code, `world.py`
lays out the overworld, the dungeons and the caves, and `music.py` holds
the original tunes. `assets.py` turns them into `ART.BIN` (tiles and
sprites for video memory), `WORLD.BIN` (every area's tile map) and the
tables the game includes. `build.py` assembles the game with FuryASM,
packs it with `furypack.py`, builds the disk with `disk.py` and checks
that `ART.BIN` landed at the sector the game streams it from.

The sources use two small conveniences that `build.py` expands before
assembly: `.name:` local labels scoped to the routine above them, and
`lv`/`sv`, `lr`/`sr`, `le`/`se` as short forms for a variable, a device
register and a field of the current entity.

## Test

```sh
ctest --preset release -R '^sunstone$' --output-on-failure
```

`checks.py` boots the release build to its title screen, then builds a
test variant that starts at the door of the Mossy Crypt with every item
and holds Up. Wren walks north, uses a key on the locked door and stops
in the next room, whose doors shut behind its monsters. Each run must
finish free of CPU faults and Prism and Clover errors.

Test builds take `--test` (start a new game at once), `--start AREA`
(begin in area 1–5, a dungeon, or 6–10, a cave, with every item) and
`--room N` (begin on screen N of that area, or of the overworld).

```sh
build/fm16 build/furyos.bin 100000000 --disk build/Sunstone.f32 --frame build/sunstone.ppm
```

## How it works

The display is mode 1, 320 by 200 with 8-bit color.

- **Areas.** The overworld (160 by 66 tiles), five dungeons and five caves are byte maps in `WORLD.BIN`, loaded into DRAM at startup. Entering an area expands its map into a Prism tilemap of 16 by 16 tiles with that area's tileset. The camera shows one 20 by 11 screen at a time and scrolls the tilemap to the next screen when Wren walks off an edge.
- **A changing world.** Doors that open, walls that fall and secrets that appear are written both to the DRAM map and to video memory, so they stay changed. `SAVE.DAT` stores the game state followed by the whole world map.
- **Interface.** Tilemap 1 is a 40 by 25 grid of 8 by 8 tiles over the playfield: the status bar, conversations, the inventory, the title and the ending. It's rebuilt in DRAM and copied by DMA only when it changes.
- **Sprites.** Up to 24 entities (monsters, missiles, treasure, people and effects) share one table of behaviors. Sprite records are built each frame in DRAM and copied into whichever of two VRAM banks isn't on screen.
- **Collision.** Every tile has attribute bits: solid, water, bombable, burnable, doorway and target. Wren tests the corners of her feet against them and monsters the corners of their bodies.
- **Sound.** Clover voices 0 and 1 play the music, a lead and a bass line. Voice 2 plays effects and voice 3 the jingles, which pause the music while they play.

| File | Contents |
|---|---|
| `main.asm` | Memory map, startup, the frame loop, input, DMA and the state machine |
| `area.inc` | Areas, screens, scrolling, doors, rooms, puzzles and secrets |
| `hero.inc` | Walking, the sword, items, damage, death and treasure |
| `ents.inc` | The entity table, collisions, pickups and sprite records |
| `ai.inc` | Monster and boss behavior |
| `hud.inc` | Status bar, conversations, inventory, title and ending |
| `sound.inc` | Music, jingles and effects |
| `save.inc` | New game, saving and loading |
| `text.inc` | Every line of text |
| `art.py`, `world.py`, `music.py` | Pictures, maps and tunes |
| `assets.py` | Video memory layout, palette, tile sets and tables |

To change the world, edit `world.py`: `REGION` and `STYLE` set the
overworld's lands and monsters, `STAMPS` places temples and caves, and
`DUNGEONS` lists each dungeon's rooms, monsters, keys and doors. The
build checks that every dungeon has enough keys and that every room can
be reached.
