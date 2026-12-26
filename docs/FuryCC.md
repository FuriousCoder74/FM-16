# FuryCC and FuryC++ for Gemini-16

These experimental cross-compilers turn one source file into a native
FuryOS application. They accept a freestanding subset of C17 and C++17.
The normal assembly build remains independent of Clang.

## Build and run

Run from the repository root with the [standard build](../README.md#build-and-launch)
and a Clang that can emit LLVM IR for the 16-bit MSP430 data layout.
Set `CLANG` or pass `--clang /path/to/clang` to choose the executable.

```sh
python3 sdk/furycc.py demos/compiler/hello.c -o build/HelloC.f32
python3 sdk/furyc++.py demos/compiler/pipe.cpp -o build/PipeCpp.f32
python3 sdk/furycc.py demos/compiler/bands.c -o build/Bands.f32
build/fm16 build/furyos.bin 60000000 --disk build/PipeCpp.f32
```

Mount a disk in FM-16 and restart with Command-R. The C and C++ checks
print a message and return to `READY.`. The eighth register in the first
CPU report, R7, should read `600d`. Type `RUN` to rerun. Bands draws
diagonal stripes and waits for a key.

The output suffix selects the product. Use `.asm` to inspect FuryASM,
`.exe` for an FM16 executable to add to another disk or `.f32` for a
32 MiB boot disk. Use fresh output paths. The default is `-O1`.
`-O0` keeps more local variables and intermediate steps. Neither setting
generates source-level debugging information.

```sh
python3 sdk/furycc.py -O0 demos/compiler/hello.c -o build/hello.asm
python3 sdk/furyc++.py -O1 demos/compiler/pipe.cpp -o build/pipe.exe
python3 sdk/furypack.py inspect --disk --budget build/PipeCpp.f32
ctest --preset release -R cross_compilers --output-on-failure
```

CMake registers this test when Clang passes its target probe. If it is
absent, configure with `-DFURY_CLANG=/path/to/clang` and check `ctest -N`
in the build directory. The probe checks data layout. Actual compatibility
also depends on the IR emitted by that Clang release.

## Write a program

```c
#include "fm16.h"

int fm_main(void) {
    fm_puts("HELLO FROM C\n");
    return 0;
}
```

Define one `int fm_main(void)` or `int main(void)`. Always return a value.
The header supplies C linkage for the C++ entry and the optional
`void fm_worker(void)`. The compiler generates a register header from
`spec/contract.py` during the build.

| Function | Behavior |
|---|---|
| `fm_puts("TEXT\n")` | Core 0 prints a constant string through INT 0. Supply the newline. Use the FuryOS uppercase font and console mode. |
| `fm_core()` | Returns 0 or 1 using COREID |
| `fm_start_worker()` | Start Core 1 at `fm_worker`. Call once from Core 0. |
| `fm_send(word)`, `fm_recv()` | Blocking send and receive over hardware pipes. Arrange matching calls to avoid deadlock. |
| `fm_wait(mask)` | Acknowledge the specified bits on this core, then wait for a new event. The mask must be a nonzero compile-time constant. |
| `fm_key()` | Read the next keyboard event. Zero means empty and bit 15 marks release. |
| `fm_read(offset)`, `fm_write(offset, word)` | Access a 16-bit register at F20000 plus a byte offset, such as `FM_PAL`. Follow the register's alignment and access rules. |
| `fm_mode(mode)` | Core 0 uses INT 4 to switch Prism to page zero, disable layers and reset stride. Returns zero on success. |
| `fm_blit(source, offset, bytes)` | Core 0 copies a near DRAM buffer into VRAM starting at 200000 hex plus the 16-bit byte offset. Synchronous DMA 2 via INT 4. Returns zero on success. |

Use [hello.c](../demos/compiler/hello.c) for pointer traversal, static
storage and arithmetic. [pipe.cpp](../demos/compiler/pipe.cpp) initializes
a global object, starts a worker and receives the result of a templated
method. [bands.c](../demos/compiler/bands.c) uploads an indexed scanline
at a time, then waits for keyboard input or VBLANK. Keep buffers alive
until all readers finish. Pipes convey values. This release supplies no
C++ atomic or shared-memory synchronization library.

## Current language and ABI limits

Clang parses the source with its freestanding 16-bit data layout.
The Python backend lowers text IR to Gemini-16 instructions. FuryASM,
the executable packer and FuryDisk builder validate the result.
The machine runs the generated program entirely on its own cores.

- `fm_byte` is unsigned 8-bit. `int`, `short` and `fm_word` use 16 bits.
  `long` and `fm_long` use 32 bits. Words are little-endian and aligned
  to two bytes. Supported 32-bit operations include loads, stores,
  extension, truncation, addition, subtraction, bitwise logic and equality.
  Wide multiplication, division, shifts and ordering remain open.
- Clang can introduce narrower LLVM integers during optimization. FuryCC
  keeps `i1` through `i16` in one register word and `i17` through `i32` in
  two, with the same operation limits as `i32` for two-word values. Results
  wrap at their declared bit width. Signed operations use that width's
  sign bit. Loads and stores touch only the bytes needed for the value.
  For example, `i7` uses one byte, `i12` uses two, and `i24` uses three
  with a four-byte array stride.
- Near pointers use a 16-bit byte offset in DRAM bank 16. Static data
  occupies 0400–7FFF hex. The two cores have separate descending frame
  areas above that. A single frame is limited to 8192 bytes.
  Use the device functions for MMIO and DMA. Ordinary pointers cannot
  address other banks, PRAM, ROM or video memory.
- Direct functions take at most four argument words. Scalar returns use
  one or two words. The subset supports simple arrays, scalar fields,
  classes, constructors, templates and direct calls when the resulting
  IR is supported. See [decision 039](Decisions.md#039--experimental-near-compiler-abi)
  for register and stack conventions.
- There is no hosted library, general linker for C objects, heap runtime,
  floating-point runtime, exception handling, RTTI, virtual dispatch,
  function pointers, variadic ABI, general aggregate copies or automatic
  destructor registration. Some valid sources produce unsupported IR
  such as `switch`, `llvm.memcpy` or constant address expressions.
  The driver reports the failing operation. Try the other optimization
  level and inspect assembly before depending on a new construct.
  An optimized-away operation can disappear before the backend sees it.
