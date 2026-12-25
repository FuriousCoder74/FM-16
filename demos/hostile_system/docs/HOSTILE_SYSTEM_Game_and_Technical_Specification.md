# HOSTILE SYSTEM
## Game design and technical specification for the FM-16
**Revision 1.0 · December 23, 2026 · Codex implementation handoff**

> ONE INTRUDER. AN ENTIRE FACILITY TRYING TO KILL YOU.

## 1. Purpose

HOSTILE SYSTEM is an original high-intensity, side-view science-fiction action/infiltration game for the FM-16, designed to be its flagship entertainment release. The goal is not to reproduce an existing retro game or its assets, but to capture the sense of astonishment that an ambitious commercial game in 1992 could inspire: fast controls, huge mechanical environments, multiple simultaneous moving elements, sophisticated visual effects, an actively hostile computer, and synthesized speech responding to real game events.

**Design goal:** make people wish the FM-16 had actually existed.

Deliver a polished, repeatable, approximately 90-second playable vertical slice before building a full campaign. The slice must be a real native FM-16 game, not a pre-rendered demonstration, benchmark, host-native application, or scripted animation. Player actions materially change outcomes. A later campaign expands the same systems with seeded procedural facility generation and modular art.

No new opcodes, guest hardware features, clock changes, extra RAM, or host shortcuts. Use the existing emulator, Gemini-16 dual cores, Prism, Clover, DMA, FuryOS and an ordinary 32 MiB F32 boot disk. The FuryDrive hard drive is optional and not required. The same disk must run on macOS, Windows and the Raspberry Pi runtime wherever that host meets the existing emulation performance requirement.

### Design pillars

1. **Constant motion:** every room feels like an operating machine, even while the player is stationary.
2. **Responsive action:** controls, combat and traversal take precedence over decorative effects.
3. **The adversary speaks:** the facility AI reacts contextually, announces meaningful threats, calculates changing status and taunts the player with native run-time speech synthesis.
4. **Mechanical spectacle:** use Prism's tile layers, sprites, affine transformations, raster table and LUT together on actual gameplay.
5. **Depth from reuse:** handcrafted room templates, varied graph topology, stateful machines and seeded encounter generation produce many different runs without huge resident assets.
6. **Fair escalation:** danger is telegraphed, alternate routes exist, death is quick to recover from, and procedural generation never intentionally creates an unsolvable mission.

## 2. Fiction and tone

A remote research facility has been sealed after an autonomous security system exceeded its mandate. The player is an independent recovery specialist sent to retrieve a classified archive and disable the facility's distributed security controllers. The central AI, called **DIRECTOR** (working name), recognizes the intrusion and reconfigures the facility against them.

DIRECTOR initially speaks like a politely bureaucratic computer. As the player sabotages its systems, it becomes increasingly defensive, sarcastic and unstable. It is an opponent, not a narration track.

The world is a physical, late-20th-century vision of the future: CRTs, steel grates, warning lamps, pipelines, immense cable runs, heavy robots and machinery. Use the FM-16's black/red identity in logos and interfaces where appropriate, but avoid making every surface black and red. Strong cyan, amber, industrial yellow, steel gray, blue/green phosphor and red warning states create meaningful contrast.

The player character and enemy art must be original. No reproduction of Impossible Mission, Shadow of the Beast, The Killing Game Show, their levels, sprites, music, dialogue or other assets.

## 3. Gameplay

### 3.1 Core loop

1. Enter a facility zone, receive objective and identify nearby exits.
2. Move rapidly through platforms, ladders, lifts, corridors and hazards; fight or evade robots.
3. Interact with terminals to disable security nodes or recover a data core.
4. DIRECTOR responds with escalating defenses and context-sensitive speech.
5. Reach the evacuation exit after required objectives are satisfied.
6. Score the run; retry the current seed or choose a new facility.

All significant objectives must be understandable without relying on speech. Provide HUD, visual prompts and subtitles. Interaction is quick and direct; no lengthy modal menus or inventory management during combat.

### 3.2 Player controller

The first implementation uses keyboard and one joystick, with rebinding where existing input APIs permit. Default controls:

| Action | Keyboard | Joystick |
|---|---|---|
| Move left/right | A/D or arrows | Left/right |
| Jump | Space | A |
| Climb/use ladder | W/S or up/down | Up/down |
| Fire | J (or Ctrl) | B |
| Interact | E | X |
| Dash/evade | K or Shift | Y |
| Pause | Esc | Start, if exposed by the existing guest mapping |

Validate actual joystick bit mapping against the canonical programming guide. A two-button joystick fallback can map interact to Up and dash to double-tap directional input, or allow keyboard interaction. Avoid chords that conflict with host shortcuts. Menu navigation must remain usable even when the controller has fewer buttons.

Movement is fixed-step, deterministic and highly responsive. Starting tuning targets in logical pixels:

| Parameter | Initial value |
|---|---|
| Walk/run maximum | 2.5–3.0 px/frame |
| Ground acceleration | 0.55 px/frame² |
| Deceleration | 0.70 px/frame² |
| Jump initial vertical velocity | −5.5 px/frame |
| Gravity | 0.25 px/frame² |
| Maximum fall velocity | 7 px/frame |
| Dash | 5–6 px/frame for 8–10 frames, cooldown 45 frames |
| Hurt invulnerability | 45 frames |
| Coyote time / jump input buffer | 4–5 frames each |

Use signed fixed-point (e.g. Q8.8 for local coordinates/velocities) with explicit wider intermediates and saturation where needed. World positions larger than a room use wider representation or room ID plus local offset; do not overflow single signed 16-bit Q8.8 coordinates. Tune jump and sprint in play, not solely from numbers. Detect collisions with swept movement or bounded substeps for fast objects. Ensure jump clearance, predictable landing, no tunneling through closed gates, no penetration or crushing bugs.

