# Hostile System

Five sectors. One stolen archive leads to the next. Get inside the reactor and erase DIRECTOR before it seals the last airlock.

![The turbine hall during extraction, captured from the native game](preview.png)

## Boot and play

Use FuryOS 2.1. Mount **build/HostileSystem.f32** in the internal drive and restart with Shift released. On macOS use **⌘O** and **⌘R**. On Windows use **Ctrl+O** and **Ctrl+R**. Read-only mounting is fine. Choose **Start Campaign** to begin in Blackout. For practice, use A / D, the left and right arrows, or the stick to choose a later sector. **Start Sector** starts a fresh score at that sector with Rapid Fire. **New Seed** advances the layout number. Options toggle speech, effects audio, music and reduced graphics. Escape at the title returns to FuryOS.

| Action | Mouse and keyboard | Joystick 1 |
| --- | --- | --- |
| Run | A / D or left / right | Left / right |
| Ladder, menu | W / S or up / down | Up / down |
| Jump, confirm | Space, Enter to confirm | A |
| Fire continuously | Hold left mouse button or Ctrl | B |
| Use a marked terminal | E | C or tap Up in reach |
| Dash | Right-click or press Shift | D |
| Pause or go back | Esc | Keyboard |
| Pause menu | R retries, Q returns to title | A resumes |

Press Esc during play to see the sector route along the bottom. The cyan line marks your room. N marks a power node, D the archive, L a shortcut, W a Warden and E the exit. Disabled nodes turn red. Each sector has a distinct skyline behind the scrolling decks.

Hold left and tap right to dash while firing. The runner fires and dashes in the facing direction. Moving the mouse does not change aim. The FM-16 exposes four action bits. Use Shift for dash on a two-button stick. After a loss, Enter, Space or joystick A retries the current sector with the same seed and kit. Your score from previous sectors stays banked. After extraction, use left or right to choose one kit for the next sector and confirm to continue. Esc returns to the title and ends the run. Scores and settings are in memory only.

DIRECTOR's captions appear just below the status bar. The bottom row stays available for controls, objectives and terminal prompts. Turn **Voice Off** in Options to keep the captions without speech.

## Campaign

| Sector | Rooms | Power nodes | Escape | Threats |
| --- | ---: | ---: | ---: | --- |
| 1 · Blackout | 6 | 1 | 28 s | Sentries, watchers, turrets, shutters and arcs |
| 2 · Glasshouse | 8 | 2 | 26 s | Coolant jets in the trench. Climb to the LNK terminal to skip a room. |
| 3 · Ironworks | 9 | 2 | 24 s | The armored Warden blocks the vault. Jump or dash through its spread shots. |
| 4 · Uplink | 10 | 3 | 22 s | Roaming vents and a relay that locks onto your position. Leave the dotted line before the strike. |
| 5 · Meltdown | 11 | 3 | 20 s | A reinforced Warden guards DIRECTOR. Erase it at GET, then outrun the lockdown. |

The 44 room positions use 15 modular layouts. Seed 0 is the curated campaign. Seeds 1–999 vary patrols, extra ledges and arc emitters, and can substitute corridors in later sectors. The four later sectors each offer one LNK shortcut during the escape. You can also keep running right to fight for more points and repairs.

**Rapid Fire** lowers the weapon interval from eight frames to six. **Fast Dash** cuts cooldown from 45 frames to 26. **Double Repair** restores two shield points per cyan cross. Kits last for one sector. Starting in Ironworks, the final node also repairs one point. Recovering the archive repairs two points after Blackout.

| Glasshouse | Ironworks |
| --- | --- |
| ![Glasshouse](glasshouse.png) | ![Furnace hall](ironworks.png) |
| **Uplink** | **Meltdown** |
| ![Relay](uplink.png) | ![Reactor Warden](warden.png) |

## First mission

Head right through **Airlock** and **Foundry**. Fire while running. The gun assists shots close to your aim. Red dots warn of incoming fire. Yellow diamonds warn of rising shutters and live arcs. Jump onto a higher deck or wait for a gap. A cyan cross repairs one shield point and earns 250 points. The cyan line below the shield means dash is ready.

