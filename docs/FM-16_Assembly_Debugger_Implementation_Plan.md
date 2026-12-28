---
title: "FM-16 Assembly Debugger"
subtitle: "FuryDbg extension and source-level debugging implementation plan"
author: "Furio Systems"
date: "December 2026 — proposal"
lang: en-US
fontsize: 11pt
geometry: margin=0.9in
toc: true
toc-depth: 2
numbersections: true
colorlinks: true
header-includes:
  - \usepackage{microtype}
  - \setlength{\emergencystretch}{3em}
---

# Decision

Extend FuryDbg rather than starting a second debugger. The revision-1
system programmer guide already documents a JSON-returning headless
debugger, snapshots, bounded execution, register/memory stop
conditions, profiling and deterministic replay, plus the Mac app's
Debug menu and single-core stepping. That is an unusually useful
starting point for an assembly programmer.

The missing experience is a source-aware debugger that understands
Gemini-16's two independent cores, separate memory regions, device
timing and the exact assembly program loaded by the FuryOS ROM.

This is a proposal for implementation in the existing FM-16 repository,
not a claim that the proposed commands or UI already exist. The live
repository was not accessible while writing this plan. Begin by
auditing the actual implementation and tests; do not reimplement
features already available.

# Present baseline

The saved system guide documents the following commands, entered one
per line after running the executable:

~~~sh
build/furydbg build/furyos.bin --disk build/Diagnostics.f32
~~~

| Existing documented command | Purpose |
|:---|:---|
| until 0 0 50000000 | Bounded execution; stop before Core 0 fetch at 0 |
| state | Machine state as JSON |
| when 0 7 0x600d 50000000 | Wait for Core 0 R7 = 600D |
| watch 0x100000 50000 | Stop on changed memory byte |
| peek 0x100000 16 | Non-destructive memory inspection |
| run 1000000 | Advance a virtual interval |
| profile 1000000 | Profile an equivalent interval |
| save build/start.fmstate | Complete machine snapshot |
| restore build/start.fmstate | Restore validated state |
| hash | Deterministic machine checksum |
| quit | Finish session |

Use a new snapshot name and disposable disk copy. Mac Debug menu
stepping already advances the whole virtual machine until the selected
core steps; the peer and independent devices are not frozen.
The native diagnostics report 600D in R7 on successful completion
or DEAD on failure.

A practical baseline smoke test, using the existing CLI:

~~~text
until 0 0 50000000
state
save build/start.fmstate
run 1000000
hash
restore build/start.fmstate
profile 1000000
hash
quit
~~~

Confirm the two hashes are identical, assuming no external events
or intentional mutations are introduced between runs.

# Goals and non-goals

## Goals

- Debug the same FuryOS bootable disk that will run on target hardware.
- Navigate source, symbols, machine code and data in both cores.
- Set per-core breakpoints, inspect flags, registers, stacks, faults,
  pipes, interrupts, DMA and independent devices.
- Diagnose deadlocks, races, bad pointers, stalled DMA, invalid drawing
  lists, and audio configuration mistakes.
- Preserve timing and deterministic replay. Debugging is observation of
  the machine, not a guest-visible new processor mode.
- Develop on Apple Silicon with the existing CLI and desktop app.
- Make the same backend suitable for optional VS Code integration.

## Non-goals for the first release

No new guest ISA or hardware registers, no separate debug firmware,
no replacement emulator, no automatic code patching, no change to
clock ratios, no native on-machine monitor cartridge, no mandatory
new disk format. Do not require a graphical IDE to use the debugger.

# Architecture

~~~text
VS Code (later)       Mac Debug panel       CLI / JSON
      |                      |                  |
      +----------------------+------------------+
                             |
                 Shared debug session API
                 - run control / stop reasons
                 - symbol + source resolver
                 - pure inspection / trace
                 - snapshots and replay
                             |
                    existing Machine core
      +----------+-----------+----------+-----------+
      |          |           |          |           |
    Core 0     Core 1       DMA       Prism       Clover
      |          |           |          |           |
      +-------- guest time, bus and peripheral state+
                             |
                     disk / I/O / FuryLink