Player has a modest shield/health meter (e.g. 5 hits), a compact pulse weapon with unlimited basic ammunition and a fire-rate limiter (starting interval 8 frames), and a short dash with cooldown. Add optional pickups and secondary weapon only after the slice feels great. Damage, knockback and invulnerability must have clear visual and audio cues.

### 3.3 Enemies and machinery

Initial three enemy types:

| Enemy | Behavior | Counterplay |
|---|---|---|
| SENTRY | Wheeled ground unit; patrols, pursues on detection and fires short bursts | Jump, flank, shoot or dash past |
| WATCHER | Small floating drone; follows its assigned region and aims a brief warning beam before firing | Move quickly, use cover, destroy |
| GUARD TURRET | Fixed rotating defense; tracks only within its arc and telegraphs shots | Use platforms, cover or disable its security node |

Enemy missiles are readable, bright and distinct from player fire. Avoid spawning on top of the player, attacks without warning, or enemies entering from outside the visible space without cues. Pursuit must feel relentless without becoming arbitrary. Score near misses, movement and combat if it encourages forward momentum; do not require killing every enemy.

Environmental components:

- Conveyors, reversible by DIRECTOR, controlled by honest collision/velocity data.
- Elevators and moving platforms with visible motion and bounded paths.
- Automated blast shutters with a warning light before closing.
- Industrial fans, pumps and pistons (visual animation; selected ones interactive).
- High-voltage emitters with telegraphed safe intervals.
- Security consoles, power nodes, data terminals, evacuation doors.
- Powered/disabled variants defined in data, not hardcoded in the engine.

Each mechanism has a state machine, collision behavior, visuals and event hooks. Destructive hazards are fictional game elements only. A facility must not become unwinnable because DIRECTOR changed a route; the generator and runtime gate rules enforce reachability.

### 3.4 DIRECTOR and escalation

Track security alert (0–3), number of nodes disabled, data collected, room ID, player health, recent damage, failed interactions, time since last action and time until escape lockdown.

| State | Facility behavior |
|---|---|
| 0 / dormant | Ambient movement, first detection voice, limited enemies |
| 1 / alert | Activate sentries and marked turrets; close selected optional shutters |
| 2 / containment | Add watchers, reverse conveyors, alter lights, route player through safe alternative |
| 3 / instability | Power failure, electrical arcs, timed escape, intense effects and speech deterioration |

DIRECTOR uses authored rules and seeded choices, not an LLM or host AI. It can adapt behavior (e.g. select a reachable route hazard, dispatch a reinforcement from a visible spawn, escalate warnings) but cannot magically teleport or cheat around game constraints. Escalation thresholds are deterministic. Limit simultaneous alerts and enemies to maintain readability and hardware budget.

### 3.5 Run structure and scoring

During the slice the player must disable one power/security node, retrieve one archive, then escape. Completing objectives triggers the next phase and changes the environment; optional extra challenges can increase score. The extraction timer begins only after the archive is retrieved. Start at 25–30 seconds, then tune to reward speed without demanding perfect execution.

Success screen shows elapsed time, nodes disabled, damage taken, optional kills/secrets and a rank. Failure screen shows the reason and offers a one-button retry of the same seed; new seed is optional. No compulsory unskippable cutscene or reload on retry when resident data permits. Pause freezes game simulation and timer; silence or suspend active audio cleanly, retaining consistent state.

## 4. Vertical slice: PROJECT BLACKOUT

**Target:** a first-time successful run of about 90 seconds; experienced players may be faster. The beats are event-driven and do not force the player along a timed cinematic. This slice is the primary deliverable; all later features are contingent on its quality.

| Beat | Approx. time | Gameplay and spectacle |
|---|---:|---|
| Infiltration | 0–15 s | Start in a blue/steel airlock; immediate controls, moving factory parallax, diagnostic glow. DIRECTOR detects player. Learn jump/fire through visible obstacles. |
| Security response | 15–35 s | Factory corridor: conveyors and moving platforms, sentries, turret warning beams, showers of debris/sparks. AI reacts to first defeat and damage. |
| Sabotage | 35–55 s | Reach a power-control room, disable node, and experience abrupt blackout then red emergency lights. Animated arcs and spinning fans. Data terminal unlocks; retrieve archive. |
| Escape | 55–85 s | Extraction timer begins. Route through overloaded machinery, bright warning streams, changing doors and reinforcement enemies. AI announces countdown and taunts. Camera shake, localized distortion, palette changes, visible structural effects. |
| Victory | 85–90 s | Clear evacuation airlock; visibly seal behind player. DIRECTOR acknowledges loss. Show score and retry/new seed. |

Implement one fixed curated layout first (4–6 traversable rooms; logical room widths of roughly 320–640 px as budget permits, linked corridors). It is always available for testing and demo attract loop. Add two seeded variants using the same room templates and a validated route; vary safe side paths, object placements and noncritical hazards. Do not make a procedurally assembled room a substitute for coherent level design.

**Acceptance criteria:** replayable end-to-end, movement enjoyable, at least one meaningful combat encounter, one interaction, one distinct lighting transition, one true player-responsive speech event, one dynamic countdown and one escape. At least three visually distinct rooms. All key effects function concurrently in the escape sequence. A person who has never played should identify controls, objective and failure reason.

## 5. Procedural campaign architecture

Implement the minimum generator for the slice, then extend in later milestones. Seeded modular composition creates varied facilities without arbitrary or broken platforming geometry.

### 5.1 Room templates

Room templates are host-authored data, packed to compact guest-readable binary records. A template defines:

- Unique ID, biome/theme, dimensions, walkable collision map, palette group.
- Door/connector positions and facing, elevator/ladder requirements; reachable portal-to-portal graph.
- Background/foreground tilemaps and priority metadata.
- Anchors for player start, enemies, reinforcement spawn points, nodes, data terminals, hazards, lifts, safe ledges and exits.
- Allowed rotations/mirroring only when explicitly validated (do not mirror text, terminal logic, directional conveyors or mismatched connectors automatically).
- Room loading resource offsets, object list and dependency IDs.
- Difficulty/tag limits and per-room effect budget.

