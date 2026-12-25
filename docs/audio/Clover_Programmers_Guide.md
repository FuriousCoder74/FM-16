---
title: "Clover Audio Processor"
subtitle: "FM-16 synthesis, sampling and Gemini-16 programming guide"
author: "Furio Systems / FM-16"
date: "21 December 2026"
lang: en-US
fontsize: 11pt
geometry: margin=1in
toc: true
toc-depth: 2
numbersections: true
colorlinks: true
---

<!-- From the repository root, with Pandoc and a LaTeX PDF engine installed:
pandoc docs/audio/Clover_Programmers_Guide.md -o Clover.pdf
-->

# Meet Clover

Clover gives the FM-16 four independent stereo-panned voices. Each voice can
play two oscillators or one recording. A sampled drum can use the same
resonant filter, envelope, distortion and effects as a synthesized bass.
A program can play notes immediately, leave a score running in audio memory,
or reserve one voice for live sound effects while the other three play music.

This guide describes the implemented FM-16 register contract. The musical
controls come first. The [register reference](#registers) gives addresses,
units and packed fields. The [Gemini-16 examples](#assembly) are complete
FuryASM programs for a normal FuryOS boot. No external audio assets are
needed.

## At a glance

| Resource | Capacity or format |
|:--------------------|:-------------------------------------------|
| Voices | Four, numbered 0 through 3 |
| Sources | Up to eight oscillators or four mono samples, in any valid combination |
| Clock | 22,050 stereo frames per second, independent of video refresh |
| Signal | Signed 12-bit stages, wider internal accumulators |
| Output | Signed 12-bit stereo DAC, selectable output filter |
| ARAM | 128 KiB shared by PCM, score and effect buffers |
| Presets | 128 programmable slots shared by all voices |
| Control | 16-bit memory-mapped registers and eight-byte score events |

A **frame** is one instant of audio for both speakers. One millisecond
is about 22 frames. For an interval in milliseconds, multiply by 22.05
and round to the nearest frame. At 120 beats per minute a quarter note
lasts 11,025 frames. Round successive absolute event times before taking
differences to keep a long piece in time.

## Signal path

~~~text
Oscillator A + B, ring or sync    Mono PCM reader
                \                    /
                 One source per voice
                          |
                Resonant voice filter  <- filter ADSR
                          |
         Amplitude envelope -> drive and crusher
                          |
             One effect slot -> stereo pan
                          |
              Sum four voices, master
                          |
         12-bit stereo DAC -> stereo output filter
~~~

Each voice also has a low-frequency oscillator (LFO). Route it to
pitch, pulse width, cutoff or amplitude. The LFO inside a chorus or
phaser runs separately.

# Building a sound

## Oscillators and pitch

Each oscillator has a 32-bit phase accumulator. Frequency words count
sixteenths of a hertz. Multiply hertz by 16 and round. A4 at 440 Hz is
7040, and a second oscillator at 442 Hz is 7072. Mix them near the
center for a slow beating sound. For MIDI key number $n$, the frequency
word is $\operatorname{round}(7040 \times 2^{(n-69)/12})$.

| Code | Wave | Musical use |
|:-----|:----------|:----------------------------------------------|
| 0 | Sine | Smooth fundamental, implemented by a rational approximation |
| 1 | Triangle | Soft lead or bass with a few upper harmonics |
| 2 | Saw | Bright ramp rich in harmonics for filter sweeps |
| 3 | Pulse | Hollow at half width, thinner as duty narrows |
| 4 | Noise | Deterministic broadband source for drums and textures |

Pack A into bits 0–3 and B into bits 4–7 of `WAVES`. For example,
`0x13` selects pulse A and triangle B. Noise draws from a shared
xorshift32 generator seeded with 1. Changing which oscillators use noise
can change subsequent noise samples.

**Tune** multiplies each base frequency by a Q12 ratio. A ratio of 2048
halves frequency, 4096 preserves it and 8192 doubles it. The final
frequency word saturates at 65535. Sequenced pitch writes both frequency
words, so use the independent ratios to preserve an interval across notes.

**Gain and mix** have distinct roles. Each oscillator's gain scales its
signal by gain/255. The mix then crossfades from A alone at 0 to B alone
at 255. A value of 128 is nearly equal.

**Pulse width** is the fraction of a cycle spent high, in units of 1/256.
Try 64 for a quarter-cycle pulse or 128 for a square wave. Both widths
remain independently adjustable when the LFO modulates them.

**Ring modulation** multiplies the two gain-adjusted signals and divides
by 2048, bypassing the crossfade. Both gains matter. Two sine waves
produce sum and difference tones. Try 143 and 161 Hz with pulse waves
for the rougher character of the disk error sound.

**Hard sync** resets B whenever A wraps. Make B audible with the mix,
hold A steady and sweep B's tuning. Sync and ring can operate together.
Either the direct gate flags or the stored synth flags can enable them.

## Playing a recording

Clover reads signed, two's-complement, 8-bit mono PCM from ARAM. Silence
is byte `0x00`. A standard unsigned 8-bit WAV uses `0x80` for silence.
Convert the audio and remove the container header before loading it.
The SDK's `furyaudio.py` converts WAV and AIFF sources to this format.

One source frame occupies one byte. One second at native speed costs
22,050 bytes. A 96 KiB bank holds about 4.46 seconds in total. All four
voices may read the same recording at different rates.

1. Set `START` to the first byte and `END` to the first byte **after**
   playback. All three pointers are byte offsets relative to ARAM.
2. For a loop, set `LOOP` inside the playback range. The first pass
   starts at `START`. Later passes restart at `LOOP`. Choose matching
   waveform levels and slopes at the seam to reduce clicks.
3. Set `RATE` to the number of source bytes advanced per frame in Q12.
   Use 2048 for half speed, 4096 for original speed or 8192 for double
   speed. Pitch and duration change together. A zero rate holds position.
4. Select PCM and any loop or interpolation flags, then trigger the note.
   Preserve the flags when releasing it.

For a sample rooted at key $r$, play key $n$ with
$\operatorname{round}(4096 \times 2^{(n-r)/12})$. CloverTracker uses
C4, key 60, as its root. Linear interpolation blends neighboring samples
using the fractional position. At a loop boundary the next tap comes
from `LOOP`. A one-shot holds the last tap at the boundary, emits its
final frame and raises the audio event. A later PCM note-off is harmless.

**Worked example.** Place 4410 bytes at offset `0x1000`. The full
exclusive end is `0x213A`. To play an attack of 700 bytes and repeat
the following 1400 bytes, set `LOOP = 0x12BC` and `END = 0x1834`.
Bytes past that end remain available in memory. Set `GATE = 0x1D` to
start with interpolation and looping, then `0x1E` to release.

## Envelopes, filtering and modulation

Both envelopes have linear attack, decay, sustain and release (ADSR).
A note-on resets phase, playback position, envelope levels, voice filter
state and LFO phase. Attack rises from zero to 2047. Decay reaches the
sustain level, which holds until note-off. Release falls from the current
level to zero, even when triggered during attack. Each timed segment
takes at least one frame. A completed amplitude release silences the
source. An effect tail can continue.

The amplitude envelope scales the signal by level/2048. A tracker
**gate** of 50% requests note-off halfway through the row. The chip's
`GATE` word carries commands and source flags. The sequencer or CPU
decides when to issue release.

**Cutoff** is a coefficient from 0 to 255, without a direct hertz scale.
Resonance emphasizes frequencies around the cutoff. Start around 64
and increase it while listening for peaks. The effective cutoff is the
base value plus filter envelope level times signed depth divided by
2047, plus any cutoff LFO. Clamp the result to 0–255. **Zero bypasses
the filter**, so keep a downward sweep above zero for a continuously
filtered sound.

| Mode | Response |
|:------|:------------------------------------------------------|
| 0 | Classic low-pass. One pole at zero resonance, two poles otherwise |
| 1, 2, 3 | Low-pass, band-pass, high-pass respectively |
| 4, 5 | Two cascaded low-pass stages |
| 6, 7 | Two cascaded band-pass or high-pass stages respectively |

A state-variable stage gives nominal 12 dB/octave low-pass or high-pass
roll-off. Cascading gives 24 dB/octave. A band-pass has 6 or 12 dB/octave
on each skirt. The filter retains eight fractional signal bits and bounds
its integrator states. For the classic one-pole response the update is
`low += (input - low) * cutoff / 256`.

**Try a plucked bass.** Choose low-pass mode 5, cutoff 44, resonance 70
and filter depth +130. Set filter attack, decay, sustain and release
to 32, 1800, 240 and 450. The cutoff quickly reaches 174 and settles
near 59. Use a longer amplitude envelope to hear the sound darken.

### LFO

Select sine, triangle, saw or square and set the rate in hundredths of
a hertz. For example, 500 means 5 Hz. A zero target, rate or depth
disables modulation. The LFO restarts on note-on. Let $m$ be the
signed waveform times depth divided by 2048.

| Target | Action |
|:----------------|:------------------------------------------------|
| 0 Off | No modulation |
| 1 Pitch | Multiply both tuned frequencies or PCM rate by $(512+m)/512$ |
| 2 Width | Add $m$ to both pulse widths, limited to 1–255 |
| 3 Cutoff | Add $m$ to the envelope-adjusted cutoff |
| 4 Amplitude | Multiply by $(512-\mathrm{depth}+m)/512$ for tremolo |

Try depth 4 for gentle vibrato or depth 48 for a slow pulse-width sweep.
Width only affects pulse oscillators.

## Drive, crusher and pan

Drive scales the signal by $(16+\mathrm{drive})/16$. A value of 0 gives
unity gain, 16 gives double and 48 gives quadruple. Hard clipping limits
the result to $-2048$ through 2047. Soft saturation first maps a driven
value $x$ to $2048x/(2048+|x|)$, rounding off peaks even at unity gain.

The crusher discards 0–11 low bits from the 12-bit signal. Dropping
four bits leaves eight effective bits. The high byte holds a value for
one plus the specified number of frames. A hold byte of 3 updates every
four frames. Updates follow the global sample clock. Zero in both bytes
preserves the full stage precision and update rate.

Pan follows effects. The left gain is $(255-p)/255$ and the right gain
is $p/255$. Center is approximately 128. The four channels sum in a wider
accumulator per speaker. Master scales each sum by `MASTER / 510`
before clipping. At master 255, two full-scale voices panned to the same
side can fill the output range. Reduce master or oscillator gains if
chords clip.

# Effects and audio memory

Each voice has one effect slot after its crusher. The low byte of
`FX_PARAMS` is A and the high byte is B. The low byte of `FX_MIX` is
wet mix, from 0 for dry to 255 for fully processed. Its high byte is
Extra. All four controls are unsigned bytes.

| Slot | A | B | Extra |
|:--------------|:-------------|:-------------|:-----------------|
| 0 Bypass | Unused | Unused | Unused |
| 1 Delay | Time | Feedback | Unused |
| 2 Reverb | Size | Decay | Damping |
| 3 Chorus | Rate | Depth | Unused |
| 4 Phaser | Rate | Depth | Feedback |

**Delay.** With $W$ allocated words, the tap is
$\max(1,\lfloor W(A+1)/256\rfloor)$ frames back. Feedback is $B/256$.
The default 4096 words allow about 186 ms. A 16 KiB ring with A = 171
gives 5504 frames, about 250 ms. For a moderate echo use
`FX_PARAMS = 0x60AB` and `FX_MIX = 0x0040`.

**Reverb.** Two damped combs use $379+4A$ and $506+5A$ frames.
Decay scales feedback by $B/256$. Higher Extra increases damping.
A 211-frame all-pass stage diffuses the result.

**Chorus.** A triangle wave sweeps an interpolated delay between 192
and $192+B$ frames. Its frequency is $(A+1) \times 22050/1048576$ Hz.
A value of 47 gives about 1 Hz.

**Phaser.** Four all-pass stages use the same modulation rate formula.
B controls sweep depth and Extra sets feedback in units of 1/256.
A partial wet mix makes the moving cancellations audible.

All slots process silence after release and preserve history across
retriggers. Changing mode, base or allocated size resets that history.
A wet mix of zero still runs an enabled effect. Select bypass to free
its workspace.

## Planning ARAM

DMA uses system addresses `0x300000` through `0x31FFFF`. Clover PCM
and sequence pointers use offsets from that base, split low word first
and high word second. For example, offset `0x12000` has low word
`0x2000`, high word 1 and DMA address `0x312000`.

**Effect addresses count 16-bit words.** Multiply `FX_BASE` by two to
obtain the ARAM byte offset. Each ring stores signed stage values in
aligned words. `X_FX_WORDS = 0` requests 4096 words. An explicit
allocation must fit within the 65,536-word memory.

| Effect | Minimum words | Minimum bytes |
|:------------------|----------------:|----------------:|
| Delay | 16 | 32 |
| Reverb | 4096 | 8192 |
| Chorus | 1216 | 2432 |
| Phaser or bypass | 0 | 0 |

### Example layout

This example reserves 32 KiB for effects. It leaves 96 KiB for a score
and recordings. All ranges below include their last byte.

| ARAM byte range | Use | FX base | Words |
|:---------------------|:------------------|:----------|-------:|
| `00000–00FFF` | Score | — | — |
| `01000–17FFF` | PCM bank | — | — |
| `18000–19FFF` | Chorus | `C000` | 4096 |
| `1A000–1BFFF` | Reverb | `D000` | 4096 |
| `1C000–1FFFF` | Delay | `E000` | 8192 |

Disable a slot before moving its ring. Set base and size, write its
parameters, then enable it. Keep every ring separate from other rings,
sample regions and the **whole** score. The core checks configured sample
spans, active rings and the current score record. Only the software
knows the full score length. Keep DMA away from live regions.

Clover has priority at the sample edge. Each PCM tap, effect word read or
write and sequencer word fetch reserves an additional ARAM tick ahead of
DMA. Interpolation uses two taps. Reading a score delta costs two words
and the remaining event costs two more. The emulator accounts for these
accesses together at the frame boundary.

# Stereo output

For each stereo channel, multiply the sum of the panned voices by
MASTER, divide by 510 toward zero and clamp to the signed 12-bit range
of $-2048$ to $2047$. The DAC takes this value directly without dither.
Clover still advances the shared noise generator twice per channel per
frame to keep noise waveforms reproducible. The filter may take a short
time to settle after the last sound.

A two-pole Butterworth low-pass follows the DAC. It uses Q24 coefficients
and 12 fractional bits of signal history per DAC code. Mode changes clear both
channels' histories. The output filter acts on the entire mix and has no
resonance control. It reduces high-frequency energy but cannot remove
aliasing already folded into lower frequencies.

| Mode | Setting | At 6 kHz | At 10 kHz |
|:------|:--------------------|----------:|-----------:|
| 0 | 8 kHz, default | $-0.33$ dB | $-19.85$ dB |
| 1 | Bypass | 0 dB | 0 dB |
| 2 | 6 kHz | $-3.01$ dB | $-30.86$ dB |
| 3 | 7 kHz | $-1.15$ dB | $-25.71$ dB |
| 4 | 9 kHz | $-0.06$ dB | $-12.45$ dB |

These are guest PCM measurements relative to bypass. The Mac frontend,
CLI and tracker preserve signed 16-bit stereo line samples. With bypass
each sample equals the DAC code times 16. With filtering the low four
bits carry fractional steps. Use **Hardware $\rightarrow$ Clover Output Filter** in the emulator or pass
`--output-filter` with `off`, `6000`, `7000`, `8000` or `9000` to
`fm16`. A guest can change the setting at runtime.

# Register reference {#registers}

Register addresses and voice block offsets are hexadecimal. Values and bit
numbers are decimal unless prefixed by `0x`. Use aligned 16-bit loads
and stores. Program the patch before the trigger. A group of CPU stores
can span a sample boundary. Clover processes due score commands before
rendering the voices on that boundary.

## Global registers

| Address | FuryASM name | Meaning |
|:---------|:------------------|:--------------------------------------|
| F20500 | `MASTER` | Low byte 0–255, zero mutes |
| F20502 | `SAMPLES` | Read frame counter bits 0–15 |
| F20504 | `SAMPLES_H` | Read frame counter bits 16–31 |
| F20506 | `SEQ` | Score start byte offset, low word |
| F20508 | `SEQ_H` | Score start byte offset, high word |
| F2050A | `PLAY` | Write 1 to start or restart, 0 to stop. Reads zero after end |
| F2050C | `SOUND_ERR` | Error flag. Write zero to clear |
| F2050E | `OUTPUT_MODE` | Global filter mode 0–4. Unknown values use mode 0 response |
| F20510 | `X_INDEX` | Voice in high byte, extended control index in low byte |
| F20512 | `X_DATA` | Read or write selected control, then increment index |
| F20514 | `PROGRAM_ID` | Select slot 0–127 |
| F20516 | `PROGRAM_CMD` | Write 0–3 to recall or 4–7 to store |
| F20518 | `SEQ_TEMPO` | Q8 speed multiplier. Both 0 and 256 mean unity |
| F2051A | `SEQ_RESERVE` | Bits 0–3 exclude voices from automatic note allocation |
| F2051C | `SEQ_ACTIVE` | Read bits 0–3 for active amplitude envelopes, including release |

The clock runs even with every voice silent. Read high, low, then high
again and retry if the two high words differ. For short delays, subtract
a saved low word from the current low word with 16-bit wraparound. Keep
the interval and polling gap within one wrap, about 2.97 seconds.

## Voice blocks

The four bases are `F20540`, `F20570`, `F205A0` and `F205D0`. Add
`0x30` per voice. Prefix each field below with `V0_` through `V3_`.
For example, `V2_PAN` is at `F205A8`. A pointer pair occupies four
bytes, with the second register carrying the suffix `_H`.

| Offset | Field | Encoding |
|:---------|:---------------|:-----------------------------------------|
| 00 | `GATE` | Trigger, release and source flags |
| 02 | `FREQ_A` | Oscillator A frequency times 16 |
| 04 | `FREQ_B` | Oscillator B frequency times 16 |
| 06 | `MIX` | B weight, 0–255 |
| 08 | `PAN` | Left to right, 0–255 |
| 0A, 0C | `START` | First PCM byte |
| 0E, 10 | `END` | Exclusive PCM end, at most 131072 |
| 12, 14 | `LOOP` | PCM loop restart byte |
| 16 | `RATE` | PCM step, unsigned Q12 |
| 18 | `ATTACK` | Amplitude attack frames |
| 1A | `RELEASE` | Amplitude release frames |
| 1C | `WAVES` | A in low nibble, B in next nibble |
| 1E | `DECAY` | Amplitude decay frames |
| 20 | `SUSTAIN` | Amplitude level 0–2047 |
| 22 | `FILTER` | Low cutoff, high resonance |
| 24 | `DRIVE` | Low byte sets additional gain in sixteenths |
| 26 | `CRUSH` | Low byte sets bits lost, high sets extra hold |
| 28 | `FX` | Low slot ID, bits 8 and 9 for score PCM and loop |
| 2A | `FX_PARAMS` | Low A, high B |
| 2C | `FX_MIX` | Low wet mix, high Extra |
| 2E | `FX_BASE` | Effect start in ARAM words |

### GATE commands

| Bit | Mask | Function |
|:----|:---------|:---------------------------------------------|
| 0 | `0x01` | Note on, restart voice and reset phases |
| 1 | `0x02` | Begin release |
| 2 | `0x04` | PCM source when set, synthesizer when clear |
| 3 | `0x08` | Loop PCM at exclusive end |
| 4 | `0x10` | Linear PCM interpolation |
| 5 | `0x20` | Ring modulation |
| 6 | `0x40` | Hard sync |

The chip consumes and clears bits 0 and 1 each frame. The remaining
flags persist until overwritten. For direct programming use `0x01/0x02`
for synth on/off, `0x05/0x06` for plain PCM, `0x15/0x16` for interpolated
PCM and `0x1D/0x1E` for interpolated loops. A zero write alone does
not issue release. For sequenced voices store ring and sync in
`X_SYNTH`, because score note commands replace the gate word.

## Indexed controls

Select `(voice << 8) + index` in `X_INDEX`. Each successful `X_DATA`
access advances by one. Select the next voice explicitly after index 17.
The index is shared. Serialize access between cores and interrupt handlers.
Invalid reads return zero and set `SOUND_ERR`. Invalid writes also set
the flag.

The index column below is **decimal**. The names label control numbers,
not separate MMIO addresses. Ranges are the SDK's accepted settings.
Use the numeric indices in FuryASM.

| Index | Name | Range or flags | Reset |
|:------|:------------------|:--------------------------|------:|
| 0 | `X_PW_A` | 1–255 | 128 |
| 1 | `X_PW_B` | 1–255 | 128 |
| 2 | `X_GAIN_A` | 0–255 | 255 |
| 3 | `X_GAIN_B` | 0–255 | 255 |
| 4 | `X_TUNE_A` | 2048–8192 | 4096 |
| 5 | `X_TUNE_B` | 2048–8192 | 4096 |
| 6 | `X_SYNTH` | 1 ring, 2 sync, 4 soft. Combine by OR | 0 |
| 7 | `X_FILTER_MODE` | 0–7 | 0 |
| 8 | `X_F_ATTACK` | 0–4410 frames | 0 |
| 9 | `X_F_DECAY` | 0–11025 frames | 0 |
| 10 | `X_F_SUSTAIN` | 0–2047 | 2047 |
| 11 | `X_F_RELEASE` | 0–11025 frames | 0 |
| 12 | `X_F_DEPTH` | $-255$ to +255, signed word | 0 |
| 13 | `X_LFO_WAVE` | 0 sine, 1 triangle, 2 saw, 3 square | 0 |
| 14 | `X_LFO_TARGET` | 0 off, 1 pitch, 2 width, 3 cutoff, 4 amplitude | 0 |
| 15 | `X_LFO_RATE` | 0–2000 hundredths of a hertz | 0 |
| 16 | `X_LFO_DEPTH` | 0–255 | 0 |
| 17 | `X_FX_WORDS` | 0 default or explicit ring length | 0 |

For example, write `0x010D` to `X_INDEX`, then 1, 2, 360 and 55 to
`X_DATA`. Voice 1 now has triangle pulse-width modulation at 3.60 Hz
with depth 55. To set voice 1 filter depth to $-64$, select `0x010C` and
write `0xFFC0`. Hardware accepts raw words. Validate ranges in software.

# Presets and autonomous playback

## Storing an instrument

Choose a program slot with `PROGRAM_ID`. Write 4 plus the voice number
to `PROGRAM_CMD` to store that voice, or just the voice number to
recall into it. For example, select slot 7, write command 4 to capture
voice 0, then command 2 to load it into voice 2.

A preset holds the 23 words following `GATE` and the 18 indexed words.
Slots are volatile and initially empty. Recall does not start a note,
copy sample data or restore oscillator phase, envelope progress or echo
history. Reassign a recalled memory effect's base before sharing the
patch across voices. Two enabled rings cannot overlap. An empty recall,
out-of-range program or invalid command sets the error flag.

## Score format

Write eight-byte records in little-endian order to ARAM. Set the
`SEQ` pair to the first record's byte offset, select tempo and reserved
voices, clear stale events and write 1 to `PLAY`. A new start resets
the loop and logical note assignments. Set the desired tempo explicitly
when restarting. The player reads event timing autonomously.

| Byte | Size | Field |
|:------|:----------|:------------------------------------------|
| 0 | 4 bytes | Unsigned delta from the preceding event, in frames |
| 4 | 1 byte | Opcode |
| 5 | 1 byte | Physical voice 0–3, or logical ID for automatic notes |
| 6 | 2 bytes | Unsigned argument interpreted by opcode |

In assembly the four words are delta low, delta high, opcode plus
256 times channel, and argument. For example,
`.word 11025,0,0x0201,7040` waits half a second at unity tempo and
starts A4 on voice 2. Use channel zero for global commands.

| Op | Command | Argument and behavior |
|:----|:--------------|:------------------------------------------|
| 0 | End | Stop and signal the audio event |
| 1 | Note on | Set pitch or PCM rate and retrigger |
| 2 | Note off | Begin release, argument ignored |
| 3 | Retune | Change pitch or rate without retriggering |
| 4 | Tempo | Set speed for subsequent deltas |
| 5 | Program | Recall slot 0–127 on the selected voice |
| 6 | Controller | High byte selects field, low byte supplies value |
| 7 | Loop start | Total passes, 1–65535 |
| 8 | Loop end | Repeat from just after loop start until passes run out |
| 9 | Auto on | Channel is logical ID 0–255. Argument is pitch or rate |
| 10 | Auto off | Release the current owner of the logical ID |

**Timing.** With tempo $T$ a positive delta $d$ takes
$\max(1,\lfloor 256d/T\rfloor)$ frames. Tempo zero uses 256. A value
of 512 doubles speed, and 128 halves it. The first delta is fetched at
start. Changing tempo leaves already scheduled events in place. Zero
deltas execute in order on the same frame. There is one loop level and
a limit of 128 events per frame, including end. End a score outside all
loops. The SDK also bounds duration calculation to one million expanded
events.

**Source.** With `FX` bit 8 clear, notes and retunes write both synth
frequency words. With bit 8 set they write the PCM rate. Sequenced PCM
uses interpolation and takes loop enable from bit 9. For example,
`FX = 0x0301` selects looping PCM through a delay. Direct CPU triggers
use `GATE` flags independently.

**Controllers.** Selectors 0–17 write a zero-extended byte to the indexed
control. Use direct `X_DATA` writes or a preset for negative depth and
values above 255. Selectors 32–37 change mix, pan, cutoff, resonance,
drive and wet mix respectively. They preserve the neighboring byte.
For example, `0x2360` selects 35 and sets resonance to 96.

**Allocation.** An automatic note first looks for the same logical ID,
then the lowest-numbered idle unreserved voice, then the oldest eligible
note. Ties favor the lower voice number. The chosen voice keeps its patch.
A stolen ID's later release is ignored. If all voices are reserved the
automatic note is skipped. Explicit voice commands can still address
reserved voices. A direct gate write takes back ownership. For three
music voices and one dedicated effect voice set `SEQ_RESERVE = 8`.

**Stopping.** Writing zero to `PLAY` stops scheduling. Neither this
write nor an end record releases held notes. Schedule note-offs before
end or issue them directly. `SEQ_ACTIVE` includes envelope release but
excludes effect tails and the final output filter.

## Events and error handling

The audio event is bit 13, mask `0x2000` (8192). It signals score end,
score processing errors and one-shot PCM completion or invalid playback.
Events are shared and can coalesce. A wakeup alone does not identify
which voice finished.

1. Clear the stale edge by writing the mask to `ACK0` on core 0 or
   `ACK1` on core 1. Clear `SOUND_ERR` separately.
2. Start playback and check `SOUND_ERR` immediately. A score start
   beyond offset 131064 fails before playback and need not wake a waiter.
3. Use `wait 8192` or poll the core's pending register. Acknowledge
   the edge and inspect `PLAY`, `SEQ_ACTIVE` and `SOUND_ERR` together.
   If other one-shots are running, continue checking for the expected
   completion.

An invalid sample position silences that voice. A bad effect allocation
passes dry signal. Invalid opcodes, loops, program recalls or event
overflow during playback stop the sequencer. Register and effect errors
can set `SOUND_ERR` without generating a completion event. Correct the
fault before clearing the flag.

# Operating Clover from Gemini-16 {#assembly}

## Addressing a device

FuryASM supplies register symbols from the FM-16 contract. Use an even
register and its adjacent odd register as a pointer pair. The even
register holds the low word. In both listings R12 is zero and R13 holds
`MODEL >> 16`, or `0x00F2`. This makes the pointer `0xF20000`.
The instruction `st r0,[r12],V0_GATE-MODEL` stores R0 at byte offset
`0x0540`, reaching `0xF20540`. Use `ld` with the same addressing
form to read back a register. The examples run on core 0.

Each listing is a complete file. Both assume a fresh boot from the
current FuryOS ROM. Its startup music uses Clover and ARAM. The
`quiet` loop waits until frame 51,000, just after the release tail,
before taking control. This shortcut assumes entry before the first
low-word rollover. In a running application coordinate ownership with
the existing player, check both counter words and initialize every
setting you rely on.

## Example 1 — A lead note

Save this listing as `lead.asm`. The two oscillators differ by 2 Hz.
The filter word packs resonance 64 and cutoff 128. Index zero selects
voice 0 pulse width A. Writing 64 gives a quarter-cycle pulse.

The gate goes on **last**. The CPU waits 11,025 frames, requests release
and halts. Clover continues the roughly 150 ms release independently.
Polling keeps the example short. In a game use elapsed frames or the
sequencer so the CPU can do other work.

~~~asm
.section PRAM
ldi r12,0
ldi r13,MODEL>>16
quiet:
ld r0,[r12],SAMPLES-MODEL
ldi r1,51000
cmp r0,r1
jnc quiet

ldi r0,224
st r0,[r12],MASTER-MODEL
ldi r0,128
st r0,[r12],V0_PAN-MODEL
ldi r0,0x0013
st r0,[r12],V0_WAVES-MODEL
ldi r0,440*16
st r0,[r12],V0_FREQ_A-MODEL
ldi r0,442*16
st r0,[r12],V0_FREQ_B-MODEL
ldi r0,96
st r0,[r12],V0_MIX-MODEL
ldi r0,0x4080
st r0,[r12],V0_FILTER-MODEL
ldi r0,110
st r0,[r12],V0_ATTACK-MODEL
ldi r0,2205
st r0,[r12],V0_DECAY-MODEL
ldi r0,1500
st r0,[r12],V0_SUSTAIN-MODEL
ldi r0,3308
st r0,[r12],V0_RELEASE-MODEL

ldi r0,0
st r0,[r12],X_INDEX-MODEL
ldi r0,64
st r0,[r12],X_DATA-MODEL
ldi r0,1
st r0,[r12],V0_GATE-MODEL
ld r2,[r12],SAMPLES-MODEL
hold_note:
ld r0,[r12],SAMPLES-MODEL
sub r0,r2
ldi r1,11025
cmp r0,r1
jnc hold_note
ldi r0,2
st r0,[r12],V0_GATE-MODEL
halt
~~~

### Variations to try

- Change `0x0013` to `0x0023` to replace triangle B with saw.
- Change the final gate pair from 1 and 2 to 33 and 34 for ring
  modulation. Try 440 and 660 Hz for an audible difference tone.
- Before note-on select index 13 and write 0, 1, 500 and 4 through
  `X_DATA`. Listen for 5 Hz vibrato. Index auto-increment lets you
  load all four parameters after one selection.

## Example 2 — A sampled instrument and a score

Save this listing as `loop.asm`. It contains the entire recording and
score in the first DRAM section. The operating system loads those
bytes into DRAM at `0x100000`. DMA channel 3 transfers them to
`0x300000`. The length is in bytes. Control value 5 starts an
incrementing word transfer, so the length is even. DMA 3 completion
uses event mask 64. Check its own error register before enabling audio.

Seven eight-byte score records occupy offsets 0–55. The following
14 signed bytes make one cycle of a small waveform. The assembly
expressions subtract the score label to produce ARAM-relative offsets
56 and 70. Little-endian word `0x3000` contributes bytes 0 and 48.

The guest stores the PCM setup in slot 7. A program-change event recalls
it. The outer **score loop** repeats a two-pitch phrase twice. The inner
**PCM loop** repeats a single waveform cycle for as long as the voice
sounds. Rate 1024 advances one quarter byte per frame, giving
$22050 / (14 \times 4) = 393.75$ Hz. Rate 1536 raises pitch by a fifth.
Each release has 1102 frames before the loop boundary. The only expected
audio completion here is the score end. The fixed layout guarantees a
valid score start. The program halts after the wait, so it leaves the
completion edge pending.

~~~asm
.section PRAM
ldi r12,0
ldi r13,MODEL>>16
quiet:
ld r0,[r12],SAMPLES-MODEL
ldi r1,51000
cmp r0,r1
jnc quiet

; First DRAM bytes to first ARAM bytes.
ldi r0,0
st r0,[r12],D3_SRC-MODEL
st r0,[r12],D3_DST-MODEL
st r0,[r12],D3_LEN_H-MODEL
ldi r0,0x10
st r0,[r12],D3_SRC_H-MODEL
ldi r0,0x30
st r0,[r12],D3_DST_H-MODEL
ldi r0,finish-score
st r0,[r12],D3_LEN-MODEL
ldi r0,64
st r0,[r12],ACK0-MODEL
ldi r0,5
st r0,[r12],D3_CTRL-MODEL
wait 64
ld r0,[r12],D3_ERR-MODEL
ldi r1,0
cmp r0,r1
jnz failed

ldi r0,0
st r0,[r12],SEQ-MODEL
st r0,[r12],SEQ_H-MODEL
st r0,[r12],SEQ_TEMPO-MODEL
st r0,[r12],V0_START_H-MODEL
st r0,[r12],V0_END_H-MODEL
st r0,[r12],V0_LOOP_H-MODEL
st r0,[r12],V0_FILTER-MODEL
st r0,[r12],SOUND_ERR-MODEL
ldi r0,waveform-score
st r0,[r12],V0_START-MODEL
st r0,[r12],V0_LOOP-MODEL
ldi r0,finish-score
st r0,[r12],V0_END-MODEL
ldi r0,0x0300
st r0,[r12],V0_FX-MODEL
ldi r0,224
st r0,[r12],MASTER-MODEL
ldi r0,128
st r0,[r12],V0_PAN-MODEL
ldi r0,64
st r0,[r12],V0_ATTACK-MODEL
ldi r0,2047
st r0,[r12],V0_SUSTAIN-MODEL
ldi r0,512
st r0,[r12],V0_RELEASE-MODEL

ldi r0,7
st r0,[r12],PROGRAM_ID-MODEL
ldi r0,4
st r0,[r12],PROGRAM_CMD-MODEL
ldi r0,8192
st r0,[r12],ACK0-MODEL
ldi r0,1
st r0,[r12],PLAY-MODEL
wait 8192
ld r0,[r12],SOUND_ERR-MODEL
ldi r1,0
cmp r0,r1
jnz failed
ldi r7,0x600d
halt
failed:
ldi r7,0xdead
halt

.section DRAM
score:
.word 0,0,5,7
.word 0,0,7,2
.word 0,0,1,1024
.word 5512,0,3,1536
.word 5513,0,2,0
.word 1102,0,8,0
.word 0,0,0,0
waveform:
.word 0x3000,0x7058,0x5870,0x0030,0xa8d0,0x9090,0xd0a8
finish:
~~~

## Assemble, boot and check the results

Save the two files in the repository root. With Python 3, CMake and the
FM-16 build prerequisites installed, run the following there.

~~~sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target fm16 furyos
python3 sdk/disk.py lead.asm build/lead.f32
python3 sdk/disk.py loop.asm build/loop.f32
build/fm16 build/furyos.bin 96000000 \
  --disk build/lead.f32 --audio build/lead.wav
build/fm16 build/furyos.bin 96000000 \
  --disk build/loop.f32 --audio build/loop.wav
~~~

Each command runs four emulated seconds and captures 88,200 stereo
frames, including the startup fanfare. The lead begins about 2.31 seconds
in. Listen for one held note with a smooth release. The second file
should play two repetitions of a rising interval. Both programs should
report `fault 0`. In the second program core 0 leaves R7 at `600d`
on success or `dead` on detected failure. In the Mac emulator, mount
either disk and restart to hear it through the current output setting.

## Using the SDK and CloverTracker

The SDK can prepare larger assets while the guest still controls
playback. The following commands run from the repository root after
a full build.

~~~sh
python3 sdk/clovertracker.py studio/Firefly.clover check
python3 sdk/clovertracker.py studio/Firefly.clover wav \
  -o build/firefly-guide.wav
python3 sdk/clovertracker.py studio/Firefly.clover editor \
  -o build/firefly-guide.f32
~~~

The WAV export boots a native preview player and removes the startup
portion. The editor disk boots CloverTracker under FuryOS. Press Return
to play the song. Press F to cycle through Sound, FX, Osc and Mod.
Select a field with W/E and adjust it with R/T. In FuryStudio on the
Mac, choose **File $\rightarrow$ Open Firefly Demo**. Use the Source page to set
loop markers or trim PCM. Use **Filter & Mod** to inspect the filter and LFO.

### Moving a patch into a guest

A raw patch omits the gate command. Version 1 is 38 bytes from
`FREQ_A` through `CRUSH`. Version 2 is 46 bytes and includes the four
effect registers. Version 3 is 82 bytes and appends 18 indexed words.
Load the first 23 words of a v3 patch into the ordinary register block,
select the voice at index zero, then stream the remaining 18 words
through `X_DATA`. Writing all 82 bytes linearly would overwrite the
next voice. Restore default controls when loading older formats over an
existing instrument.

A raw patch references recordings by address. Install its PCM bank and
reserve effect memory before enabling playback. A Mac `.clovervoice`
instrument can carry its own PCM. The preview guest initializes slots
0–3 from its four startup voices. A custom guest can fill all 128 slots.
Standard MIDI input is converted to native events by host software.

# Troubleshooting and further reading

| Symptom | What to check |
|:---------------------|:-------------------------------------------|
| Silence | Set master, pan, oscillator gains or PCM rate, sustain and a valid trigger. Check `SOUND_ERR`. |
| Sound ends immediately | Verify exclusive end, rate, envelope sustain and note-off timing. |
| Wrong sample or noisy data | Check signed PCM, header removal, DMA completion and byte offsets. |
| Click at each loop | Match amplitude and slope at the seam. Check the exclusive end and enable interpolation. |
| A preset changes another voice | Check the 48-byte stride, indexed writes and effect ring aliases. |
| Release changes the timbre | Preserve PCM, interpolation, loop, ring and sync flags in the release command. |
| Missing echo | Check wet mix, word addressing, ring size and overlap. Let the tail finish before changing the slot. |
| Score stops early | Check loop pairing, program validity, channel IDs, 128-event limit and remaining ARAM. |
| Sound persists after stop | Release held gates. Allow envelope, effect and output filter tails to decay. |
| Harsh peaks or hiss | Compare bypass and 8 kHz output, reduce master and drive, then isolate noise oscillators and crusher settings. |

## Repository references

Paths are relative to the FM-16 repository root. The guide is
self-contained for printing.

- `docs/Reference.md` and `spec/contract.py` give the generated names
  and addresses.
- `docs/Clover.md` records output measurements and fixed-point details.
  `docs/Decisions.md`, entries 027–030, records compatibility decisions.
- `core/clover.cpp` implements voices, effects, the sequencer and DAC.
- `firmware/chime.inc` programs the four-voice startup fanfare.
- `sdk/cloverplay.asm` loads a disk asset and four register tables.
- `tests/clover_score.asm` demonstrates reserved voices and allocation.
- `docs/FuryStudio.md` covers editing, import, export and disk exchange.
- `docs/audio/firefly.wav` is a rendered listening example.
