# FuryStudio

[Download the illustrated user guide](studio/FuryStudio.pdf) or [start a project](studio/00-Start.md).
Open `build/FuryStudio.app` and choose **Tools** in the Mac menu bar.
CloverTracker opens first. The other views share a second window.
Use Command and the number below to switch.

| Key | Usage guide | What it edits or inspects |
|---|---|---|
| 1 | [Palette](studio/01-Palette.md) | RGB565 colors and indexed8 image conversions |
| 2 | [Sprites & Animation](studio/02-Sprites.md) | Frames, hotspot, key, animation preview and native sprite records |
| 3 | [Tile Maps](studio/03-Tiles.md) | Atlas and two scrolling layers with shared deduplication |
| 4 | [Combiner](studio/04-Combiner.md) | Blend operations and individual LUT entries |
| 5 | [PCM Editor](studio/05-PCM.md) | Audio import, conversion, trimming and loop audition |
| 6 | [Disk](studio/06-Disk.md) | FuryFS tree, file extraction, adding resources and changing BOOT.EXE on copies |
| 7 | [CPU & Memory](studio/07-Debug.md) | Read-only guest debugging with symbols, core stepping and memory inspection |
| 8 | [Budget & Profiler](studio/08-Profiler.md) | Resident segment sizes and measured CPU, DMA and bus activity |
| 9 | [CloverTracker](studio/09-CloverTracker.md) | Song, samples and instrument patches |
| 0 | [PrismPaint](studio/11-PrismPaint.md) | Draw indexed images and exchange FuryOS art disks |
| FM-16 app | [Art Studio and System Desk](studio/12-Native.md) | Native animation, tile maps, LUT, files, memory and timing |
| FM-16 app | [CloverSampler](studio/10-CloverSampler.md) | Native recording and take exchange |

**Save Project** saves shared artwork and PCM as JSON. **File → Save** in
CloverTracker saves a separate song. Exported files, disk images and debug
sessions are independent. For a reproducible introduction, inspect the
bundled Tidepool disk and run to `FRAME` with a 60,000,000 tick limit.
Profile 400,000 ticks to measure one frame.

To regenerate the manual, run the following from the repository root with
Pandoc and a LaTeX engine installed.

```sh
cd docs/studio
pandoc [0-9][0-9]-*.md --toc -N -o FuryStudio.pdf
```

## CloverTracker in depth

