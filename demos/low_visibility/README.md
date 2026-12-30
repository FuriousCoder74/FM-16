# LOW VISIBILITY

Drive north out of an abandoned service bay. A command recording will ask you to restore the relays. Follow the cyan tick at the bottom of the view, stop near Outbound 01 and press **E**. New records print one character at a time. Press **Space** to show the whole message or **Enter** to return to play. The text you recover stays in your archive and opens immediately when revisited. Once Relay 02 is active, cross the northern gate.

The patrols have solid tracks, sloping hulls and separate cannons. Watch the barrel turn back toward you before firing. At the Citadel, look for the break in the western wall or disable the central barrier.

Press **R** when you have a clear view of a patrol. The sight brackets the nearest visible contact and shows its approximate range in metres. Yellow marks a hostile patrol and cyan marks a friendly one. The scope keeps showing nearby contacts behind cover. Listen for the high ping, then a lower echo from the nearest patrol on the scope. A quick echo means it’s close. Stereo placement gives its direction at the start of the sweep, even behind cover. Gunfire and explosions take priority over the pings. A sweep can draw fire.

![A patrol at 17 metres during a sweep](preview.png)

A cyan strip under the crosshair fills as you reload. A red flash along one edge of the viewport tells you where incoming fire came from. Check the shrinking bar below the scope before triggering another sweep.

| Rain over Blackwater | Snow in Whiteout |
| --- | --- |
| ![Blackwater pump gantries in rain](rain.png) | ![Snow blowing past the Whiteout survey station](snow.png) |

![Looking along the Citadel wall toward its closed barrier](citadel.png)

## Build and boot

Run from the FM-16 repository root with Python 3.10+, a Clang capable of producing MSP430 LLVM IR and the SDK sources in this checkout. Set `CLANG` to select another compiler. No Python packages or network services are required.

```sh
python3 demos/low_visibility/build.py
```

Use FuryOS 2.1. Mount **build/LOWVIS.f32** with Disk → Mount FuryDisk in FM-16 and restart with Shift released. FuryOS loads BOOT.EXE. Use a writable copy outside build for personal saves. Building refuses to replace a disk containing progress. Starting a new game creates a fresh checkpoint. The emulator needs only the disk and its normal firmware.

The pilot and command-line checks use the repository's release build. To prepare it and run all LOW VISIBILITY checks on macOS, use the following commands.

```sh
cmake --preset release
cmake --build --preset release --target machine furyos fm16
sh demos/low_visibility/test.sh
shasum -a 256 -c build/LOWVIS.f32.sha256
```

Run `sh demos/low_visibility/test.sh bench` for the two-core Citadel benchmark. It measures page flips, changed scanouts and instructions retired on each core during two seconds parked and two seconds turning. [Rendering and performance notes](Verification.md#dual-core-rendering) explain how to interpret the figures.

For the CLI title screen alone, run `build/fm16 build/furyos.bin 100000000 --disk build/LOWVIS.f32 --frame build/lowvis/boot.ppm`.

## Controls

| Input | Action |
| --- | --- |
| 1–5 at title | New game, Continue, Options, Archive, Credits. Continue and Archive appear when available. |
| W / S, A / D or arrows | Drive, reverse, steer left or right |
| Space | Brake |
| Mouse, J / K, I / U | Aim within the view, slew left or right, raise or lower the gun |
| Left click, Ctrl or F | Fire. Hold for repeated shots. The reload takes 0.8 seconds. |
| E or right click | Use the nearby marked installation or dock at the service bay |
| R | Sweep for 1.5 seconds with extended radar range and sight brackets. Six seconds between activations. |
| M | Pause on the north-up map. The cross marks you, the square marks your destination and dots trace your recent path. Press R just before M to see patrols during a sweep. |
| T | Toggle guidance between the mission and the entry waystation |
| L, then A / D | Revisit records and page through them |
| Esc | Pause or back. From pause, 1 opens controls and 2 restores the checkpoint. |
| Enter | Close panels or retry after a hull breach |

The engine revs as you accelerate, reverse or turn on the spot. Wind shifts across the cockpit, rain patters in sector 4 and a colder gale whistles through sector 6. The engine and weather soften during radio calls.

In Options, 1–3 cycle master, receiver and effects levels, 4 toggles full captions and M mutes audio. The cockpit shows relative direction, approximate metres, heading in degrees from north and the receiver's current ID. Wait near a transmitter for its repeat. Core objectives remain readable with audio muted.

**Service** is available at the south entrance in every sector. Dock with E. Use 1 for a free 2.5-second repair, 2 to save, 3 for ammunition and 4 to leave. Repair and resupply are separate from saving. Sector entry saves automatically and brings ammunition up to at least 12. Damage carries over. A failed save leaves the in-memory retry available for the current session.

## Route notes

| Sector | Route |
| --- | --- |
| The Flats | Read Outbound 01 and Relay 02. Fighting the patrol is optional. |
| Dead Industry | Visit Security and Administration. Use the ruined walls for cover. |
| The Graveyard | Tune in to Station 19. Cross the ridge toward the evacuation waypoint. |
| Blackwater | Read Pumps. Shoot P01, P02 and P03 in the displayed order, then cross the central causeway to Gate Control. |
| The Listening Post | Shoot the jammer feed after reading the archive, then bring local navigation online. |
| Whiteout | Read Survey to reveal mines. Restore Guidance, shoot the eastern feed and reach Command Link. |
| The Citadel | Recover the outer archive. Shoot the power feed for the main entrance or take the western gap. Get the war records. |
| The Last Signal | Read the field relay. Drive west or east to inspect either offer. E opens the terms, Y commits and Esc backs out. |

At Central Command, bring both control endpoints online and extract. Two units accept the new authority. On Severance, destroy both link nodes and activate Disconnect to silence the defense before leaving. The checkpoint after A15 remains available through both outcomes. Return to the title with Enter and select 2 to try the other route.

See [Verification.md](Verification.md) for implementation, test scope, captures and limits.
