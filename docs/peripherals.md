# FM-16 FuryLink peripherals

## FuryDrive F32 and HD-256

Install either card in a free Hardware → FuryLink slot. Insert an existing
image from that slot menu. On Mac, **New FuryDrive Image…** creates blank
writable media. On Windows use the [SDK](FurySDK.md#furydrive-images) to
create an HD. Choose read-only access for originals. Eject before changing
cards. From [FuryOS](FuryOS.md#working-with-several-disks), use `VOLUMES`
to see mounted names.

Both cards have ID 8, maker 4616 hex, revision 1 and caps 3. They share
the existing bus grant every six master ticks. F32 has 65,536 sectors,
a 30 ms seek and a 512 KiB/s ceiling. HD-256 has 524,288 sectors, an
8 ms seek and a 2 MiB/s ceiling. Sequential commands can skip seek.
Both use 512-byte sectors, low byte first and 256-word FIFOs.

| Slot offset, hex | Field |
|---|---|
| 40–46 | Type (0 empty, 1 F32, 2 HD), sector bytes, capacity low and high |
| 48–4C | LBA low and high, count in sectors |
| 4E | Present, writable, busy, done, error, RX ready, TX ready, dirty in bits 0–7 |
| 50–52 | Error, completed sectors |
| 54–58 | Generation low and high, free TX words |

Use [generated symbols](Reference.md) such as `L0_FD_LBA_LO`. CMD values
1–7 reset, identify, read, write, flush, abort and eject. Errors 1–8 mean
invalid parameters, absent media, busy, protected, out of range, aborted,
removed or I/O failure. DMA uses a fixed IN source or OUT destination.
Check both DMA and drive completion plus generation. Read completion waits
for FIFO drain. Writes commit whole sectors. FLUSH forces host synchronization.
Synchronous host I/O can delay wall-clock execution without changing guest time.

## Windows

In `build\FM-16.exe`, open **Hardware** and choose one of the four FuryLink slots. Select a device to install or replace it, or choose **Uninstall Hardware** to free the slot. The slot label shows the current device. Changes take effect immediately. Reboot preserves the configuration, and closing the emulator clears it.

Press **Ctrl+O** to mount a matching disk from the table below and **Ctrl+R** to reboot. For saves, mount a trusted copy with **Ctrl+Shift+O**. Applications that check for devices only at startup need to be relaunched after a change.

Loopback works with `Diagnostics.f32`. Mono Sampler supplies a 440 Hz test tone to `CloverSampler.f32`. Scanner and Camera use a test chart and color bars. Modem and Ethernet use simulated services. The printer accepts guest output and supports **Remove Paper** and **Load Paper**. Use **Disconnect** and **Reconnect** on the other cards to simulate an interrupted connection. Physical capture, source selection and print preview are Mac-only.

## macOS

Use **Hardware → FuryLink 1–4** in `build/FM-16.app`. Install a device
in a free slot, mount its disk and restart with Command-R. The programs
use the first matching card. To save, copy the disk outside `build/`,
mount the copy with **Allow guest writes to this image**, then unmount
with Command-E to flush writes before exporting. Each disk contains a native
FuryOS boot program. No Mac app is required for synthetic sources.

| Install | Boot disk in build/ | Try it |
|---|---|---|
| Serial Modem | FuryTerminal.f32 | Type ATDT1, press Return, then try NEWS and BYE |
| Printer | FuryEdit.f32 | Type a paragraph and press F1. Choose Preview Last Print Job in that slot |
| Scanner | FuryScan.f32 | Choose Scanner Image in the slot or leave the chart installed. Press P to preview |
| Camera | FuryCamera.f32 | Start on color bars. After restart select **Choose Webcam** in the slot. Space takes a still, R records a clip |
| Ethernet | FuryNet.f32 | Check for a verified echo reply. Disconnect the cable and press Return to retry |
| Printer or Scanner | PrismPaint.f32 | I imports a gray scan, U undoes it, P prints the canvas |

Device Status shows the source, queue counts and errors. Disconnect leaves
a card installed. Uninstall Hardware removes it and cancels pending slot
DMA. The printer uses Remove Paper and Load Paper instead. Camera selection
lasts until restart, removal or Use Test Pattern. A separately installed
Mono Sampler retains its existing restart behavior.

See the [hardware specification](FM-16_Hardware_and_Emulator_Specification.md#furylink-expansion),
[programming guide](system/FM-16_Programmers_Guide.md#furylink-expansion)
and [decisions 031, 032, 035 and 041](Decisions.md).

## Existing guest interface

Four hot-pluggable slots share a 16-bit, 4 MHz bus with a theoretical
8 MB/s aggregate limit. Host slots 1–4 correspond to guest indices 0–3.
Each window begins at `0xF10000 + index * 0x100`. All offsets below are hex.

| Offset | Current behavior |
|---|---|
| 00–06 | Read ID first. FFFF means absent. MAKER, VER and CAPS follow at successive word offsets. |
| 08, 0A, 0C | STATUS, device-specific CTRL and CMD. CMD 1 flushes the queue and clears IRQ state. |
| 0E, 10, 12 | IN receives a word, OUT sends a word, SIZE gives FIFO capacity in words. |
| 14, 16 | IRQ causes are write-one-to-clear. MASK defaults to 000F. Bits 0–3 mean arrival, consumption, overflow and presence change. |
| 18 | DMA enable bits 0 and 1 permit receive and transmit respectively. Both default on. |
| 1A–1F | Reserved. |
| 20–FF | Profile-specific. The sampler uses 20 for read-to-clear PEAK. |

- ID 1 loops OUT back to IN through a 16-word FIFO. ID 2 revision 2
  is the [Mono Sampler](audio/CloverSampler.md#programming-the-device).
  It packs pairs of signed 8-bit mono samples at 22,050 Hz into a
  256-word receive FIFO, with independent monitoring and recording modes.
- Enabled causes signal CPU event bit 11. Acknowledge the CPU event
  separately. Re-enumerate after a presence change. Removal cancels
  in-flight DMA on that slot with endpoint error 3.
- Program fixed-address word DMA from IN or to OUT. Validate direction
  and enable bits before committing. A readiness probe must leave data
  untouched. Stall on empty input or full output. Keep FIFOs bounded.
  Devices cannot initiate memory access or direct DMA at arbitrary MMIO.

## Guest interface for IDs 3–7

Revision 1, maker 4616 hex, CAPS 3 (PIO and DMA). STATUS is the available
IN word count. SIZE is capacity in words. CMD 1 resets the profile and
cancels outstanding slot DMA. It preserves the selected source, cable or
paper state and last completed print. FuryOS already sends it on INT 1.
The common IRQ bits indicate arrival, consumption, error and presence or
line change. Clear the device latch and acknowledge event 11 separately.

| Hex offset | Name | Access and meaning |
|---|---|---|
| 22 | BYTES | RX frame or row length. Write Ethernet TX byte count before submit |
| 24 | FLAGS | Bits 0–7 indicate RX available, TX room, active, disconnected or out of paper, carrier, done, TX pending, error |
| 26 | ERROR | 0 none, 1 invalid request, 2 disconnected, 3 busy, 4 overflow, 5 camera timed out |
| 28–2E | WIDTH, HEIGHT, X, Y | Configure scanner crop while idle. Camera dimensions are fixed |
| 30, 32 | SEQ, DROPS | Completed source units and drops, 16-bit counters |
| 34, 36 | BAUD, FRAMING | Serial speed and frame configuration |
| 38–3C | MAC0–2 | Ethernet address in wire order, low byte first |
| 3E | ROW | Scanner rows made available since start |

Poll FLAGS and ID before PIO. Program fixed word endpoints for DMA.
Reset before configuring a new operation. Bulk bytes are packed low first
with an unused high byte on odd lengths. Serial and text use only the low
byte of each word. The [native sources](../demos/furylink) use these same
registers. The card models in [cards.cpp](../core/cards.cpp) never access
guest RAM. [The arbiter](../core/dma.cpp) still grants at most one shared
FuryLink transaction per six master ticks.

### 3. Offline serial modem

FuryTerminal starts at 9,600 baud, 8N1. F1 resets the modem and hangs up.
F2 alternates 1,200 and 9,600. Esc exits. ATDT1 dials the local bulletin
board with HELP, NEWS and BYE. ATDT2 selects transparent echo, ATDT3
reports BUSY and other numbers time out. The first three take half a
virtual second to answer. No answer takes three seconds. No sockets,
telephone service or external network are involved.

Use CTRL 0 for modem and 1 for direct byte echo. Both queues hold 256
words. BAUD accepts 300–57,600. FRAMING bits 0–1 select none, odd or even
parity (0, 1, 2), bit 2 adds a second stop bit. Timing includes start,
eight data, parity and stop bits. The virtual peer uses the same framing.
Send CR-terminated AT, ATZ, ATE0, ATE1, ATDT or ATH. One second of silence
on either side of +++ returns to command mode while retaining carrier.

### 4. Printer and FuryEdit

FuryEdit uses the uppercase console and an 8 KiB plain-text buffer. Left
and Right move the insertion point, Backspace deletes, Return inserts LF.
F1 prints the buffer including unsaved changes. F2 saves to a new name
of up to 12 characters. F3 opens a file, replacing the buffer on success.
Esc and Y exit. On a Mac, choose **Keyboard → F1**, **F2** or **F3**
in the emulator menu bar, or hold Fn while pressing the key. Screen
wrapping and the underscore cursor are absent from the printed text.

The Mac keeps the latest completed job per installed printer. Preview
before printing another job or uninstalling. Preview offers PDF, the
current page as PNG, and the system print dialog. No guest command sends
anything directly to a physical printer. The preview limit is 32 pages.

CTRL 0 selects ASCII, 80 columns by 60 lines, CR/LF/CRLF, tabs every eight
columns and form feed. CTRL 1 selects a 640×800 page, 80 bytes per row,
MSB at left, set bits black. CMD 2 begins a job. Send OUT words through
the 256-word queue, up to 64,000 payload bytes. Wait for TX pending to
clear before CMD 3 finishes. Paper-out pauses consumption. Esc cancels a
pending print in either app. Prism Paint uses a 2×2 ordered screen and
DMA 2 to send the 64,000-byte page from DRAM bank 17.

### 5. Scanner

The Mac fits the chosen image on a white 640×800 bed with orientation
applied. Switch to the test chart with Use Test Pattern. FuryScan shows
a 160×100 subsampled preview. S rescans and replaces SCAN.FIM on the
writable disk. Wait for SAVED. Esc cancels a scan or exits when idle.
Prism Paint can import directly into the current canvas with I. Save
with S to commit the new indexed image and grayscale palette.

Set a nonempty crop within the bed before CMD 2. CTRL 0 selects gray8,
1 RGB565. The 640-word row buffer waits for the previous line to drain
before advancing, at most one row per 48,000 ticks. A full RGB565 scan
uses 1,024,000 bytes. FuryScan stages 20 rows at a time in low DRAM and
writes each 25,600-byte batch with INT 3. Disk stalls cannot overrun the
line buffer.

### 6. Camera and Mono Sampler

The camera starts with moving bars. Choose a webcam explicitly after
restart. The Mac center-crops to 8:5, supplies RGB565 frames and shows a
camera indicator. The guest starts and stops the stream. Use V to resume
preview after choosing a device, an error or a completed take. Esc exits
from preview or review and cancels an active recording.

- Space freezes a still. S creates a new SNAP00.FIM through SNAP99.FIM
  subject to available directory slots and space.
- R captures 20 frames at 10 fps. Install the Mono Sampler in another
  slot to include its selected input. The guest warms that input in
  monitor mode during preview and switches it to record at the first
  frame. Without a sampler, clips are silent.
- P reviews the take. S replaces CLIP.FCL. L reads that file and plays
  it through Prism and Clover, including after a cold boot. V returns
  to live view. A new capture reuses the previous take's RAM.
- ERROR without TAKE indicates an unsuccessful capture or source failure.
  ERROR with TAKE can indicate a missing audio track or failed save.
  Check device status, write access and the original disk. A failed save
  leaves the in-memory take available for retry.

CTRL 0 selects gray8, 1 RGB565. CMD 2 starts a frame every 2,400,000
ticks. IN holds one complete frame, at most 16,000 words. A slow reader
keeps the current frame intact and increments DROPS. The app rejects a
gap during a fixed-rate take. A live source gets five seconds for startup
and one second for subsequent stalls. Audio uses one continuous transfer
because a 100 ms interval contains an odd 2,205 samples. A lost sampler
or incomplete audio DMA leaves a silent take with the error lamp lit.

| Actual guest allocation | Bytes |
|---|---:|
| 320×200 RGB565 panel in VRAM at 200000 hex | 128,000 |
| Preview at 220000 hex | 32,000 |
| 20 RGB565 frames at 240000 hex | 640,000 |
| Signed mono PCM at 110000 hex | 44,100 |
| Playback copy in Clover ARAM | 44,100 |

The app uses DMA 2 to receive and display frames and DMA 3 for audio.
Full-rate input totals 342,050 bytes/s. Disk writes run after capture.
The panel uses a single page with a separate offscreen capture buffer.

### 7. Virtual Ethernet

FuryNet sends a numbered 16-byte frame to 02:46:4D:16:00:FE and checks
the reply through DMA. Return repeats, Esc exits. The isolated switch
connects Ethernet cards in this machine. Slot MACs end in 01–04.
Broadcast reaches other connected slots. The echo peer swaps source and
destination. There is no real interface, bridge or TCP/IP stack.

Each TX and RX buffer holds 1,024 words. Queue 14–2,048 bytes without
preamble, padding or FCS, write BYTES, then CMD 2 to transmit. Timing
charges at 10 Mbps for at least 60 bytes plus 24 for preamble, FCS and
gap. Drain RX or discard with CMD 4 before the next submit. A full
receiver drops the whole incoming frame and records an overflow.

## Disk formats and export

FIM1 and FCL1 start with a four-byte ASCII signature, then little-endian
16-bit width, height, format (1 RGB565), frame count, audio byte count,
sample rate and fps. Ignore rate fields on stills and sample rate with
zero audio bytes. Pixel data starts at byte 512, tightly packed, top down,
little-endian. A still or scan holds one frame. Clips hold 20 frames and
optionally 44,100 signed mono samples at 22,050 Hz after the pixels.
Ignore bytes beyond the declared payload.

INT 3 can create the 32,512-byte still. The SDK preallocates the
684,612-byte clip and 1,024,512-byte scan since FuryOS cannot create
files that large. Both are single replaceable slots. Saving clears the
signature first and writes the header last. An interrupted replacement
can lose the previous take. Back up important media before reusing a slot.

After unmounting, export into a **new directory**. The SDK walks FuryFS
chains and writes numbered PNGs and an audio WAV when present.

```sh
python3 sdk/furycapture.py MyCamera.f32 CLIP.FCL Take01
python3 sdk/furycapture.py MyCamera.f32 SNAP00.FIM Photo01
python3 sdk/furycapture.py MyScan.f32 SCAN.FIM Scan01
```

## Verification and limits

Headless replay accepts `0 card 2 6` to install the camera in the third
slot, `tick line slot 1` to disconnect and 0 to reconnect, and
`tick pixels slot byte_count hex_data` for normalized color input.
Snapshots include queued data, selected pixels and completed jobs. Treat
them as private. The Mac controls recorder excludes microphone audio and
requires test patterns for imaging. Use synthetic sources for exact replay.

```sh
cmake --preset release
cmake --build --preset release --parallel 4
ctest --preset release --output-on-failure
cmake --build build --target mac-smoke studio-smoke
```

The tests use synthetic inputs. Check physical webcam permission, latency,
audio sync and system printing on real equipment separately. The offline
BBS awaits feedback. Rich text, network bridges, longer clips, a guest
crop UI and interactive selection among duplicate cards remain future work.