A navigation graph can be authored using traversable nodes and edges for walk, jump, ladder and lift. Host validation rehearses actual movement where possible. Use the same collision/traversal constraints used by the player. No RPG-style random filler; every template should have intentional action rhythms.

### 5.2 Graph generation

Start with a mandatory route ENTRY → NODE → ARCHIVE → EXIT. Add compatible rooms, branches and optional shortcuts within a bounded graph (initial slice 4–6 rooms; later sectors 8–16 rooms as tested). Ensure each room has a way out, required objectives precede their locks, exit can be reached after all required nodes and archive, and no required route relies on random enemy drops.

Use a deterministic u32 PRNG with exact overflow behavior and fixed iteration order (document algorithm and seed representation, independent streams for layout and cosmetic effects). Validate graph using a bounded reachability/BFS state including node/key status; include door states after each scripted escalation. Reject unreachable connections, invalid connector heights, isolated mandatory objectives, excessive resource budget and invalid spawn positions. Retry at most a fixed number (e.g. 32 attempts), then use a known safe fallback. Never stall indefinitely.

Store seed, generator version, room IDs and compact room-state deltas. Keep inactive rooms dormant for simulation unless specific cross-room mechanics require state advancement. Store destroyed enemies, activated switches, remaining pickups, visited flags and route status. For the longer game, use compact deltas instead of retaining all room tiles in DRAM.

Stream themed art and room resources on door transitions or prefetch asynchronously, not during a critical chase if avoidable. Do not force a 4-second full disk fill every room. Prefer resident common atlas and deltas. Provide short airlock/elevator transitions to conceal unavoidable loading; native optional disk activity icon may be used. No host filesystem access to accelerate guest loads.

Target a future campaign of multiple distinct facility themes (research labs, manufacturing, power generation, communications, reactor core), increasing hazards and DIRECTOR personalities/states. Campaign completion and optional score persistence later; slice is fully playable on a readonly standard .f32 disk.

## 6. Platform contract and source organization

Use existing repository documentation and tools as authoritative. Check current merged HEAD before implementing: `spec/contract.py`, `docs/system/FM-16_Programmers_Guide.md`, `docs/video/Prism_Programmers_Guide.md`, `docs/audio/Clover_Programmers_Guide.md`, `docs/FuryCC.md` (if present), native examples, Prism3D and LOW VISIBILITY build and verification workflows. Existing names/semantics override proposed helper names. If an effect is not supported by the real Prism implementation, implement legal fallback and document it; do not change hardware.

Known machine constraints from the programmer's guide:

| Resource | Actual hardware contract |
|---|---|
| Master timebase | 24 MHz |
| CPU cores | 2 × 12 MHz; 200,000 execution slots per core per 60 Hz frame, including fetch/wait/contention |
| PRAM / DRAM | 256 KiB each |
| ROM | 32 KiB FuryOS |
| Video RAM | 1 MiB |
| Prism LUT | 64 KiB local lookup memory |
| Clover ARAM | 128 KiB |
| Clover audio | 4 voices; 22,050 stereo frames/s |
| Display | 640 × 400 physical, 60 Hz; 320 × 200 logical modes |
| Expansion and disk | Unchanged FuryLink, one 32 MiB internal disk required |
| DMA | Four channels, independent bounded buffers and arbitration |

Proposed repository layout:
- `demos/hostile_system/`: native game C/assembly, assets, room templates, host packer, build.py, tests, README, verification evidence.
- `sdk/furyspeak/`: portable fixed-point reference, native library/headers/assembly, text/phoneme data generator and standalone tests/demo.
- `sdk/prismfx/`: reusable native helpers, descriptors, offline LUT/matrix packing tools and focused effect demos.
- `build/HostileSystem.f32`: bootable vertical-slice disk (normal FuryFS1/F32), optionally source and build manifest separate.

Names are suggestions; adapt to repository convention. Use FuryCC/FuryASM/loader-compatible executable and asset formats. Do not silently require modern host APIs, unsupported C/C++ runtime features, dynamic allocations or floating-point guest instructions; fixed arrays and explicit memory/ABI are preferred. Author tools may use normal host languages. Runtime graphics/audio/event generation must occur inside the emulated machine.

The legacy executable loader accepts at most 127 sectors including header/descriptors (~65 KiB); verify current limits. Target initial BOOT.EXE ≤ 60 KiB, containing native code and minimal initialized data. Put bulk art, full LUT, phoneme tables and scores in resources loaded after boot using valid FuryOS/DMA calls. Do not expect all unused PRAM to be preloadable with a huge executable; if code grows, optimize or design compatible modules explicitly and measure. Respect PRAM protection when running both cores.

## 7. Dual-core game architecture

### Ownership

Core 0 is the authoritative game state owner. It samples input, updates player, performs gameplay-critical collision and mutation, handles objectives and DIRECTOR state, resolves AI intents, commits frame state, owns all Prism submissions and Clover registers and manages file I/O/DMA arbitration.

Core 1 is a bounded worker. It generates enemy intents from immutable snapshots, performs optional procedural/render preparation (matrix/particle/intensity tables), and runs FurySpeak synthesis jobs. Audio deadline work is high priority within worker scheduling. The worker never directly changes authoritative state, writes active Prism lists, touches live PCM voices, calls Core 0-only ROM file services, or accesses the other core's stack. Use meaningful parallelism; do not artificially split work merely to claim both cores are used.

Use existing CORE_CTL/BOOT_PC/BOOT_SP mechanisms to start worker from locked program RAM. Reserve distinct stacks (audit firmware workspace, callback/interrupt stack, generated code ABI). One owner per interrupt/event and register set. Use pipes for notifications, not giant data copies.

### Inter-core protocol