~~~

Use a shared library boundary rather than replicating stepping,
decoding or breakpoint logic in shell, UI or VS Code. Keep the current
FuryDbg JSON protocol compatible. Add capability negotiation or
version fields for new structured output; preserve old commands
and their established meanings.

Audit anchors: `spec/contract.py`, `docs/Reference.md`,
`docs/FurySDK.md`, `docs/Decisions.md`, `core/machine.hpp`,
existing FuryDbg target, Mac Debug menu, SDK assembly and disk
tools, `tests/`, and snapshot/profile/replay implementation.
Discover actual paths rather than creating duplicate files.

# Source-level build metadata

## Assembly pipeline

Keep source and debug metadata on the host. The ordinary
`sdk/disk.py main.asm output.f32` workflow should remain valid.
Add an optional flag only after inspecting the existing packer's CLI
(e.g. proposed `--debug-map output.fmdebug.json`). Generate the
debug map during the actual assembly and packaging pass so it
describes exact emitted bytes and relocated addresses.

A proposed sidecar schema:

~~~json
{
  "schema": "fm16-debug-map-v1",
  "contract": {"revision": 1, "digest": "..."},
  "build": {
    "source_revision": "...",
    "boot_exe_sha256": "...",
    "rom_sha256": "..."
  },
  "entry_pc": 0,
  "sources": [
    {"id": 0, "path": "main.asm", "sha256": "..."}
  ],
  "segments": [
    {"region": "PRAM", "address": 0, "size": 16}
  ],
  "symbols": [
    {"name": "start", "region": "PRAM", "address": 0}
  ],
  "lines": [
    {"address": 0, "bytes": 4, "source": 0, "line": 2}
  ]
}
~~~

This schema is illustrative and the values are placeholders, not
a claim about any real program file. Store explicit byte addresses
and instruction extents, source IDs, line/column, include provenance,
section and symbol kind. For data directives emit a data range, not
an executable source mapping. Include optional macro expansion and
logical source locations if supported. The assembler must expose the
same encoding rules to the disassembler via the canonical contract.

Use a stable build identifier or BOOT.EXE hash, not merely the disk
filename. A disk's save data can change without changing the code.
Resolve symbols only after verifying the loaded executable (and ROM
where applicable); flag stale mappings rather than showing incorrect
lines. Record different maps for different executable launches.
Associate optional firmware symbols with exact ROM identity.

## Source breakpoint resolution

A source line maps to zero, one or many instruction addresses. A
non-executable line is unresolved; offer the next executable line
only with explicit indication. An assembly macro may have multiple
addresses. In the UI show the exact line and core scope: Core 0,
Core 1, or both. Labels can resolve to data and must not accidentally
become executable breakpoints.

All addresses, instruction lengths and ranges are in bytes, not
words. Validate executable addresses are aligned and in PRAM or ROM.

# Run control and breakpoint semantics

Maintain one coherent scheduler state. A pause freezes virtual time
for the entire machine at a safe boundary, including the peer core,
DMA, disk, Prism, Clover and pending events. Resuming continues the
normal scheduler, not a host wall-clock estimate.

| Operation | Required behavior |
|:---|:---|
| Continue | Run until breakpoint, watchpoint, fault or pause |
| Step-in core N | Advance normal scheduler until one selected-core instruction retires, or report a bounded stop |
| Tick | Advance one master tick for exact timing investigation |
| Step over | For CALL/CALLR, target return PC and stack depth; otherwise step-in |
| Step out | Track returns/interrupt nesting, stop at caller; report uncertainty if stack invalid |
| Run to cursor | Temporary verified address breakpoint |
| Reset | Existing machine reset, preserving explicitly configured debugger items only |
| Stop on fault | Report core, code, PC and machine state before losing context |

