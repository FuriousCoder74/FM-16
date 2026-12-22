# CloverSampler and the FuryLink Mono Sampler

CloverSampler is a native Gemini-16 recorder for FuryOS. A plug-in
FuryLink device supplies mono audio. Clover plays the result through
one of its four existing voices. It monitors the input continuously and saves multiple named takes per disk. Each take holds up to
two seconds of signed 8-bit mono PCM at 22,050 Hz.

![CloverSampler showing a test signal captured under FuryOS](cloversampler.png)

## Record on a Mac

1. Choose **Disk → Mount FuryDisk…** and select the latest
   `build/CloverSampler.f32`. Leave guest writes off.
2. Press **Command-R** to boot the disk. Wait for **READY**.
3. Choose **Hardware → FuryLink 1 → Install Mono Sampler…**. Any free
   port works. Select a Mac input and click **Install**. Allow microphone
   access if macOS asks. The window title identifies the selected device.
4. Look for **LIVE** in the Mac title bar. The native **INPUT** meter
   responds before any take is recorded. The input label is green while
   monitoring, red during recording and grey when off or unavailable.
   The **CLIP** light holds for about half a second at full scale.
   Adjust the source level on the Mac or interface. Use headphones for
   playback if the speakers feed back into the microphone.
5. Record, edit and audition with the keys below. Choose **Disk → Mount
   Empty Disk…** and create a new `.f32` outside the build tree. You can
   also mount an existing data disk with **Allow guest writes to this image**
   enabled. **Do not restart** when switching disks. The recorder and
   your take stay in memory.
6. Press **S** and type 1–8 letters or digits, for example `SNARE2`.
   Backspace corrects a typo. **Return** creates `SNARE2.PCM` with just
   the gold selection. **Esc** cancels. Wait for **SAVED** before changing
   disks. Repeat with a different name for each take or edit. Existing
   files are protected. If you see **READ ONLY**, mount a writable disk
   and press **S** again.
7. Unmount with **Command-E** to flush the image to the Mac.
8. Choose **Hardware → FuryLink 1 → Uninstall Hardware** to disconnect.
   To change sources, uninstall and reinstall on a free port.

| Key | Action |
|---|---|
| M | Toggle monitoring. This stops or restarts the Mac input session when idle. |
| R | Start a new take from the current input. Recording also works with idle monitoring off. |
| Space | Finish early. The red bar tracks committed PCM. A full take ends automatically at two seconds. During playback, Space stops the voice. |
| Esc | Cancel recording and keep the last completed take. |
| Q / W | Move the start earlier / later. |
| A / D | Move the end earlier / later. |
| P | Play the gold selection through Clover. Press again to restart. |
| V | Reverse the selection in memory. Repeat on the same range to restore it. |
| U | Restore the full selection. Audio edits are retained. |
| F12 | Exit to FuryOS while idle. Save first to keep your work. |
| S | Name and save the selected region on the mounted writable disk. |

During playback a vertical line follows the waveform. Two Prism sprites
share a transparent bitmap. The guest updates their position on each
display refresh from the Clover sample clock, the selected start and
the native playback rate. The line disappears when voice 0 finishes.

If PLAYING appears without sound, check the Mac output route. The app
retries a stopped audio engine and shows AUDIO OUTPUT UNAVAILABLE if
startup fails. M turns off microphone monitoring without losing the take.

The waveform displays one peak per 84 samples. Each trim step is 252
samples (about 11.4 ms). Hold an edit key to repeat. Changes to the
selection are reversible until another take replaces the buffer or the
machine restarts. The sampler boots with the original disk’s startup audio. Named files on a data disk are available in FuryStudio.

**Input access.** The Mac exposes one selected device at a time.
Installing the device gives any running guest access, including after
emulated restarts. CloverSampler automatically requests monitoring
on launch or hot-plug. The session stays open across recording and
playback while monitoring is enabled. Monitoring is visual, without
routing the microphone directly to speakers. **M** pauses monitoring
in this application. Uninstall to revoke guest access. No device is
installed at Mac app launch. If permission is denied, check
**System Settings → Privacy & Security → Microphone**.

**Recovery.** If the input disconnects, stops delivering data for five
emulated seconds or falls behind, the Mac removes the peripheral.
Reconnect and reinstall before pressing R again. A cancelled or
interrupted transfer leaves the previous completed take available.
An unsaved take is lost on restart. A fresh sampler disk contains silence.

## Use a recording in CloverTracker

In FuryStudio select the target voice, choose **File → Load Sample…**
and open the saved `.f32` disk. Choose a recording if the disk has more
than one. The importer checks the disk catalog and follows its FAT chains. Open **Source** to trim or
set loop markers. C4 plays at native speed. Save the tracker project
or an instrument to retain the edited sample.

From the repository root the SDK can also extract or import the take.

