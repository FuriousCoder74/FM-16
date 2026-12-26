# Contributing to FM-16

Start with the [build guide](BUILDING.md). A good first change is a small guest program, a regression test or a correction to a programmer’s guide. For changes to instruction encoding, timing, file formats or system calls, open an issue first so other developers can review compatibility.

## Find the code

| Area | Start here |
|---|---|
| CPUs, memory, DMA and devices | [core](core/), [machine specification](docs/FM-16_Hardware_and_Emulator_Specification.md) |
| Instructions, registers and memory regions | [contract](spec/contract.py), [generated reference](docs/Reference.md) |
| Boot and file services | [firmware](firmware/), [FuryOS ABI](docs/FuryOS.md) |
| Assembler, linker, compilers and disk tools | [sdk](sdk/), [SDK guide](docs/FurySDK.md) |
| macOS UI and creative tools | [frontend](frontend/), [studio](studio/) |
| Native applications and regression tests | [demos](demos/), [tests](tests/), [Prism test matrix](docs/PrismTesting.md) |

## Try a change

1. Create a topic branch. Build the release preset and run the tests before editing.
2. Copy [diagnostic.asm](demos/diagnostic.asm) to `demos/experiment.asm`. Change its output, then assemble and boot the disk.

```sh
python3 sdk/disk.py demos/experiment.asm build/experiment.f32
build/fm16 build/furyos.bin 48000000 --disk build/experiment.f32
```

The original diagnostic leaves Core 0 R7 at `600d`, with both fault fields zero. For a visual check, append `--frame build/experiment.ppm`.

3. For hardware changes, add a guest fixture and check its effects in the emulator. Keep timing deterministic. Exercise actual instructions, pipes, DMA and device registers. Keep host UI code outside the core.
4. Reuse shared SDK formats. Check size, placement and alignment before booting a new disk. Record changes to public contracts in [Decisions.md](docs/Decisions.md).

When changing the registry, regenerate the reference and review the diff.

```sh
cmake --build build --target contract
cp build/Reference.md docs/Reference.md
ctest --preset release -R registry
```

## Before a pull request

For a new or renamed game, demo or application disk, follow the [FuryDisk shipping checklist](AGENTS.md#shipping-a-furydisk). Register every playable output in [tools/disks.py](tools/disks.py) so it reaches both the desktop disk pack and the Raspberry Pi library.

Follow the surrounding style and [.clang-format](.clang-format). Keep the change focused. Rebuild, run the full suite and check the patch.

```sh
cmake --build --preset release --parallel 4
ctest --preset release -j4
git diff --check
```

For UI changes, run the relevant `mac-smoke` or `studio-smoke` target in a logged-in Mac session. For Reef, follow its [test guide](demos/reef/README.md#test).

Describe what changed, how to reproduce it, which host and compiler you used, the tests you ran and any remaining gaps. Include a screenshot for visible changes. Check staged files for personal paths, recordings, saves and secrets. Include attribution and license details for new assets. Contributions follow the [project licenses](THIRD_PARTY_NOTICES.md).