For blocked WAIT/SEND/RECV, a step cannot wait indefinitely. Return
a distinct blocked or limit stop with elapsed ticks and the wait reason.
An interrupt can preempt blocked instructions; use retirement and
interrupt-frame information to differentiate entry from retirement.
If the peer hits a breakpoint during selected-core step, stop the
whole machine and report the peer breakpoint, not a completed step.
Never fake a step by directly altering the PC or freezing other devices.

Breakpoints are host-side pre-fetch predicates; do not modify PRAM
or invent a software-breakpoint instruction. On resume from an
already-hit location, suppress that particular breakpoint for one
matching fetch, not across every core or subsequent visit. Stop
reasons include exact tick, core, address, relevant transaction ID,
and whether an instruction retired. Validate relative branches,
extension words, indirect calls and ROM interrupts.

## Watchpoints

Preserve the existing changed-byte watch semantics. Add unified,
typed read/write access watches over ranges with optional source
(CPU0, CPU1, DMA channel or device), old/new value, size, and
bus address. Distinguish actual committed writes from attempted or
stalled accesses. A CPU word write intersects either byte in its
address range. Device transfers must be attributed correctly. Use
transaction boundaries rather than a post-run diff for access watches.
Exclude debugger peeks and host UI inspection from guest access events.

Offer bounded conditional breakpoints with a small, side-effect-free
expression grammar: registers, constants, flags, comparisons and
safe memory snapshots, no arbitrary code execution. No MMIO reads
with side effects in expressions. Limit trace and predicate work.

# Inspection and user interface

## Proposed Mac debugger workspace

Start with a dockable Debug window (existing app style), not a new
editor. The example arrangement is schematic:

~~~text
+-----------------------------------------------------------+
| Run | Pause | Step | Over | Out | Core 0 / Core 1 | Tick    |
+----------------------------+------------------------------+
| Source / disassembly       | Core registers and flags     |
| PC   words    instruction  | R0 ... R15  PC  SP  IE ZNCV  |
| current line / breakpoint  | pending  mask  fault  state  |
+----------------------------+------------------------------+
| Memory: PRAM DRAM VRAM ARAM LUT ROM / I/O                 |
+----------------------------+------------------------------+
| Stack / symbols / pipes    | Devices / timed events       |
| stop reason + timeline     | DMA Prism Clover Disk Link  |
+----------------------------+------------------------------+
~~~

Highlight both cores' PCs and flags. Switch selected core without
changing execution. Show original source, labels and decoded words.
For unknown code display meaningful disassembly; for unknown
opcodes show raw bytes and invalid encoding. Expose word and byte
views with little-endian decoding. Keep a global bus address and
device-relative offset visible side by side. Preserve the emulator's
screen as a normal frame output.

## Device inspection requirements

| Area | Display or diagnose |
|:---|:---|
| Gemini-16 | Both cores, flags, PC/SP pairs, wait/fault state, instruction retirement, branch/call/interrupt trace |
| System | Pending and mask bits, boot/protection registers, timers, timeline counters |
| Pipes | FIFO contents/counts, blocked senders/receivers, peer reset |
| DMA | Four descriptor states, addresses, remaining bytes, endpoints, transfer status/error, IRQ |
| Prism | Front/back buffers, mode, stride, palette, scanline, command-list decode, LUT and sprite/tile descriptors, error |
| Clover | Four voice parameters, gates/envelopes, sample/score pointers, event state, effect RAM regions, sample counter |
| Disk | LBA, status, media generation, FIFO occupancy, pending transfers, readonly/dirty status |
| Input | Queued key events, held state, joystick/mouse deltas |
| FuryLink | Slot ID/revision, queue state, IRQ, active DMA, recognized profile |

Add format-aware preview tools only after pure inspection works:
VRAM framebuffer snapshots (RGB565/indexed4/indexed8), tiles and
sprites with palette, LUT table, ARAM waveform and score decode.
Never trigger guest device commands to produce a preview.
Display a bank range and mark overlaps (e.g. score versus echo).

## Non-destructive reads and deliberate edits

