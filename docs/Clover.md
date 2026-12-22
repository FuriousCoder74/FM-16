# Clover implementation notes

## Output and measurements

The signed 12-bit stereo DAC receives the clipped master mix at 22,050 Hz.
The original reduction to eight bits added triangular dither during active
notes. Clover now discards those two random draws per channel, preserving
noise oscillator timing without adding noise to the mix. PCM in ARAM stays
signed 8-bit mono.

The stereo two-pole Butterworth follows the DAC. Coefficients are precomputed by bilinear transform at 22,050 Hz. For k = tan(π × cutoff / 22050), normalize [k², 2k², k²] and [1, 2(k²−1), 1−√2 k+k²] by 1+√2 k+k². Store coefficients in Q24 and history with 12 fractional bits per DAC code. Both Mac playback and CLI WAV capture retain signed 16-bit line samples. Bypass multiplies each code by 16. OUTPUT_MODE selects 0 for 8 kHz (reset), 1 for bypass, 2 for 6 kHz, 3 for 7 kHz and 4 for 9 kHz. Changing mode clears both filter histories. The filter attenuates high frequencies but cannot undo aliasing that has already folded into the passband.

```sh
build/fm16 build/furyos.bin 120000000 --audio build/line.wav --output-filter 8000
build/fm16 build/furyos.bin 120000000 --audio build/dac.wav --output-filter off
```

Run `python3 tests/clover_response.py` after building. The native player reads signed PCM sine bursts through disk DMA. Measurements compare steady-state stereo WAV power to bypass, excluding 20 ms at each boundary. All five modes also returned to digital silence after playback.

| Cutoff | 1 kHz | 6 kHz | 8 kHz | 10 kHz |
|---|---:|---:|---:|---:|
| 6 kHz | 0.00 | −3.01 | −11.40 | −30.86 |
| 7 kHz | 0.00 | −1.15 | −6.90 | −25.71 |
| **8 kHz** | **0.00** | **−0.33** | **−3.01** | **−19.85** |
| 9 kHz | 0.00 | −0.06 | −0.70 | −12.45 |

Values are dB. The default keeps 6 kHz within half a decibel and cuts 10 kHz by about 19.9 dB. The five-second boot capture peaks at −21,775 and +22,995 in signed 16-bit units. All 88,200 channel samples in the final two seconds are zero. Four pan-weighted voices accumulate before master scaling by MASTER / 510 and 12-bit clipping. Two full-scale signals on one side use the available headroom at master 255. Additional coincident peaks can clip. The first 55,125 stereo frames of the default boot produce reference hash `0xd413d5ec` in `tests/devices.cpp`.

## Register additions

See the [generated register map](Reference.md) for byte addresses. All writes are 16-bit. Clover samples the current settings at each frame. The existing 48-byte voice blocks and GATE commands remain valid.

- F2050E OUTPUT_MODE selects the stereo output filter above. Unknown values use the default.
- F20510 X_INDEX selects voice 0–3 in the high byte and the control below in the low byte. A successful read or write at F20512 X_DATA advances the index by one. Reselect before the next voice. Invalid access sets SOUND_ERR and returns zero on reads.
- F20514 PROGRAM_ID selects one of 128 volatile instrument slots. Write 4 + voice to F20516 PROGRAM_CMD to store or 0 + voice to recall. Each snapshot contains the 23 words after GATE and all 18 indexed words. Envelope progress, phase and effect history stay with the physical voice. Recall does not trigger a note. An invalid slot, empty recall or invalid command sets SOUND_ERR. PCM data stays in ARAM. Plan FX_BASE per voice when recalling memory effects to avoid collisions.
- F20518 SEQ_TEMPO controls subsequent delta fetches. F2051A SEQ_RESERVE excludes voices from automatic allocation via bits 0–3. F2051C SEQ_ACTIVE reads the four amplitude envelope activity bits, including releases and excluding effect tails.