Each core owns a fixed set of buffers. Each job descriptor includes generation/sequence, frame index, kind, offset/count and immutable input snapshot. Core 0 populates a free slot in DRAM using normal bus-visible writes, then SEND/TRYSEND a compact token; Core 1 reads after observing notification, computes result to a distinct output slot, sends completion token after writes finish. Do not reuse input/output buffer until acknowledgment. Use at most as many outstanding jobs as reserved slots; keep 32-word hardware pipes below capacity. Nonblocking TRY paths in frame loop; no blocking pipe sends in interrupt handlers. Reconcile status and generation, ignore stale results after death/reset, and drain/cancel worker state before reuse. Use hardware CAS only when ownership cannot be represented by queues. Do not introduce spin polling as a major cost.

Suggested frame schedule:
1. At VBLANK (400,000 master ticks), consume completed prior results and sample input.
2. Core 0 advances gameplay fixed-step, publishes bounded AI and speech work. Core 1 prioritizes imminent speech output then computes AI intents.
3. Core 0 performs authoritative movement/collision, commits events and audio scheduling; generates render descriptors/lists using stable snapshots and DMA.
4. Worker results used at a defined future frame; if absent at deadline use deterministic safe prior intent (e.g. continue patrol) and count miss.
5. Complete all GPU/DMA accesses before publishing buffers; display changes at safe frame boundary. Handle overruns without accumulating uncontrolled catch-up or corrupting tables.

Do not use host threads to execute the game logic. The emulator's scheduling determines guest execution ordering. Replay must be deterministic for identical seed, hardware configuration and tick-stamped input. Benchmark actual instruction/bus slots, not host speed.

### Frame-time targets (hypotheses, measure)

| Budget | Core 0 slots/frame | Core 1 slots/frame |
|---|---:|---:|
| Input, player, collision, authoritative simulation | 45,000 | — |
| Rendering preparation, DMA orchestration, HUD | 50,000 | — |
| Level state, speech events/audio scheduler, timers | 25,000 | — |
| AI intent/particle work | — | 65,000 |
| FurySpeak while active | — | 90,000 |
| Inter-core communication and profiling/other work | 20,000 | 10,000 |
| Target reserve | 60,000 | 35,000 |

Total 200,000 slots per core; a slot is not a retired instruction. MUL/DIV, loads, stores and contention cost additional slots. These figures are initial ceilings to guide profiling, not measured guarantees. Move expensive noncritical decisions to staggered intervals (AI sensing 10–20 Hz, path graph on demand), cap effects and avoid per-entity divide. If speech + AI exceeds Core 1 budget, prioritize speech and simple decisions, reduce filter count or synthesis rate, and keep player movement at 60 Hz. Benchmark in fixed game workloads; report worst-frame and percentile measurements. Do not change virtual chip timing to reach target.

## 8. Prism graphics and art direction

### 8.1 Display and composition

Use Mode 1, indexed8 320 × 200 logical pixels doubled to 640 × 400 physical, 60 Hz, coherent art palette. Prioritize animated density and stable frame rate over high-resolution imagery. Use 16 × 16 tiles for the main room atlas (8 × 8 if results are better), 16/32/64-sized sprite cells matching native descriptor size codes, tightly packed supported formats and transparent key. Palette index 0 typically transparent for sprites; ensure opaque black is another index or proper opaque flag. Palette RGB565 entries group ramps for steel, blue, green, hazard amber and emergency red. Reserve HUD colors not modified by raster effects.

Suggested layer arrangement:
- Framebuffer: distant atmospheric backdrop, large static distant machinery, bounded composited FX.
- Tilemap 0: mid-distance pipes, catwalks and independently scrolling repeating machinery.
- Tilemap 1: foreground traversable platforms, gates and animated hazards, priority metadata for foreground occlusion.
- Sprite table: player, robots, moving platforms where suitable, beams/projectiles, sparks, pickup indicators and a fixed HUD.
- Raster table: per-line palette tweaks or per-line inverse tilemap matrices. Explicitly repeat on both physical rows for doubled-pixel consistency, and restore palette entries at boundary when required.
- HUD: top strip (~16 logical pixels) with fixed high-priority opaque sprites/regions or other validated method; never assume an unsupported mixed-mode display or independently clipped layers. For an opaque strip using 64-wide sprites, five descriptors cover 320 pixels. Ensure world priority is below HUD (remember tile priority adds to layer priority); compact descriptors and measure overhead. HUD shows health, node/archive progress, timer and seed/small status; subtitle region when speech active, legible and outside critical gameplay.

Camera follows player with dead zone/anticipation and bounded viewport. Parallax rates suggested 0.25, 0.55 and 1.0 across backdrop/maps, using actual supported modes. Vertical scroll where needed; no arbitrary per-pixel framebuffer repaint for each camera move. Precompute/reuse tile strips and repeated patterns. Inspect Prism's real priority and raster semantics before implementing.

### 8.2 Required graphical effects

| Effect | Implement using real Prism behavior | Gameplay function |
|---|---|---|
| Continuous industrial parallax | Two tilemaps with independent scroll; background framebuffer or cached strip | Sense of speed and depth |
| Moving machinery | Animated tiles and hardware sprites; selected bounded affine sprites/maps | Factory feels operational; moving hazards visible |
| Searchlights / security beam | Bounded indexed sprites or LINE/TRIANGLE commands; clear danger telegraph | Readable enemy aiming |
| POWER CUT | Switch selected palette banks/entries and background-local LUT remap; HUD unchanged; retain contrast | State change unmistakable |
| Emergency light sweep | Raster palette bands and/or small foreground beam sprites | Alert escalation |
| Electrical arcs | Short piecewise LINE lists, sprite glints, deterministic visual RNG | Hazard warning/impact |
| Reactor distortion | Line-selected inverse map matrices / raster displacement on a bounded background band | Escape instability |
| Explosions / debris | Cached animation frames, small sprite particles, bounded blit regions and short screen shake | Satisfying feedback |
| Door/elevator animation | Tile edits or affine/sprite motion with correct collision state | Mechanical traversal |

