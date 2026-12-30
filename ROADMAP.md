# FM-16 roadmap

The current prototype boots FuryOS and runs native software on both Gemini cores. The macOS desktop apps share the emulator core with the headless tools.

## Next steps

- [FuryDesk 0.9](demos/furydesk/README.md) ships a [bootable system HD and recovery floppy](docs/FuryDesk_Install.md), Quick Help, DeskCalc and the [static controls SDK](sdk/furydesk/README.md). Verify Windows and physical Pi behavior before the [FuryOS 3.0 release review](docs/FuryDesk_Plan.md#09-release-review).
- Compare deterministic guest replays on Apple Silicon, Linux and Windows. Document verified toolchains and host differences.
- Test controller input and sampler recording on physical devices.
- Verify app bundles on a second Mac before signing and notarization.
- Expand SDK debugging information and document compatibility between native file services and host disk editing.

See the [SDK implementation inventory](docs/FM-16_Software_and_SDK_Roadmap.md#14-implementation-inventory--2026-12-20) and [known limits](BUILDING.md#verification-and-limits) for details. These are development goals without scheduled release dates.
