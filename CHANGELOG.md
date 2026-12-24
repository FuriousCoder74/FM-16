# Change log

## Unreleased

- Dual-core Gemini-16 emulator, Prism graphics, Clover audio and FuryLink peripherals.
- FuryOS ROM, native disk utilities, assembly and compiler tools, and a headless debugger.
- FM-16 and FuryStudio for macOS, including PrismPaint, CloverTracker and sampling tools.
- [PRISM — Beyond the Horizon](demos/prism3d/README.md), the [Prism3D library](sdk/prism3d/README.md) and [LOW VISIBILITY](demos/low_visibility/README.md), an eight-sector vehicle combat adventure.
- Native demos, Splashdown and a separate Reef build.
- Source assets included in ordinary Git, with local release packaging and contributor guides.
- Apex Circuit, an original pseudo-3D racer in FuryASM: per-line Prism matrices for the road, scaled sprites, qualifying and a three-lap race.
- FM-16 OS: a bootable Raspberry Pi microSD image with its own init and DRM, ALSA and evdev drivers, booting to the READY prompt with the disk library on Ctrl+O, Ctrl+Q to quit a program back to the library, verified saves that survive SD card errors, and faster per-tick emulation in the shared core with a cross-build determinism suite.
