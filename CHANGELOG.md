# Change log

## Unreleased

- [FuryDesk 0.9](demos/furydesk/README.md) brings windows, folders, terminal sessions, file operations, saved layouts and DeskCalc to FuryOS 2.1. The [system kit](docs/FuryDesk_Install.md) includes a bootable HD and a recovery floppy. Press F6 to find the system drive and open it. The [FuryDesk SDK](sdk/furydesk/README.md) includes the standalone calculator example.
- [Four native disks now require FuryOS 2.1](docs/FuryOS_2.1_Program_Audit.md). Reef expands to nine chapters with charts and fishing waypoints, LOW VISIBILITY adds solid Prism3D tanks, connected walls, sector horizons, a map trail, rangefinding, rain, snow and [parallel rendering on both Gemini cores](demos/low_visibility/Verification.md#dual-core-rendering), Hostile System adds sector skylines and a pause route, and PrismPaint adds stipple, wood and weave pens.
- The [assembly reference manual](docs/FM-16_Reference.pdf) and [debugger walkthrough](docs/FurySDK.md#debug-assembly-by-source-line) cover native development. FuryASM and the disk packer can now emit source maps for the Mac Assembly Debugger and FuryDbg. Both support per-core breakpoints, stepping and access watches.
- `tools/disks.py` lists every disk that ships, and both the desktop release and the Raspberry Pi image take their disks from it. PRISM: Beyond the Horizon, LOW VISIBILITY, Hostile System and FurySpeak now ship in both, and their build scripts run automatically.
- [Sunstone](demos/sunstone/README.md), an original top-down action adventure in FuryASM: an overworld of 48 screens, four temples and a final spire, a sword, bombs, a bow, a lantern and a silver sword, five bosses, a shop and secret caves, with saves to `SAVE.DAT`.
- Dual-core Gemini-16 emulator, Prism graphics, Clover audio and FuryLink peripherals.
- FuryOS ROM, native disk utilities, assembly and compiler tools, and a headless debugger.
- FM-16 and FuryStudio for macOS, including PrismPaint, CloverTracker and sampling tools.
- [PRISM — Beyond the Horizon](demos/prism3d/README.md), the [Prism3D library](sdk/prism3d/README.md) and [LOW VISIBILITY](demos/low_visibility/README.md), an eight-sector vehicle combat adventure.
- Native demos, Splashdown and a separate Reef build.
- Source assets included in ordinary Git, with local release packaging and contributor guides.
- FM-16 OS: Bluetooth game controllers, keyboards and mice pair with the Pi's built-in radio from the FM-16 menu and reconnect on their own, with no BlueZ: Bluetooth LE devices (HID over GATT, such as Xbox Wireless Controllers) and classic ones (through the kernel's HIDP driver, such as PlayStation and Switch Pro controllers and Apple's Magic Keyboard and Mouse). A keyboard that asks for a code gets one on screen to type.
- FM-16 OS: a controller's right stick moves the mouse pointer, with RB and LB as the left and right buttons.
- FM-16 OS: the FM-16 logo fills the screen from the moment Linux starts until FuryOS is ready, in place of a blank screen and boot text.
- FM-16 OS: the Raspberry Pi 5 fan follows the CPU temperature (the kernel's `pwm-fan` driver) instead of running at full speed.
- FM-16 OS: long messages in the FM-16 menus wrap onto a second line.
- FM-16 OS: a bootable Raspberry Pi microSD image with its own init and DRM, ALSA and evdev drivers, booting to the READY prompt with the disk library on Ctrl+O, Ctrl+Q to quit a program back to the library, verified saves that survive SD card errors, and faster per-tick emulation in the shared core with a cross-build determinism suite.