CloverTracker runs in FuryStudio on the Mac and [natively under FuryOS](#native-clovertracker-on-fm-16). It opens [Moonrise](../studio/Moonrise.clover), a four-pattern arrangement for Glass lead, Soft bass, Bell and Sand. [Listen to the exported WAV](audio/moonrise.wav).

![FuryStudio running CloverTracker on macOS](clovertracker.png)

## Start

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target FuryStudio --parallel
open build/FuryStudio.app
```

The app contains its own copies of the headless emulator, FuryOS ROM, SDK scripts and example. This development build needs a local Python 3.9 or newer. It looks for the configured build interpreter first. No additional Python packages are required.

## Try Firefly

Choose **File → Open Firefly Demo** and press **Space**. [Hear the guest render](audio/firefly.wav) or [open the project](../studio/Firefly.clover). Four patterns at 120 BPM last eight seconds. The score, sample and effect buffers occupy 38,594 of 131,072 ARAM bytes.

- Select Lantern and open **Source**. The pluck plays its attack once and loops frames 700–2099. Its delay uses 16 KiB.
- Try Ember bass in **Filter & Mod**. Hold a piano key and vary filter envelope depth. A triangle LFO also moves cutoff. **Source** controls tuning, gain, pulse width, ring modulation and hard sync.
- Flutter uses the LFO for pulse width. Spark filters noise through high-pass and reverb.
- Use **Instrument → Save Instrument…** to build a library of .clovervoice files. **Load Instrument…** replaces the selected channel settings and sample while preserving the patterns.

![Filter envelope and LFO controls](clover-mod.png)

For native editing, export an FM-16 editor disk or run the following from the repository root after building.

```sh
python3 sdk/clovertracker.py studio/Firefly.clover editor -o build/Firefly.f32
```

Mount the disk, restart FM-16 and press **Return**. Select channel 2 and press **F** three times to inspect the bass modulation.

![Firefly playing under FuryOS](firefly-native.png)

## Try a change

1. Press **Space**. The app builds a temporary 32 MiB FuryDisk, runs FuryOS and captures the guest's stereo output. Allow a few seconds. Subsequent plays reuse the last render until the music changes.
2. Stop with **Space** or **Esc**. Click **Song** to switch to **Pattern** and choose pattern 02. The repeat button controls looping.
3. Select a grid cell. **Audition** is on by default. Hold a piano key, drag across the piano, or hold one of the labeled letter keys. Try holding **N** and dragging Mix B or **Filter & Mod → Base cutoff**. Release to hear the envelope tail. The score, cursor and undo history stay put while auditioning. Parameter edits still count as edits.
4. Press **Tab** or click **Write** to hear and enter each note. The cursor advances one row. **Delete** and **Rest** explicitly enter rests in either mode. Use the arrow keys to move and **− / +** to change octave. Press **Tab** again to return to Audition.
5. Click a track header to edit its voice. The **M** button mutes it in the rendered score. The pencil renames it. Choose a shape for each oscillator, drag the mix and pan controls and edit the envelope. Both oscillators follow Clover's native sequencer pitch. An effective cutoff of zero bypasses the filter. Gate sets the percentage of the final row before release.
6. Click the tempo number for direct entry or use the neighboring buttons. The pattern controls insert a blank pattern, duplicate the selection or remove it. A project holds one to eight patterns. Each has 16 sixteenth-note rows. All patterns share four instruments.
7. **⌘Z** undoes an edit and **⇧⌘Z** redoes it. Use **⌘S** to save a `.clover` project and **⌘O** to reopen one. **File → Open Moonrise Demo** restores the bundled song.

To play along on the Mac, start **Song** or **Pattern** playback in **Audition**. Select a track header or use the left and right arrows to choose a sound. Play the keyboard or drag across the on-screen piano. The backing track keeps playing, including when you switch sounds. To practice a part by yourself over the other tracks, mute its channel before starting playback.

The Mac piano uses a separate Clover preview for one live note at a time, even on a muted track. The last key pressed takes over. Holding a key controls the gate and releasing it follows the current patch. Live notes stay out of the project and exports. Writing a note or editing the instrument stops playback.

### Hold a note across rows

In **Write**, enter a note, then press **T** or click **Tie** beside the piano once for each extra sixteenth. Each **TIE** continues the same voice without restarting the envelope or sample. Use **Delete** to replace a tie with a rest, or enter a note to start a fresh attack. Like Rest, Tie edits the grid in either mode. **L** also inserts a tie in both editors.

For a quarter note, set **Gate** to 100% and enter a note followed by three ties. At 50% Gate the same sequence holds for three and a half rows before release. For a sustained sound, check the instrument's Sustain level. A one-shot sample still ends when it runs out of audio. Enable Loop PCM for longer holds.

In **Song** playback a tie on the first row can continue the last note of the preceding pattern. Playback always starts fresh, so a tie at the start of an isolated pattern or after a rest is silent. Ties never wrap from the end of playback to the start.

## Play a sample

Try **File → Open Undertow Sampler Demo** and press **Space**. [Listen to the guest render](audio/undertow.wav) or [open the project](../studio/Undertow.clover). The first channel plays a sampled pluck through delay. The other three use phaser, chorus and reverb.

1. Select a track. Choose **Load sample…** or **⌘I** and pick an integer PCM WAV, AIFF or saved [CloverSampler disk](audio/CloverSampler.md). **File → Load Pluck Sample** supplies a short example.
2. Set octave 4 and hold **Z** to play C4 at the recording's original speed. Higher keys speed it up and lower keys slow it down. Loading a sample opens **Source**. **Loop** repeats the marked region, initially the whole clip. **Back to synth** removes the sample from the voice. Undo restores it.
3. Use **Audition** to test the sound. The existing envelope and effects still apply. A very short gate or low sustain can cut off the sound. **Tab** enables note entry.
4. Save the project to embed the audio. The converter mixes down to mono and resamples to signed 8-bit PCM at 22,050 Hz. A second uses 22,050 bytes. Use **Source → Trim to region** to remove audio outside the markers. Undo restores it. Clips too large for ARAM need shortening before import.

## Shape a voice

| Inspector tab | Controls |
|---|---|
| **Sound** | Choose oscillator waveforms, mix A and B, set pan, shape the amplitude envelope and set Gate. For a sampled voice, **Edit in Source** opens the sample editor. |
| **Effects** | Set Drive, soft saturation and the bitcrusher, then choose a voice effect. |
| **Source** | Set tuning, gain and pulse width per oscillator, ring modulation and hard sync. Sampled voices show the waveform, loop controls and trim tool here. |
| **Filter & Mod** | Choose the voice filter, adjust base cutoff and resonance, and shape the filter envelope and LFO. |

![CloverTracker per-voice effects](clover-effects.png)

- **Gate** sets the fraction of the final row before release starts. At 120 BPM a row lasts 125 ms, so 50% holds for about 62.5 ms. Release determines the tail. Holding a piano key overrides this timing.
- **Base cutoff** sets the starting value for the filter. The filter envelope and an LFO targeting cutoff can raise or lower it. An effective cutoff of zero bypasses filtering. **Resonance** emphasizes frequencies around the cutoff. Try sweeping cutoff with resonance near 180.
- **Drive** raises gain before clipping. Enable **Soft saturation** in Effects for a rounded response. At 1× it adds no gain. At 2× loud peaks flatten and the sound becomes rougher.
- **Bit depth** discards precision from the internal 12-bit signal. **Hold** repeats each value for the indicated number of samples.
- **Voice FX** chooses one effect per channel. Delay has time and feedback. Reverb has size, decay and damping. Chorus has rate and depth. Phaser adds feedback to rate and depth. Wet mix blends the effect with the original. Delay, reverb and chorus default to 8 KiB of ARAM each. Delay and chorus offer 4, 8, 16 or 32 KiB buffers. Phaser uses no ARAM.

The Mac piano lets effect tails ring for up to two seconds after envelope release. A new audition starts with fresh effect history. During song playback, effects continue across notes.

## Exports

**Export** always uses the full song. Pattern-only playback and repeat affect monitoring. Edits stop playback and invalidate any pending render. Wait for **Export complete** before editing again.

| Output | Contents |
|---|---|
| Stereo WAV | 22,050 Hz, signed 16-bit stereo preserving Clover’s filtered 12-bit DAC output. Stops at the end of the final pattern to preserve loop length. |
| FM-16 editor disk | Bootable native tracker with your editable song. See the [round trip](#move-a-project-between-editors) below. |
| Playback disk | A bootable disk with all four patches and the sequence. Mount read-only in FM-16 and restart. It plays once after the startup chime. |
| Clover sequence | Native eight-byte events for unmuted voices. Supply the patches separately when integrating the sequence into another program. |
| PCM bank | Concatenated raw samples in channel order. Place immediately after the sequence at ARAM offset zero. |
| Selected voice patch | The selected voice's 38-byte v1, 46-byte v2 or 82-byte v3 register table. The project retains its name, mute and gate settings. |

The ARAM readout includes sequence, PCM and allocated effects. The native editor always reserves 32 KiB for live effects, leaving 96 KiB for imported samples. The playback disk allocates only active effects. [Decisions 027–030](Decisions.md#027--clover-resonant-filter-effects-and-pcm-sequencing) define the registers and file layouts.

## Native CloverTracker on FM-16

![CloverTracker running under FuryOS with A4 held](clovertracker-native.png)

[Hear a 2.8-second audition on the FM-16](audio/clover-audition.wav). The guest plays C4, E4, G4 and A4. While holding A4 it changes oscillator A from triangle to saw to pulse. This excerpt starts 2.6 seconds into a [keyboard replay](../demos/clovertracker/audition.events), after the boot chime.

Build and open the emulator from the repository root.

```sh
cmake --build build --target FM-16 --parallel
open build/FM-16.app
```

Choose **Disk → Mount FuryDisk…**, select `build/CloverTracker.f32` and press **⌘R**. Mounts are read-only by default. FuryOS loads a [Gemini-16 assembly program](../demos/clovertracker/main.asm). The program reads the keyboard and mouse, draws with Prism, controls Clover and saves through disk DMA.

| Control | Action |
|---|---|
| Click a cell or use arrows | Select the row and channel. Channel numbers follow the order of the Mac voices. |
| Hold a piano key or use **Z S X D C V G B H N J M** | Audition the selected voice. **− / =** change octave. The middle S in a note like CS4 means sharp. |
| **Tab** or click the mode label | Switch between Audition and Write. Write enters the note and advances. **Delete** explicitly enters a rest in either mode. |
| **L** | Insert a tie to hold the preceding note for another row and advance. **T** remains the increase key here. |
| **W / E** then **R / T** | Select a synth field and decrease or increase it. You can also click the field's minus or right arrow. Try holding **N** while pressing **T** twice on OSC A. Mute 1 skips the channel during playback. |
| **F** | Cycle through Sound, FX, Osc and Mod. The synth flags add 1 for ring, 2 for sync and 4 for soft saturation. See [numeric controls](Clover.md#register-additions). Use W/E to select Effect and R/T to choose the slot. Drop Bits and Hold Add control the crusher. Loop PCM repeats a loaded sample. |
| **1–8**, **O / P** | Select an existing pattern or decrease and increase tempo. |
| **Space**, **Return**, **Esc** | Loop the current pattern, loop the whole song from pattern 1, or stop. Starting an audition stops playback. |
| **K** | Stop and write the project to its original writable disk. The status reports success, read-only media, a disk change or a write error. |

### Move a project between editors

1. In FuryStudio choose **Export → FM-16 editor disk…**. Save outside the build tree. You can also copy `build/CloverTracker.f32` there to start with Moonrise.
2. In FM-16 choose **Disk → Mount FuryDisk…** and enable **Allow guest writes to this image** for that copy. Restart with **⌘R**.
3. Make edits, press **K** and check for **SAVED**. Unmount with **⌘E** so FM-16 writes the modified image to the Mac. Restart before using a different project.
4. In FuryStudio use **⌘O** to open the saved `.f32`. **⌘S** will ask where to save a new `.clover` file. The import preserves the voice names and pattern count.

The native editor can change notes, synth parameters, mutes and tempo for one to eight existing patterns. Use the Mac editor for WAV/AIFF import, trimming, loop markers, effect buffer sizing, instrument files, pattern insertion and removal, voice names, undo and exports. Native playback checks the sample clock on timer and input events, so the timing can vary slightly from a sequencer export. See [decision 026](Decisions.md#026--native-clovertracker-editor-disk) for the disk layout.

## Headless equivalents

```sh
cmake --build build --target fm16 furyos clover_native tidepool_sources
python3 sdk/clovertracker.py studio/Undertow.clover editor -o build/Undertow.f32
python3 sdk/clovertracker.py studio/Moonrise.clover sample --voice 1 --sample build/demos/tidepool/pluck.wav -o build/Pluck.clover
python3 sdk/clovertracker.py studio/Moonrise.clover editor -o build/Editor.f32
python3 sdk/clovertracker.py build/Editor.f32 import -o build/Imported.clover
build/fm16 build/furyos.bin 129600000 --disk build/Editor.f32 --replay demos/clovertracker/audition.events --audio build/Audition.wav
python3 sdk/clovertracker.py studio/Moonrise.clover check
python3 sdk/clovertracker.py studio/Moonrise.clover wav -o build/Moonrise.wav
python3 sdk/clovertracker.py studio/Moonrise.clover f32 -o build/Moonrise.f32
python3 sdk/clovertracker.py studio/Moonrise.clover seq -o build/Moonrise.seq
python3 sdk/clovertracker.py studio/Moonrise.clover patch --voice 2 -o build/bass.patch
```

For another build directory, pass `--assets PATH/demos/clovertracker` to the editor export.

Run `ctest --test-dir build -R clovertracker --output-on-failure` to verify project validation, event timing, four independent patch tables, native input, write protection, save and reboot, disk interchange and byte-for-byte WAV agreement with a separate guest boot. On a logged-in Mac, `cmake --build build --target studio-smoke` drives the editor offscreen, exercises undo and project persistence, decodes a bundled render and writes `build/CloverTracker.png`.