Use pure inspection methods to peek state. Do not execute guest
MMIO LD instructions to inspect KEY, DX, DY, any FIFO IN, sampler PEAK
or an auto-increment port. Those accesses consume data, clear state,
or move an index. Expose side effects and access permissions in
the UI. Inspecting registers must not change the hash.

Deliberate edits are separate, available only while paused, and
explicitly logged with tick, old/new value and target. Default to
read-only debugger state. Validate address, size, alignment and
permissions; reject unsafe ROM or locked PRAM writes. For device
register edits, either route a clearly labeled operation through
the documented emulator semantics or do not support it. A debugger
write forks deterministic history and must appear in replay metadata.

# Trace, snapshots and performance

Use existing snapshots as deterministic checkpoints. Expand coverage
only if audit exposes missing state. Preserve core pipeline/blocked
state, bus arbitration, pending event masks, FIFO ordering, timer
phase, DMA progress, scanout, audio effects, disk medium and input
stream cursor. Match ROM, disk identity and snapshot schema on
restore. Do not silently restore to a different image or commit changes
to the user's original disk. Snapshot files may contain guest RAM
and disk data; keep them local and validate before loading.

Implement opt-in bounded circular traces with virtual tick, actor,
operation, address and relevant result. CPU retirement trace should
include decoded instruction, PC before/after and changed registers.
Include device and bus events with filter and loss count. No unbounded
in-memory logs; avoid formatting when tracing is disabled.
A proposed reverse-step feature can restore a preceding checkpoint
and replay logged inputs until the target retirement, rather than
attempting to invert every device write. Defer this feature until
checkpoint and replay correctness are proven. Existing Mac control
recordings do not capture all disk swaps or live microphone input;
mark such sessions non-replayable until those events are modeled.

# CLI compatibility and proposed additions

The following are illustrative syntax to finalize against the actual
CLI parser. These are **not current working commands**.

| Proposed command | Purpose |
|:---|:---|
| symbols load build/app.fmdebug.json | Load and validate debug map |
| break add 0 start | Persistent Core 0 address/label breakpoint |
| break source main.asm:42 both | Resolve an executable line for both cores |
| break list / break del ID | Enumerate or remove breakpoints |
| step 0 / next 0 / out 0 | Selected-core run control |
| disasm 0x000000 20 | Decode 20 instructions, mark symbols |
| regs 1 | Inspect Core 1 |
| watch add write 0x100000 2 dma | Watch committed DMA writes to range |
| device prism / device clover | Pure structured inspection |
| trace start cpu0 | Start bounded trace |
| trace stop | Close trace |

Keep existing one-command-per-line JSON operation. A host adapter can
render either human-readable text or machine records without changing
the machine. Stop output should include a reason enum and selected
core/tick/PC; errors must be structured, with no unsolicited text on
machine-readable stdout. Prefer asynchronous pause in UI, with
execution owned by one scheduler thread and consistent snapshots
for UI readers. No data race between run and inspection.

# VS Code integration (after CLI and Mac)

A minimal Debug Adapter Protocol bridge can support ordinary launch
configurations, F5, source breakpoints, continue, pause, step-in,
step-over, step-out, register scopes, memory and disassembly. Map the
two cores to two DAP threads, but stop all threads together. A step of
one thread explicitly advances guest time and can stop on another
thread's breakpoint.

Launch with the checkout's ROM, generated F32 image and matching
sidecar. A pre-launch task invokes the same documented packer;
do not duplicate assembler implementation in the extension.
The adapter only binds locally or uses stdio. Restrict symbol/map
paths to expected project files, validate message lengths and JSON,
avoid interpreting guest output as host commands, and make
disconnect/pause behavior explicit. No default remote listener.

# Phased implementation plan

