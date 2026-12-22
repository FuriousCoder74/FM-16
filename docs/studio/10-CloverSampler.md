\clearpage

# CloverSampler

CloverSampler runs in the FM-16 emulator. Use it to record a take,
then bring the resulting disk into either FuryStudio audio editor.

![](../audio/cloversampler.png){width=83%}

1. In FM-16 use **Disk → Mount FuryDisk** to open
   `build/CloverSampler.f32` read-only.
   Restart with Command-R.
2. Wait for **READY**. Choose **Hardware → FuryLink 1 → Install
   Mono Sampler**. Pick a Mac input and allow microphone access when
   prompted. Look for **LIVE** and check the input meter. Use **M**
   to toggle idle monitoring.
3. Press **R** to record up to two seconds. Space finishes early.
   Esc cancels the recording and retains the last completed take.
4. Adjust the start with **Q/W** and the end with **A/D**. Press
   **P** to hear it. **V** reverses the selected audio in memory.
   Repeat V on the same range to undo it. **U** resets the marks only.
   **F12** exits to FuryOS when idle.
5. Choose **Disk → Mount Empty Disk** and create a data disk outside
   the build tree. Leave the recorder running. Press **S**, type up to
   eight letters or digits and press Return to create a new PCM file.
   Wait for **SAVED**, then unmount with Command-E. Choose
   **Uninstall Hardware** on the same port to disconnect the input.

An installed input stays available to guests across restarts. Uninstall
it before running other disks. In FuryStudio choose **PCM Editor →
Import** or **File → Load Sample** in CloverTracker and select the
saved `.f32`. Choose a recording if the disk contains several.
The [recorder reference](../audio/CloverSampler.md) covers device
setup, recovery and the DMA interface.

