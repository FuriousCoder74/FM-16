# FM-16 roadmap

The current prototype boots FuryOS and runs native software on both Gemini cores. The macOS desktop apps share the emulator core with the headless tools.

## Next steps

- [FuryDesk 0.8](demos/furydesk/README.md) includes the [static controls SDK](sdk/furydesk/README.md) and DeskCalc. Next, review [FuryOS 3.0 startup](docs/FuryDesk_Plan.md#what-boots-in-furyos-30), freeze controls and test compatibility for 0.9.
- Compare deterministic guest replays on Apple Silicon, Linux and Windows. Document verified toolchains and host differences.
- Test controller input and sampler recording on physical devices.
- Verify app bundles on a second Mac before signing and notarization.
- Expand SDK debugging information and document compatibility between native file services and host disk editing.

See the [SDK implementation inventory](docs/FM-16_Software_and_SDK_Roadmap.md#14-implementation-inventory--2026-12-20) and [known limits](BUILDING.md#verification-and-limits) for details. These are development goals without scheduled release dates.