```sh
python3 sdk/clovertracker.py "My Samples.f32" pcm --take SNARE2.PCM -o build/take.pcm
python3 sdk/cloverplay.py --pcm build/take.pcm -o build/audition.wav
python3 sdk/clovertracker.py studio/Moonrise.clover sample \
  --sample "My Samples.f32" --take SNARE2.PCM --voice 1 -o build/Recorded.clover
```

New files contain signed 8-bit mono PCM at 22,050 Hz. The file size
is the exact sample count. The guest stages the selection in low DRAM
and uses FuryOS INT 3 to create, write and close the file. A disk swap
during name entry cancels the save. Leave the disk mounted while saving.
An interrupted write can leave an incomplete file.

Older boot disks use a padded `CAPTURE.PCM` and a two-byte `TAKE.LEN`.
The importer still honors that length and assumes two seconds for
original boot disks without it. To start the updated recorder with a
specific take, create a new bootable copy outside the build tree.
Omit `--take` for disks containing just one recording.

```sh
python3 sdk/cloversampler.py "My Samples.f32" "Snare Sampler.f32" --take SNARE2.PCM
```

The audition WAV includes Clover's playback processing. Use the raw
file or the disk for byte-exact reuse.

## Programming the device

Each port has a 256-byte window at `0xF10000 + 0x100 * slot`, with
slots 0–3 corresponding to Mac ports 1–4. Read the ID and manufacturer
before writing. Offsets below are hexadecimal and all accesses are words.

| Offset | Slot 0 symbol | Meaning |
|---|---|---|
| 00 | `L0_ID` | 2 for Mono Sampler, 1 for loopback, FFFF absent |
| 02 | `L0_MAKER` | 4616 hex |
| 04 | `L0_VER` | 2, adds continuous monitoring and peak latch |
| 06 | `L0_CAPS` | 3, programmed I/O and DMA |
| 08 | `L0_STATUS` | Bits 0–8 count queued words, bit 14 input active, bit 15 sticky overflow |
| 0A | `L0_CTRL` | 0 off, 1 record, 2 monitor. Read back mode. Each write clears queues, partial word, peak and overflow. |
| 0E | `L0_IN` | Read two signed PCM bytes, earlier sample in low byte |
| 12 | `L0_SIZE` | FIFO capacity, 256 words |
| 20 | `L0_PEAK` | Read and clear maximum absolute signed PCM magnitude, 0–128. Independent of FIFO reads. |

The sampler has no transmit endpoint. Unimplemented fields read as
zero. A read of an empty FIFO waits. A transfer needs an even byte
count. Poll the status count before a CPU read if blocking would be
unsafe. The guest clock consumes at most one available input byte per
Clover frame. Lack of host data stalls delivery. In monitor mode a full FIFO replaces the oldest
word with the latest one. The guest can inspect levels without draining
the FIFO. Read the peak register once per display frame. In record mode
a full FIFO drops new words and flags overflow. The Mac adapter discards
queued preview data on transition to recording. FuryLink event mask 2048 covers attachment,
removal, data readiness, consumption and overflow. DMA completion has
its own mask.

### DMA recipe

The [native application](../../demos/cloversampler/main.asm) scans
all four slots. For an audio input in slot 0, point DMA 3 at system
address `0xF1000E`. Set the destination to `0x110000`, length to
44,100 bytes and high length word to zero. Write 1 to `L0_CTRL`.
Clear the previous channel edge with `ACK0 = 64`, start with
`D3_CTRL = 13` (fixed word source and incrementing destination), and
wait for mask 64 or keyboard activity. The CPU can do other work
while the hardware waits for input.

Read `D3_ERR` and device status before clearing control. On cancellation
abort DMA first with `D3_CTRL = 2`. Unplugging during transfer ends the
channel with error 3. For a deliberate early finish, abort the channel,
check for error 2 and subtract D3_LEFT from the original byte count.
Switch control back to 2 to resume monitoring. The guest copies a successful take from DRAM to
ARAM with DMA 2 and renders the peak plot itself. Playback uses Clover
voice 0 with the selection start and exclusive end, rate 4096 and gate 5.

The recorder limits each take to 44,100 samples. Other
guests can issue different even-length transfers or use successive
buffers. The device does not allocate ARAM, alter the Clover DAC or
consume a synthesis voice during recording.

## Verification

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target FM-16 FuryStudio sampler_checks
ctest --test-dir build -R clover_sampler --output-on-failure
cmake --build build --target mac-smoke
```

The native test feeds synthetic PCM, checks exact bytes after DMA,
auditions, cancels, detaches, swaps disks, saves two selections, rejects
duplicates and checks legacy boot audio. The Mac smoke test
uses a synthetic signed 16-bit Core Media buffer and checks the four
resulting bytes in guest DRAM. It also stops an offline AVAudioEngine,
auditions a synthetic take with monitoring active and verifies the
rendered output on both channels after recovery. It saves that take on a
new data disk and verifies the bytes after unmounting. Neither test opens
a microphone.
