\clearpage

# PCM Editor

Choose **Tools → PCM Editor** (Command-5). Start with the bundled
pluck or import a recording to prepare it for a Clover voice.

![](pcm.png){width=85%}

1. **Import** accepts mono or stereo integer PCM WAV or AIFF, raw
   signed 8-bit `.pcm` at 22,050 Hz, or a saved CloverSampler disk.
   The SDK converts audio to mono at 22,050 Hz. The clip must fit in
   131,072 bytes after conversion.
2. Drag over the waveform. **Start** includes its sample. **End**
   excludes it. For the first tenth of a second use 0 and 2205.
3. Choose **Play region**. Enable **Loop** and play again to check the
   join. If it clicks, move the two markers toward similar waveform
   heights and slopes. The editor plays the selected samples directly.
   Use CloverTracker to hear the voice envelope, filter and effects.
4. **Crop** keeps the selection and moves the markers to the new ends.
   **Undo** restores the discarded material. **Select all** expands
   the selection within the current clip.

**Export WAV** and **Export .pcm** write the entire current clip.
Crop before exporting to keep just the selection. Save Project to keep
the markers and loop switch. To use the result in a song, export WAV,
return to CloverTracker with Command-9 and choose **File → Load
Sample**. Recreate the desired loop in **Source**. Leave ARAM space
for other voices, the sequence and any effect history.