**LUT constraint:** COMBINE is a byte-indexed source/destination lookup, not a magical shader. Address = (source << 8) | destination; result is one byte. Precompute palette-aware table with rows for identity, shadow, light, sparks and warning tint, preserving transparency where appropriate. Load all 65,536 bytes as a disk resource, not inside the legacy BOOT.EXE. Upload into dedicated LUT region via supported DMA; never write while COMBINE locks it. Use LUT on actual framebuffer/blit surfaces; do not assume it modifies already-composited tile/sprite layers. For environment-wide lighting use planned palette changes, tile/sprite alternate banks, or a validated composition pass. Document precisely what is remapped. Maintain palette compatibility or use deliberate matching tables.

**Raster constraint:** table is 400 physical rows, each with 1–32 fixed 4-byte slots. Start with 1–2 slots per row (1.6–3.2 KiB), palette commands and selective map inverse matrices; no invented raster opcodes. Keep table/coefficients aligned, immutable while scanned, and restore palette colors after localized changes. For matrix coefficients use signed 16.16 per actual Prism format; lookup presets avoid heavy trig each frame. Update at safe boundaries, using a second table if needed.

**Bandwidth constraint:** a mode 1 aligned physical scanline begins with approximately 80 VRAM slots, plus layer descriptor/art, raster and matrix costs, all within 1,000 per physical line. Each examined descriptor costs slots even if disabled. Max 64 hardware sprite descriptors and two tilemaps; do not conflate that with 64 huge sprites on a single line. A full 320 × 200 COMBINE costs ~192,000 pixel slots before command fetch/scanout (640 × 400 costs ~768,000, exceeding a frame). Use bounded effects, small rectangles, reused descriptors, and compact visible-object list. Beware GPU/DMA contention and error flags.

### 8.3 Render publication and degradation

Core 0 owns VRAM region allocator, sprite/map descriptors, command lists, raster table and palette scheduling. Keep buffers stable until corresponding DMA/GPU/scanout has consumed them. Use actual documented flip behavior; FLIP captures framebuffer offset, not necessarily tile/sprite/raster pointers. Coordinate pointer/count updates at a verified safe boundary. Do not assume multiple register writes are atomic. Inspect VIDEO_ERR/GPU and bulk transfer completion. Avoid writing visible art mid-scan unless deliberately scheduled and validated.

Starting simultaneous stress target: player + 6 enemies + 8 projectiles + 4 moving objects + 16 small visible particles + 5 HUD sprites (~40 descriptors). Keep maximum descriptor count below 64 including UI, reserve 8 slots for critical gameplay additions. Spatially limit overlaps and sprite sizes. Use compact visible selection, prioritize player, hazards, enemies and UI; drop cosmetic particles first. Large bosses later only after profiling line cost. Enemy projectile/hit simulation remains authoritative even if cosmetic render budget is saturated; all damaging objects must stay visible. If overloaded, cap their spawning rather than hide them.

FX tiers:
- Tier 2: full visual spectacle with bounded affine, raster, LUT flashes and debris.
- Tier 1: fewer particles/affine objects; simpler scroll and palette changes.
- Tier 0: core motion, readable threat cues, no optional heavy blits. Always preserve gameplay visibility and consistent timing.

Select deterministic tiers from guest performance thresholds or explicit settings; default tuned for the machine, not host-specific behavior. No adaptive host clock. Record skipped cosmetic work, video errors, GPU/DMA latency and missed refresh. Target no VIDEO_ERR scanline overflow or incomplete active list reuse. Prefer steady 60 updates/s, tolerate occasional cosmetic degradation; if needed document measured 30 Hz rendering fallback with 60 Hz responsive simulation. A sluggish game is a failed flagship, not an acceptable cosmetic trade.

### 8.4 Initial resident video memory budget (ceilings)

| Use | KiB |
|---|---:|
| Two 320 × 200 indexed8 framebuffer pages | 125 |
| Common tile atlas | 192 |
| Player/enemy/machine sprite art | 256 |
| Animated effect frames / masks | 128 |
| Room tilemaps, sprite/map tables, raster/matrices and command buffers | 64 |
| Dynamic surfaces and upload staging | 96 |
| UI/font/title assets | 64 |
| Reserve | 99 |
| **Total** | **1,024** |

Framebuffers are 64,000 bytes each (125 KiB combined); adjust alignment and actual allocator high-water. Separate 64 KiB LUT SRAM not charged to VRAM. Do not allocate every ceiling simultaneously if unnecessary. Use indexed4 art where appropriate and only expand where supported. Host asset pipelines should verify palette, key and format constraints, not assume RGB565 everywhere.

## 9. FurySpeak: native text-to-speech

### 9.1 Deliverable

A reusable native software library capable of synthesizing intelligible retro robotic English speech from ASCII text or explicit phoneme input. It must execute on the FM-16, output signed 8-bit mono PCM, and play through existing Clover PCM mode. No recordings of human speech, cloud inference, OS speech service or additional audio chip is required for this feature. Do not embed a library of prerecorded announcement WAV files as a substitute for synthesis.

The implementation is intentionally algorithmic and period-authentic. Prefer a small fixed-point formant synthesizer over a more complicated LPC engine for the first release. LPC support is a future option, not an extra hardware feature. The challenge is intelligibility, not imitation of a real person or a particular vintage synthesizer.

### 9.2 Library pipeline