| Phase | Deliverables | Exit criteria |
|:---|:---|:---|
| 0 — Audit | Inventory existing FuryDbg and Debug menu, SDK/disassembler, snapshots, tests and scheduler hooks | Document implemented vs missing operations; baseline hashes and timing |
| 1 — Debug control | Shared stop reasons, pause, core-specific persistent breaks, step and bounded stop behavior | Native hello/worker programs stop at exact intended PCs with peer/device advancement |
| 2 — Symbols | Optional map from actual assembler and packer, validation, symbolized disassembly, source mapping | Build a plain-text program, map every executable instruction, reject stale map |
| 3 — Inspect | Read-only core/device/memory views and precise access watches | Inspection never mutates guest state; DMA/CPU access attribution correct |
| 4 — Desktop | Mac debugger panels, source navigation, memory/VRAM and device views | Complete Mac edit-build-debug cycle; full CLI feature parity for essential operations |
| 5 — Trace and replay | Bounded filtered trace, checkpoint tooling and tests | Same checkpoints/replay produce same hashes; disabled tracing meets baseline |
| 6 — IDE (optional) | DAP adapter and VS Code launch/task recipe | Two threads visible; source breakpoints and stepping verified end to end |

Do not start Phase 6 before reliable CLI controls and source metadata.
A practical first release is Phases 0–3 plus the essential Mac view.
Reverse execution and rich asset editors can wait.

# Verification matrix

Use deterministic small guest programs through the ordinary assembler,
disk packer and ROM loader. Add automated CTest coverage around the
shared backend, and integration tests against FuryDbg's actual protocol.

| Case | Assertion |
|:---|:---|
| All 56 opcodes | Decode matches canonical encoding and size; extension words do not become instructions |
| Core-specific breakpoint | Both cores can share a PC; only selected core matches |
| Stepping while peer active | Normal peer/DMA/video/audio timeline advances |
| WAIT, SEND, RECV | Limit/blocked and interrupt behavior; no debugger deadlock |
| CALL/CALLR/RET/IRET | Step-over respects return PC/depth, nested interrupts and recursion |
| Misaligned/invalid address | Clean error, no memory mutation |
| CPU and DMA writes | Watch intersects byte range; actor, old/new values accurate |
| Read inspection | KEY/FIFO/DX/PEAK/indexed ports unchanged; pre/post state hashes match |
| Prism list fault | Error visible, no destructive register read or extra tick |
| Clover playback | Inspect voice and score without changing sample hash |
| Disk swap / write | Generation and dirty state correct; original image protected |
| Source mapping | Labels, line intervals and sections match emitted binary |
| Stale map | Wrong program/ROM identity rejected |
| Save, restore, replay | Same tick, state, samples and frame hashes under equal inputs |
| Profiling | Timing identical with observer disabled; bounded logs and UI updates |
| Mac app | Interactive pause/step/resume, reset and mounted image lifecycle |

Test build and emulator runtime on macOS ARM64; reuse the existing
Raspberry Pi determinism tests where relevant. No requirement that
the Pi host deliver full IDE performance; the debugger must preserve
virtual hardware semantics on every supported runtime.

# Handoff to Codex

Begin with the current checkout and read the canonical ISA/register
contract, existing FuryDbg implementation, SDK packer, emulator
scheduler, Debug menu and related tests. Run the baseline suite before
edits. Report which capabilities already exist and their actual
commands. Implement the smallest missing phase, adding tests before
or alongside changes. Extend the shared backend and source map
sidecar; preserve existing CLI and disk formats. Never change
Gemini-16 opcodes, memory sizes, guest clock ratios, or PRAM
protection merely to facilitate debugging. Verify the ordinary
hello-world disk and the two-core example through the actual ROM.
Update user-facing SDK documentation with verified commands.

# Printable edition and references

~~~sh
pandoc FM-16_Assembly_Debugger_Implementation_Plan.md \
  --pdf-engine=xelatex --toc --number-sections \
  -o FM-16_Assembly_Debugger_Implementation_Plan.pdf
~~~

Source basis: FM-16_Programmers_Guide.md (current documented Mac
debugging and FuryDbg capabilities), FM-16_Software_and_SDK_Roadmap.md
(proposed debugger scope), Prism and Clover programmer guides
(peripheral inspection requirements), and the FM-16 hardware
specification (architecture, scheduler and deterministic testing).