In **Grid Control**, take the right ladder and jump back left onto the high deck. Use the PWR console. During the blackout, belts reverse and turrets lose power. Continue right to **Archive**. Climb to GET and use it to start the **28-second** lockdown clock. Cross **Turbines** and use OUT at the far end of **Extraction**. Jump out of the maintenance trench to cross a room boundary.

On the sector results screen, rank S requires no damage and a clear under 90 seconds. Fewer than four hits earns A. Each disabled robot earns 100 points, each objective 500, each remaining shield point 50 and each full or partial second left 20.

## Build

Use Python 3.9 or later, Pillow and Clang with the MSP430 LLVM IR target. From the repository root on macOS run

```sh
python3 -m venv build/env
source build/env/bin/activate
python3 -m pip install Pillow==11.3.0
python3 demos/hostile_system/build.py
```

Set `CLANG` to select another Clang. The builder uses LOW VISIBILITY's compiler wrapper, Reef's lowering and disk transfer routine, FuryCC, FuryASM and the normal SDK boot and disk packers. No emulator changes are required. It writes two independent 32 MiB disks, **build/HostileSystem.f32** and **build/FurySpeak.f32**. On the second disk type a short English phrase or a number and press Enter. The arrows adjust pitch. Escape exits. This utility uses the same native speech code as the game.

To run the test suite with CMake installed and the Python environment active, use

```sh
cmake --preset release
cmake --build --preset release --target machine furyos fm16 --parallel 4
sh demos/hostile_system/test.sh
```

For the recorded Blackout clear alone, run

```sh
build/fm16 build/furyos.bin 778800000 --disk build/HostileSystem.f32 \
  --replay demos/hostile_system/blackout.events --frame build/hostile/replay.ppm
```

To replay the entire campaign through the ending, run

```sh
build/fm16 build/furyos.bin 4596000000 --disk build/HostileSystem.f32 \
  --replay demos/hostile_system/campaign.events --frame build/hostile/full.ppm
```

## Assets and music

[art.py](art.py) builds the indexed backgrounds, sprite cells, logo, palette and light mask. The small bitmap alphabet extends the project's [Prism3D lettering](../prism3d/assets.py). The supplied visual reference is never loaded into the game.

The title, options and credits share the supplied four-voice [MenuMusic.clover](music/MenuMusic.clover) at 130 BPM. The five gameplay arrangements draw on its D–A–G–C bass movement, F–E–C–D hook and synth patches. Each has two eight-bar CloverTracker projects. The game plays A, then B, then loops back to A. Taking the archive raises playback speed by 9.375% until the sector ends. Music in Options controls both title and gameplay.

| Sector | BPM | Loop | CloverTracker | Arrangement |
| --- | ---: | ---: | --- | --- |
| Blackout | 138 | 27.83 s | [A](music/BlackoutA.clover) · [B](music/BlackoutB.clover) | The menu riff with octave jumps and a detuned lead |
| Glasshouse | 144 | 26.67 s | [A](music/GlasshouseA.clover) · [B](music/GlasshouseB.clover) | Cascading plucks over a syncopated bass |
| Ironworks | 150 | 25.60 s | [A](music/IronworksA.clover) · [B](music/IronworksB.clover) | D and E-flat stabs, metallic percussion and a half-time break |
| Uplink | 156 | 24.62 s | [A](music/UplinkA.clover) · [B](music/UplinkB.clover) | Sixteenth-note arpeggios and a four-on-the-floor pulse |
| Meltdown | 168 | 22.86 s | [A](music/MeltdownA.clover) · [B](music/MeltdownB.clover) | Broken beats, octave bass and the menu hook over a half-time breakdown |

To edit a sector in FuryStudio, keep the same tempo and instruments in both files. Use the first three columns for bass, percussion and a dry synth lead. Leave the fourth blank. The build remaps the lead to the speech voice between lines. While DIRECTOR speaks, the backing fades down and the lead drops out. With speech disabled, the lead continues under the captions. Action effects always have a dedicated voice.

After building the release emulator and ROM, run `python3 demos/hostile_system/soundtrack.py` to hear one pass of each complete arrangement without gameplay. It renders the five stereo WAVs under `build/hostile/` and a combined `build/HostileSystem-OST.wav`. The game disk uses native Clover events and patches. All speech is synthesized during play.

See [verification and architecture](Verification.md) for the test scenarios, memory layout and remaining playtest questions.