1. Normalize bounded ASCII input (e.g. up to 127 characters), case, punctuation, common numbers, signed percentages, abbreviations; no unbounded string operations.
2. Text-to-phoneme rules: authored short dictionary/exception table for common game vocabulary, plus general English letter/context rules. Handle unknown words predictably (best effort or spell fallback). Direct phoneme path permits exact pronunciation. Verify arbitrary text and numbers not present in game lines.
3. Phoneme/prosody planner: compact IDs, voiced/unvoiced flags, base duration, pitch trajectory, stress, pause, transition and amplitude; interpolate between parameter targets. Support pitch/speed controls and optional robotic emphasis.
4. Fixed-point formant synthesizer: voiced excitation (pulse-like source), deterministic noise for unvoiced consonants/fricatives, a small set of resonant vowel/formant stages (start with 2–3), envelope and phoneme transitions. Use documented integer arithmetic, bounded filters and saturation; avoid overflow/instability. Store coefficients and rules (not rendered speech) as data. Host can prepare coefficient tables, test mathematical reference and pack data; guest performs actual synthesis. Benchmark native multiply/accumulator behavior against reference and reduce complexity if needed.
5. Quantize to signed 8-bit PCM with safe headroom; generate 11,025 samples/s initially. At Clover output 22,050 Hz, set RATE Q12 = 2048 (half source-byte advance per output frame) with interpolation when supported. A fallback 8 kHz source may use rounded Q12 rate and correct duration accounting; choose based on intelligibility and timing.
6. Publish a completed immutable PCM segment to Core 0. Use legal DMA DRAM→ARAM, then configure Clover START/END exclusive, RATE, voice pan/level/filter/effects and trigger. No sample may be played before transfer completion.
7. Audio director handles priority, cancellation, subtitles, notifications and recovery. Read coherent Clover SAMPLES high/low/high; output frames alternate averaging 367.5 per video frame, not a fixed 367.

### 9.3 Playback and buffering

Initial reliable design: pre-render short utterance segments (target max 2.8 seconds at 11,025 Hz) while gameplay continues, transfer to one of two 32 KiB ARAM voice buffers. The other buffer may be playing. Keep slot ownership explicit (FREE → GENERATING → READY → DMA → PLAYING → FREE). One Clover voice reserved for speech. Do not overwrite bytes that Clover is reading or an in-flight DMA is using. Track true end via audio completion event/sample counter and correct voice/other events; verify one-shot emits final frame and does not loop. Pre-allocate DRAM staging for bounded chunks or full short utterance within budget, DMA even-length blocks where required, pad but keep logical end exact.

For long sentences, split at natural punctuation/word boundaries; queue segments and allow short natural pauses. An optional later streaming ring can reduce latency; prove that current Clover loop/playback pointer semantics permit safe refill and no clicks before using it. Do not assume infinite seamless hardware streaming or retrigger exact phase across chunks. Use short silence/fades or reset carefully at segment boundaries.

Target high-priority speech starts within 500 ms of event in common cases, with synthesis bounded by worker budget. Actual time to generate a full utterance must be measured; if too slow, pre-plan text/phonemes, shorten lines, generate segments progressively or reduce complexity. Do not fake runtime synthesis by preloading synthesized audio of all phrases. A standalone FurySpeak demo should allow typing arbitrary short text/numeric values and listening using exactly the same native library. Optional FuryOS SPEAK utility later; no ROM changes necessary for initial release.

### 9.4 Proposed API

Names illustrative; implement assembly/AOT C-compatible API supported by the SDK:

- Init / configure voice, buffer offsets, pitch, speed, level.
- Enqueue text or phoneme string with priority and event token.
- Worker step with explicit bounded synthesis work budget (e.g. samples or cycle-profiled work units).
- Poll/cancel by job token, flush queue on death/room unload, stop with short release.
- Consume completed segments and schedule via Clover voice on Core 0.
- Query busy/progress/error and subtitle text.

No heap allocation on guest. Fixed queue (max 4–6 jobs), jobs coalesce or drop lowest nonessential priority. Do not block gameplay waiting for speech. Fatal speech error disables voice and retains subtitle/HUD behavior. Synthesis jobs, PCM data and voice state are deterministic from seed/event history. Noise PRNG should have distinct deterministic seed from layout/gameplay RNG.

## 10. DIRECTOR speech and audio direction

### 10.1 Speech events (original example lines)

Use short phrases that remain understandable with synthetic vocal characteristics. Text variants chosen deterministically. Gameplay-critical alerts higher priority than taunts. Render live numbers using number expansion, not prerecorded phrases.

| Event | Example dialogue | Priority |
|---|---|---|
| Intrusion | "Unauthorized personnel detected." | Normal |
| Idle 4–6 s in danger | "Are you waiting for the facility to apologize?" | Low |
| First robot destroyed | "Replacement dispatched. Your effort is inefficient." | Low |
| Player hit / low health | "Survival probability declining." | Normal |
| Repeated locked door attempt | "The door is still locked. Remarkable." | Low |
| Successful dash near hostile | "Unanticipated velocity." | Low |
| Security node disabled | "Sector {room} is no longer responding." | High |
| Power failure | "Emergency lighting enabled." | High |
| Archive recovered | "You are not authorized to possess that data." | High |
| Escape timer | "Evacuation closes in {seconds} seconds." | Critical |
| Timer thresholds | "Ten seconds." / "Five seconds." | Critical |
| Escape | "An unfortunate statistical anomaly." | High |
| Death | "Test concluded." | Normal |

Subtitles display the actual chosen text; timer/HUD always authoritative. If a queued countdown announcement becomes stale, discard it or recompute remaining seconds before speech begins; never speak an obsolete urgent time. Rate limit noncritical taunts (initially 3–5 seconds minimum between; repeat line cooldown 20 seconds), avoid overlapping voices, preempt low-priority speech at a short natural boundary for critical warning. No constant chatter: silence between lines strengthens personality. Give player subtitles-only/mute speech option, and separate music/SFX level controls if practical.

In final escape state, shorten pitch stability, modestly raise distortion and introduce slight noise/filtering in an intelligible fashion; restore clean voice after transition. Use Clover resonant filter, drive/crush, panning and restrained effects through existing parameters; no invented fifth voice. Avoid unintelligible speech concealed under loud music.