| Index | Control | SDK range and reset |
|---|---|---|
| 0–1 | PW_A, PW_B | 1–255 in 1/256 cycles, reset 128 |
| 2–3 | GAIN_A, GAIN_B | 0–255 before mix or ring multiplication, reset 255 |
| 4–5 | TUNE_A, TUNE_B | Q12 multipliers 2048–8192, reset 4096 |
| 6 | SYNTH | bit 0 ring, bit 1 hard sync, bit 2 soft saturation, reset 0 |
| 7 | FILTER_MODE | 0 legacy, 1 low-pass, 2 band-pass, 3 high-pass. Add 4 to cascade two stages. 4 and 5 both use cascaded low-pass. |
| 8–12 | F_ATTACK, F_DECAY, F_SUSTAIN, F_RELEASE, F_DEPTH | times in frames (limits 4410, 11025, 11025), sustain 0–2047, signed depth −255…255. Sustain resets to 2047 and the rest to zero. |
| 13–16 | LFO_WAVE, LFO_TARGET, LFO_RATE, LFO_DEPTH | sine/triangle/saw/pulse 0–3, off/pitch/width/cutoff/amplitude 0–4, hundredths of Hz 0–2000, depth 0–255. Reset zero. |
| 17 | FX_WORDS | 0 selects 4096, otherwise 1–65535 subject to the limits below |

Note-on resets both envelopes, oscillator phases, filter state and LFO phase. Attack, decay and release are linear with a minimum of one frame per segment. Release starts at the current level. The filter adds envelope level × signed depth / 2047 and any cutoff modulation before clamping to 0–255. Zero effective cutoff bypasses the filter. Mode 0 retains the original one-pole path at zero resonance. The other modes use the bounded state-variable stages in decision 027. One or two stages provide nominal 12 or 24 dB/octave low/high-pass slopes. Band-pass slopes are 6 or 12 dB/octave per skirt.

For LFO value m = waveform × depth / 2048, pitch multiplies by (512 + m) / 512, width adds m to both pulse duties, and amplitude scales by (512 − depth + m) / 512. Pitch also affects PCM rate. Soft saturation maps driven x to 2048x / (2048 + |x|) before clipping and crushing. GATE ring and sync bits still work independently of SYNTH.

## Native score

Records remain eight bytes, little-endian u32 delta, u8 opcode, u8 channel, u16 argument. A nonzero delta costs max(1, floor(delta × 256 / tempo)) frames with tempo zero treated as 256. Zero deltas share a frame. The following opcodes use physical voices 0–3 unless stated otherwise.

| Opcode | Meaning |
|---|---|
| 0 | End and signal completion |
| 1, 2, 3 | Note on, off, pitch. Synth frequency in sixteenths of Hz or PCM rate in Q12. |
| 4 | Set tempo for the next delta |
| 5 | Recall program given by argument. The SDK preview guest initializes slots 0–3 from its four voices. |
| 6 | High byte selects a controller, low byte supplies an unsigned value. 0–17 write zero-extended indexed values, 32–37 select mix, pan, cutoff, resonance, drive and wet mix. Use X_DATA for full words. |
| 7, 8 | Start loop with nonzero total pass count, end loop. One level only. |
| 9, 10 | Automatic note on/off with channel as logical ID 0–255. Argument as for physical notes. |

Automatic notes retrigger a matching ID, otherwise use the first idle unreserved voice or steal the oldest note with ties resolved in voice order. The selected voice supplies its own patch. A displaced ID's release is ignored. Physical gate commands take ownership back. Reserve direct voices before starting a score. Invalid records, missing programs, invalid loops or over 128 events in a frame stop playback, set SOUND_ERR and signal completion. SDK duration validation also caps expanded playback at one million records.

## ARAM timing and placement

FX_BASE and FX_WORDS count 16-bit words. Minimum lengths are 16 for delay, 4096 for reverb and 1216 for chorus. Delay reads max(1, floor(words × (A+1) / 256)) frames back. The reverb comb lengths and chorus modulation range stay fixed. Phaser needs no buffer. Resize, relocation or mode change resets local effect history. The SDK checks all sequence, sample and ring spans before export. The core can check only the current sequence record because the hardware has no score length register.

Clover owns the sample edge. Each PCM byte tap, ring word read/write and sequence word fetch then reserves one more ARAM tick ahead of DMA. Interpolation costs two taps. Sequence delta and payload each cost two words. These transfers are accounted for together at the sample boundary. Individual reads are not interleaved with DMA inside a frame. The native editor allocates downward within the top 32 KiB and rejects changes that cannot fit. Playback media can use the remaining space above the score and samples.