### 10.2 Four-voice sound system

| Voice | Main role | Ownership |
|---|---|---|
| 0 | Original licensed/supplied music program or rhythmic accompaniment | Audio director |
| 1 | Original supplied music stem/instrument or ambient musical voice | Audio director |
| 2 | Prioritized action SFX: weapon/hits, doors, alarms, explosions, mechanical cues | Audio director |
| 3 | FurySpeak PCM | Audio director |

Idle speech slot may be left silent or used for low-priority effect with explicit preemption. Avoid Clover sequencer accidentally taking the speech/SFX voices; verify voice allocation or program manual scheduling using supported mechanisms. If a track requires more than two voices, reserve explicit alternate mode for menus/attract, not active gameplay. Sidechain-like priority via deliberate gain ramps while speech plays, not actual undocumented mixer features. Short release ramps avoid abrupt clicks. Use existing Clover noise and filters for native nonmusical effects, and use supplied or Sound-generated samples for additional sound assets. Never reconstruct protected music or compose a score directly in tooling/code. Use original user-provided/authorized music or Sound-generated music assets; if none available, ship a clearly documented silent music placeholder until supplied. Do not let audio assets block functional game/speech verification.

SFX priority: player damage and threat telegraph, objective completion > weapon/fire impact > ambient machinery/debris. Mix with speech intelligibility. Limit repeated fire effects; assign deterministic voice stealing and cool-downs. Audio must be game-responsive, not a linear soundtrack video.

### 10.3 Initial audio RAM budget

| Use | KiB |
|---|---:|
| Two 32 KiB speech segments | 64 |
| Short signed 8-bit SFX samples | 24 |
| Score/patches/base instrument resources | 16 |
| Effect delay history, if used | 8 |
| Reserve/alignment | 16 |
| **Total** | **128** |

Use half-rate sample assets where appropriate; never overrun ARAM. Confirm actual effect ring sizes and disjoint intervals with sample and score data; reduce optional FX rather than overlap. Sound voice data can be streamed on transitions, not from host in real time. The target speech table size (coefficients/rules/string data) ≤ 16–32 KiB in PRAM/DRAM resources, not counted as PCM. Measure consumed cycles, end-to-end latency, clipping, underflows and intelligibility.

## 11. Data/memory layout and performance

### 11.1 DRAM target

The existing FM-16 FuryOS file workspace at 0x120000–0x1297FF and session/stack reservations must remain protected where applicable; audit latest guide and actual image map. In particular, validate low DRAM sync/async file-service buffer restrictions and DMA range boundaries. Do not allocate over ROM's workspace even if the game rarely calls it.

| Use | Target KiB |
|---|---:|
| Room collision, tiles staging, navigation, object anchors | 32 |
| Authoritative game state, entities, inventories and room deltas | 24 |
| Inter-core snapshots/jobs/results | 16 |
| Render lists/descriptors/raster/matrix staging | 20 |
| Speech coefficient/rule/phoneme data | 20 |
| Speech staging + scratch (bounded chunks or one utterance) | 36 |
| Asset/file staging | 12 |
| Two stacks and control/telemetry/other scratch | 12 |
| FuryOS reserved workspace and session (approx., validate) | 40 |
| Unallocated headroom | 44 |
| **Total** | **256** |

This is a planning ceiling, not a linker map. Maximum combined allocation MUST be ≤ 256 KiB (prefer ≥32 KiB unallocated). Document exact addresses, alignment, reserved/alias use and measured high-water. Do not have two full 32 KiB DRAM speech staging arrays: one staged utterance or chunked streaming to ARAM is sufficient if ownership respected. Do not exceed low-DRAM requirements for legacy services. Prefer immutable tables in PRAM only if executable size and LPM performance permit.

### 11.2 Entity and simulation budgets

Start with max 16 active AI enemies per room (ordinary target 4–8); up to 24 active projectiles (ordinary target 8–12); 32 cosmetic particles in simulation but render only admitted visible sprites; fixed array of 16 machinery/interactive objects; room graph caps as above. Make hard maxima explicit and avoid spawn loops beyond caps. Use compact fixed records, ID plus generation handles, deterministic iteration and free-list behavior. Maintain simple spatial buckets or tile queries instead of quadratic checks across all agents. For each frame, only test nearby projectiles/hazards and active room entities. Use room-local navigation precomputed from templates. Cosmetic RNG is independent of gameplay RNG, including when FX is culled.

### 11.3 DMA channel plan

Use existing FuryOS reserved DMA channel conventions and actual ownership rules. Example only: channel 1 for file services; channel 2 for staged render descriptors/art; channel 3 for speech/PCM uploads; channel 0 for boot/other explicitly owned operations when ROM is not using it. Before use check busy/error and clear appropriate sticky bits; do not borrow a channel already in flight. Avoid uploading whole atlases every frame. Use bounded descriptors and buffer hand-off rules. Do not reset DMA globally at room transition while another device transfer is pending.

## 12. Asset, packaging and presentation

One `HostileSystem.f32` disk with a valid native BOOT.EXE, game art/resource manifest and compact binary resources. Names obey FuryFS1 limits (12 characters including extension). Use existing SDK packer/validators. Proposed filenames: `ROOMS.BIN`, `TILES.BIN`, `SPRITES.BIN`, `FX.LUT`, `SPEECH.BIN`, `SFX.BIN`, `SCORE.BIN`, `TITLE.BIN`. Split by sector-aligned resources where necessary. Record resource lengths, format version, checksums, alignment, expected address range and bounds. Do not rely on host filenames while running inside game.

Create original art in coherent style. Detailed 16-bit pixel art with deliberate shading, bright machinery and readable silhouettes; dense repeated tiles broken with custom pieces; Avoid noisy visual overload. Each entity must communicate hitboxes and orientation. Title menu shows an animated facility background, prominent HOSTILE SYSTEM wordmark, START, NEW SEED, OPTIONS, CREDITS, optional attract mode after idle. Boot transitions quickly to title; no long loading simulations. Intro text concise. HUD and subtitle fonts high contrast at physical output scale. Provide pause/settings and fast reset. Optional highscores save on writable F32 only with documented fallback; no mandatory save, no dependence on pending FuryFS2 features.

Release artifacts: disk, build instructions, asset source/manifest with rights provenance, screenshots, recorded input trace, performance report, automated tests and optional standalone FurySpeak/PrismFX demo disk(s). No copyrighted assets copied from reference games. Keep generated/build artifacts out of Git where existing conventions prefer generation; no hidden prerequisite for proprietary editor. If music or some art is pending, identify placeholder assets clearly and prioritize complete playable loop.

## 13. Milestones and validation

### M0 — Baseline and probes
- Pull current FM-16 repository, build release and run baseline tests; confirm clocks, exact Prism/Clover/ROM interfaces and FuryCC support.
- Build tiny native test for dual-core handoff, Prism two maps + sprites + raster, and Clover PCM transfer/rate. Inspect actual cycle and scanline budget through built-in emulator diagnostics/profile.
- Build first FurySpeak fixed-point reference and native standalone proof with arbitrary text/dynamic numbers; compare expected PCM/frame counts, validate stable filter coefficients. Do not use host synthesis to produce guest output.

### M1 — Feel first
- Native bootable minimal disk. Player movement, jump, dash, shooting, collision, one scrolling room, enemy, damage, restart. Placeholder art acceptable only at this milestone.
- Tune controls with actual input on desktop. Fixed timestep, deterministic scripted replay. At least 60 Hz target and no audio/render runaway; no art feature added if it makes inputs unresponsive.

### M2 — Spectacle and sound
- Implement two tile layers, compact sprites, HUD, raster table, localized COMBINE, affine machinery, arcs, shake, emergency palette.
- Demonstrate multiple systems in a single combat room; verify Prism no errors and complete command lists. Add original/supplied SFX and audio director.
- Native FurySpeak on Core 1 with concurrent gameplay, distinct voice and subtitles; dynamic test events and numbers, no host shortcuts. Profiling while speech active.

### M3 — Curated vertical slice
- Implement 4–6-room PROJECT BLACKOUT route, DIRECTOR state machine, security node, archive, extraction timer and score/fail/retry. Add finished art, animation, original/authorized audio, title/options.
- Ensure quiet→alert→blackout→escape arc is legible, rewarding and frenetically paced. One native disk boots and reaches both victory and loss.

### M4 — Procedural proof
- Implement bounded generator and two or more hand-validated variants. Room graph, connector and objective ordering tests over at least 1,000 seeds in host reference, shared format/algorithm with actual guest generator. Confirm selected seeds in native emulator. Fixed fallback layout.
- Retry same seed deterministically, new seed differs; no unbounded generation, unreachable objectives, softlocks or mandatory external disk.

### M5 — Performance/polish and release
- Use actual guest ticks, frame counters, cycle/bus profiling, render error flags, audio event logs, memory map and replay to compare idle, standard combat and worst escape section. Verify speech while both cores active and all visual effects enabled. Measure CPU slot utilization, DMA waits, Prism scanline pressure, video flips, sprite counts, ARAM high-water and speech latency. Target 60 fps gameplay; clearly disclose measured shortfalls and degrade optional FX before sacrificing responsiveness.
- Test clean boot, full clear, death/retry, pause/resume, media readonly, optional save failure, exit to FuryOS, long idle, fast repeated interactions, stuck controls, repeated starts and seeded variants.
- Test desktop builds and real Pi where available. Report platform host throughput separately from guest cycle behavior. Never tune guest frequencies to run on smaller hosts.
- Produce release disk and verification report, screenshots and deterministic replay traces; confirm same input produces same game-state/log checkpoints across supported hosts, not just same seed. Separate cosmetic changes from gameplay determinism.

## 14. Acceptance checklist

- [ ] Standard F32 disk boots on unmodified FM-16; no dependency on FuryDrive, host tools, host speech, additional hardware.
- [ ] Native game is controllable, fast and genuinely playable, with quick retry and objective-driven ~90-second slice.
- [ ] Curated layout and seeded variations pass reachability tests; no procedural softlocks.
- [ ] Core 1 performs meaningful concurrent work, including native speech; Core 0 remains responsive; pipes and DMA ownership audited.
- [ ] DIRECTOR responds to live events with genuinely synthesized arbitrary text/numeric speech; not prerecorded announcements. Subtitles and voice priorities verified.
- [ ] At least five distinct real Prism features visible in actual gameplay, including independent scrolling, hardware sprites, raster effects, LUT-based localized compositing and affine machinery or equivalent validated effect.
- [ ] Full escape sequence runs with simultaneous enemies, projectiles, scrolling, effects and speech; actual measured guest frame budgets documented; no hidden host rendering.
- [ ] No video errors or unsafe buffer reuse; memory budgets verified against actual binary/allocator; all four Clover voices respected; no PCM overlap/underruns unreported.
- [ ] Original/authorized art and audio sources identified; missing music explicit, not invented by code.
- [ ] Deterministic replay and collision, objective, load, audio, restart and failure-path tests pass; existing emulator tests still pass.
- [ ] README documents build, controls, file format/asset sources and known limitations, with evidence of success. Provide exact output path for F32 disk.

## 15. Scope discipline

The first release is the vertical slice and minimum procedural proof. Do not create a sprawling game before validating the fun. Avoid new hardware, audio voices, shader-like features absent from Prism, a full text-to-speech OS service, huge bosses, elaborate inventories, multiplayer, a complex narrative, or a multi-hour campaign as prerequisites. FurySpeak and PrismFX should be reusable without depending on HOSTILE SYSTEM.

The gameplay is the demonstration. Every optimization, effect and line of speech must support the goal: the feeling of running through a living machine which is thinking about how to stop you.

