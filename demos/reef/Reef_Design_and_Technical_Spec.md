# REEF
## Game Design & Technical Specification — FM-16

**Version:** 1.0 · 21 December 2026  
**Target:** Stock Furio Systems FM-16 revision 1 running FuryOS 0.1  
**Purpose:** Original design goals for Reef. See the [player guide](README.md) and [verification notes](Verification.md) for the implemented game.

---

## 1. Creative brief

Reef is an original tropical fishing and survival adventure presented in a scrolling, elevated 3/4 or isometric view. Take a modest fishing boat out among beautiful islands, catch fish, arrange the catch in a limited cargo hold, sell it at harbor, and improve the boat. Eventually a dangerous creature begins hunting the boat. Defeat the creature to reach a larger and more complex island system. The campaign begins in a cheerful, sunlit paradise and progresses toward increasingly unsettling, stormy, deep waters and a final confrontation with a Kraken.

This is intended to be a **showcase title for the FM-16**, not a hardware demo with a game attached. Aim for the artistic quality, animation, atmosphere, and presentation of the best late-era 16-bit home-computer games, including the high production values associated with Psygnosis's Amiga-era releases, while creating entirely original graphics, music, characters, levels, UI, and game identity. Take advantage of the machine's higher resolution, flexible palette, layered graphics, programmable pixel combiner, two CPU cores, autonomous audio, and DMA.

The experience should be immediately approachable, colorful, responsive, and rewarding. Fishing is relaxing until danger arrives; combat is readable, tense, and fair. A highly upgraded boat should feel powerful without becoming invulnerable. The final encounter should reward mastery of the systems learned throughout the campaign.

### Non-negotiable deliverables

- A native FM-16 executable, all generated assets, a repeatable host-side build/packing pipeline, and a bootable `Reef.f32` FuryDisk 32 image.
- Run on the unmodified, stock revision 1 FM-16 through the normal FuryOS loader. No host rendering, host game simulation, host audio mixing, emulation exceptions, or required expansion peripherals.
- Both Gemini-16 cores doing meaningful concurrent gameplay work; Prism layers, drawing commands, pixel-combiner LUT and affine/raster features; Clover music and effects; DMA; keyboard and mouse; actual on-disk level and save data.
- Five fully developed levels minimum. Target up to nine if the measured disk budget and development quality allow it. Never replace well-developed levels with shallow variants merely to increase the count.
- A complete win/lose/restart/load loop, including a distinctive final Kraken encounter.
- Source and native assets suitable for iteration by the owner, including clear instructions for replacing placeholder vocals with recorded samples.

## 2. Implementation authority and discovery

The attached programmer's guides dated 20 December 2026 are the reference baseline:

- `FM-16_Programmers_Guide.md` — Gemini-16, system controller, FuryOS, DMA, storage, input, timing, and debugging.
- `Prism_Programmers_Guide.md` — modes, video memory, command engine, LUT, layers, matrices, raster effects and overlay.
- `Clover_Programmers_Guide.md` — PCM, synthesis, sequencing, presets, effects and ARAM.

Use the actual FM-16 repository's current implementation and tests as the executable contract. Inspect `spec/contract.py`, `docs/FurySDK.md`, `docs/FuryOS.md`, `docs/Reference.md`, `docs/system/examples/`, `demos/tidepool/main.asm`, emulator diagnostics, SDK scripts and build presets before implementation (resolve actual paths in the repository). Tidepool is a particularly useful example of native frame scheduling, file streaming and worker synchronization. Do not silently invent registers, APIs, instructions, memory, or chip capabilities.

Use C or C++ for gameplay, with Gemini-16 intrinsics and hand-written FuryASM for critical math, MMIO, synchronization, startup and fast rendering preparation. **First determine whether the native C/C++ cross-compiler, linker, ABI and executable packer actually exist and work.** The guides demonstrate FuryASM and SDK tools but do not establish a complete native C/C++ compiler. If missing, document the gap and implement or extend the required minimal native toolchain as a separate prerequisite; do not substitute a host-native game. Compile a proof of C/C++ calling assembly, returning values, obtaining a pointer, issuing MMIO, starting Core 1, and making a FuryOS file call. Keep the target runtime small: no unbounded heap, exceptions, RTTI, threads library, host filesystem, floating-point hot loops, or assumed standard library services. Prefer fixed-capacity structures, explicit widths, deterministic fixed-point arithmetic and carefully tested wide intermediates.

Record any mismatch between guide and implementation, reproduce it with a minimal test, and seek clarification before changing the emulated machine contract. All feature enhancements should happen in game/SDK code unless the owner separately authorizes hardware changes.

## 3. Campaign and gameplay loop

### 3.1 Game states

Title → New Game / Continue / High Scores / Options / Credits → Level introduction and initial autosave → Exploration → Fishing / Harbor / Combat → Boss defeated → Victory summary → Next level → Final victory and credits → Title.

Pause is available during gameplay. A suspended fishing or harbor UI must not accidentally fire a harpoon or place a buoy. Player death displays a mournful sinking animation and a brief sympathetic message, then returns to the main menu. No automatic resurrection in the active game; Continue restores the last valid checkpoint if one exists.

### 3.2 Level progression and persistence

On defeating the level's required enemy, play a victory cue, display a clear result screen (level, catches, earnings, damage or other useful statistics), allow confirmation, release level resources, display disk-loading feedback, and load the next level's data. The final enemy instead triggers the campaign-ending sequence.

| State | Enter next level |
|---|---|
| Money, purchased equipment and upgrade tiers | Retain |
| Purchased/unused explosive buoy ammunition | Retain |
| Special non-fish items, if implemented | Retain |
| Fish in cargo | Remove; explicitly warn before departure |
| Hull | Restore to all 5 health units |
| Placed buoys, lingering projectiles, local NPCs, fishing spot state and old boss | Clear |
| World | New map, palette, soundscape, harbor positions, fish and encounter parameters |
| Player position | Safe starting location near the first harbor |
| Save | Automatic valid level-start checkpoint |

Avoid unfair loss of unsold valuable fish: after defeating the boss, give the player an opportunity to return to harbor and sell the catch before confirming departure. Clearly distinguish this from reversing victory or replaying the boss. Do not auto-sell fish without player consent.

### 3.3 Level roster

Implement the five essential dramatic beats and expand with the optional stages if capacity and quality allow. The following is a proposed nine-stage sequence, with ★ indicating mandatory stages. Sizes are illustrative projected map extents in logical pixels at a 640×400 display, not required hard-coded values; adjust during playtesting. Scale shoreline complexity, navigational decisions and points of interest, not simply empty water.

| Stage | Required | Island system / mood | Suggested extent | Threat |
|---|:---:|---|---:|---|
| 1. Sunspun Lagoon | ★ | Golden sand, turquoise shallows, simple harbor and reef | 1280×800 | Reef shark; slow, readable charges |
| 2. Coral Maze | ★ | Brilliant coral, sandbars, two harbors and narrow passages | 1600×1000 | Hammerhead; sharper turns and unpredictable approaches |
| 3. Trade Winds | | Open-water channels, windsurfers, reefs and breezy settlements | 1920×1200 | Mako; fast strike and retreat |
| 4. Ember Isles | ★ | Volcanic cliffs, obsidian beaches, copper sunsets, caves and alternate harbors | 2240×1408 | Great white; feints and powerful attacks |
| 5. Wreckwater | | Rusted wrecks, navigational hazards, sunken cargo, turbulent water | 2560×1600 | Aggressive bull shark or original armored reef predator |
| 6. The Rainline | | Squalls, rain, breaking waves and brightly lit refuge harbors | 2816×1760 | Large predator with wake-tracking patterns |
| 7. Serpent's Reach | ★ | Stormy wreck-strewn waters, submerged ruins, dark blue-green | 3072×1920 | Sea serpent; submerged repositioning and a telegraphed emergence |
| 8. The Drowned Crown | | Sparse shadowy islands, phosphorescent water, strange ruins and deep channels | 3328×2080 | Abyssal creature with exposed weak spots |
| 9. The Hollow Atoll | ★ | Mist, churning indigo water, moonlight, forbidding atoll | 3840×2400 | Kraken; multi-phase tentacle encounter |

If shipping only five, use stages 1, 2, 4, 7, 9 in sequence and tune economy and size increments for five stages. If shipping six to eight, choose intermediate stages that add meaningful play rather than stretching the schedule. Number levels visibly in final order. Each level must have a distinctive composed soundtrack and combat arrangement, curated palette, navigable layout, unique landmark, custom encounter tuning, distinct fishing opportunities, and one or more functional harbors. Favor handmade or authored procedural maps with deliberate routes; no runtime reliance on random worlds to supply content. All maps must be traversable with every viable boat tier.

### 3.4 Exploring the islands

- Continuous scrolling; boat remains near screen center with restrained smoothing and look-ahead along heading. Map and camera bounds must be handled separately; no camera revealing out-of-map pixels.
- Water, beaches, coral, rocks and land are visually distinct. Collision hulls match visible coastline; sliding along boundaries is preferable to getting snagged.
- As the player approaches world limits, visible currents and a gentle inward force steer them back toward the playable area. Do not silently teleport the boat. Stronger outer current establishes a hard navigational limit without trapping the player.
- Living scenery: circling and diving seagulls, windsurfers, drifting debris, palms swaying, flags, fishing vessels or pleasure boats, docks, lighthouse/beacon landmarks, moving clouds/shadows, foam and wakes. Later environments have increasing wind, rain, lightning, wreckage, mist and strange deep-water silhouettes.
- Windsurfers flee a predator in proximity; an occasional shark attack may remove a surfer with a quick splash and abandoned board, communicated in the heightened, non-graphic style of the game. This is ambient storytelling, not a player objective.
- Ambient systems should support player awareness, not obscure fishing cues, hazards or enemy telegraphs. LOD/culling and fixed-capacity pools prevent crowded levels from becoming slower or substantially uglier.

## 4. Player boat and combat

### 4.1 Handling and health

The boat has exactly five hull-health units; death at zero sinks the vessel. Start at full health and show it clearly. A small amount of inertia, acceleration/deceleration and a limited visible turn rate create the feeling of a boat. Desired facing follows the movement vector (not tank controls). Opposing inputs cancel; diagonals are normalized; releasing movement decelerates the boat. Draw directional hull frames or convincing native affine sprite transforms with a separate bob/wave phase, subtle roll/pitch impressions, engine wake, rudder response and splash particles. Vertical bob is visual and must not jitter world-space collisions or mouse aim. Heading and water-plane position are the authoritative physical values.

Use a fixed-rate simulation; avoid acceleration dependent on rendering rate. Collision with land pushes/slides the boat back safely. Currents are additive bounded forces. Provide a generous, measured damage cooldown for sustained overlaps so one contact does not instantly remove all five hull points. Show a flash, impact animation, sound and health change. Do not allow stock player damage to kill instantly; even final boss attacks should be clearly avoidable.

### 4.2 Weapons

- **Harpoon:** Unlimited ammunition. Aim with mouse and fire with left click (holding may auto-fire only on reload completion). Simulate travel time and collision, not hitscan. Show muzzle/rope or projectile trail, splash on miss, impact on enemy and a clearly visible reload indicator. Weapon upgrades change damage and/or cooldown; calibrate range and projectile speed. Player can always defeat a boss using only the baseline harpoon through skill.
- **Explosive buoys:** Limited ammunition purchased at harbor; right click drops one behind the stern in valid water. Brief, visible deployment/arming period and stern clearance prevent unavoidable self-damage. Armed buoys stay at their world position until triggered or level ends, including when offscreen, and damage any enemy that touches them. They also damage the player's boat if it collides with them; explosion response must be readable and not farmable. Prevent dropping on land, inside a harbor, atop another buoy or when ammo is empty. Show remaining ammo and use a sufficiently large bounded persistent pool; if full, reject placement without consuming ammunition. Explosion may trigger nearby buoys if tuned and documented, but never bypass health/damage rules or create an unbounded chain.
- Enemy hits register exactly once per qualifying impact; consume projectiles on collision. Offscreen entities remain logically simulated, with lower update rates where safe.

### 4.3 Creature encounter

The boss's spawn delay is randomized from configured per-level ranges, starting only after the first successful catch. Suggested initial tuning is 45–90 seconds of active undocked play, adjustable per stage. Freeze this timer at safe harbors; never spawn while the player is docked. Fishing adds vulnerability but do not allow the boss to spawn directly on top of the player. Choose a valid water location outside the immediate visible danger radius and approach with an audiovisual warning. Bosses cannot enter active harbor refuge zones; if the player flees into one, boss behavior pauses, patrols offshore, or repositions to a legal approach point. Leave sanctuary fairly with a short grace period so departure isn't camped. No boss health regeneration at harbor.

Core behavioral states: dormant → approach → circle/stalk → telegraph → charge/attack → recover/retreat → resume circle; hit-stun, submerged and other variants where appropriate → defeated. Use steering and attack opportunity rules rather than magnetizing the enemy to the player. Every enemy attack must have an identifiable tell, meaningful evade window, and recovery opening. Telegraphs remain legible in weather and darkness.

| Creature | Distinct behavior |
|---|---|
| Reef shark | Broad circling, slow single charge, long retreat |
| Hammerhead | Tighter circles, approach angle variation, quicker turns |
| Mako (optional) | Very fast straight rush, vulnerable prolonged recovery |
| Great white | Feint and true charge with distinct tell; stronger impact |
| Other predator (optional) | Alter attack approach and cadence, not simply HP |
| Sea serpent | Submerges, leaves directional wake, emerges at a telegraphed water target |
| Abyssal creature (optional) | Exposes a weak point during attack/recovery or alternates lanes |
| Kraken | Multi-phase tentacles, sweeping strikes and exposed central weakness; attacks and openings readable as separate animations |

The Kraken needs its own visual scale and design. Use several coordinated tentacle components and a central body/weak point, layered in a way that creates the impression of a much larger creature while respecting sprite limits. Ensure vulnerability windows and victory are possible without consumables. Final hit should produce a satisfying, prolonged defeat animation, calmer sea, victory score and closing sequence.

Unsafe combat states must interrupt fishing with warning and return input to steering/aiming. Never unpause into a forced impact after a blocking inventory UI. Keep active gameplay and timing deterministic for replay tests. Continue the simulation while the boat is navigating, fishing and fighting; explicit pause and docked menus stop the relevant timers. A full-screen inventory can pause threats (clearly marked), but cannot heal, recharge, or exploit timing.

## 5. Fishing, inventory and economy

### 5.1 Fishing

Water-surface splashes, concentric ripples and jumping silhouettes indicate fishing spots. Spots have world-space interaction radii and randomized, bounded regeneration schedules. Some species are associated with depth, reefs, island waters, weather or a particular level. Display contextual **Fish Here** when within range and slow enough to interact. Starting fishing reduces the boat's speed to zero or holds it within the spot.

A large, readable circular reel/timing wheel appears over or beside the scene. A rotating marker sweeps past one or more clearly signaled windows. Spacebar when the marker intersects a window advances a catch-progress meter (e.g. 3–5 successes); perfect hits provide a larger increase. A miss can reduce progress or consume a reel opportunity, and repeated misses cause the fish to escape. Better rods widen the windows, improve catch speed and/or reduce penalties. Higher-value species have narrower windows or more complex patterns. Calibrate the timing to actual displayed frames and input time; never demand sub-frame precision. The player may cancel via Escape and leave the spot; no duplication or inadvertent new weapon shot.

On landing, show the fish's name, shape, size and estimated value, then require placement into the cargo hold. Kinematic animation and a celebratory cue make the catch feel tangible. A catch counts toward the first-fish boss condition only once. No fit means rearrange/rotate cargo or explicitly release the fish; never auto-overwrite another item. A school depletes after a bounded number of successful catches and becomes visually inactive until it regenerates.

### 5.2 Fish and spatial cargo

Fish are discrete 2D occupancy arrays with attractive individual silhouettes over a grid. Store shape mask, rotation, occupied cell positions, species ID, actual value/rarity and stable item ID. Use bit masks, indexed cells and precise collision checks; distinct species may share a shape. Rotation by 90 degrees preserves occupancy and updates the bounds correctly. Mouse drag/drop with preview, R to rotate; keyboard confirmation/cancel where useful. Failed drop restores the original state. No diagonal pseudo-placement or overlap.

Proposed base hold 5×4 cells; upgrades to 6×4, 6×5, 7×5 or a similarly tested progression. Inventory dimensions must be displayed. Use fixed capacity covering the maximum achievable hold. Special non-fish items, if implemented, retain their identity and slots between levels; ordinary fish are removed on transition.

Create at least 12–16 distinct fish species with distribution across the campaign; optional levels can expand this. Initial illustrative data (values are balance seeds, not commitments):

| Fish | Shape example (rows; # occupied) | Base value | Rarity |
|---|---|---:|---|
| Sardine | # | 5 | Common |
| Anchovy | ## | 8 | Common |
| Clownfish | # / # | 10 | Common |
| Parrotfish | ## / #. | 18 | Uncommon |
| Snapper | ## / ## | 22 | Common |
| Angelfish | .#. / ### / .#. | 26 | Uncommon |
| Butterflyfish | ## / .# | 20 | Uncommon |
| Mackerel | ### | 24 | Common |
| Grouper | ### / ##. | 40 | Uncommon |
| Barracuda | #### | 45 | Rare |
| Mahi-mahi | ### / .## | 52 | Uncommon |
| Lionfish | .#. / ### | 42 | Rare |
| Tuna | #### / .### | 70 | Rare |
| Moray eel | ##. / .## | 65 | Rare |
| Swordfish | .### / ##.. | 90 | Rare |
| Lanternfish | # / ## | 80 | Deep-water rare |

Shapes must be checked for connectivity, uniqueness where desired, rotational validity, fit on base hold and recognizable silhouette. Use art drawn at the actual shape footprint; no collision discrepancy. Fish weights/values may vary within a bounded species range. Harbors have data-defined supply/demand multipliers, differing by level and location; show the actual offer before confirming. Use deterministic prices for the current checkpoint, not per-open random rerolls. Later harbors should naturally offer different incentives for exploration.

### 5.3 Harbor and shops

At least one harbor per level; later stages generally two or more positioned to create routes. A clearly marked docking area is a protected zone; nearby boss attacks cannot reach a docked player, and boss spawning stops. Show **Dock** when eligible. Docking opens a readable native UI with boat stats, hold, item sale offers, repairs, upgrades and ammo. Allow sell individual fish or Sell All (non-fish items excluded), preview costs, buy only if funds suffice, prevent negative balances and overflow, reject max-tier purchases. Repair may restore all or selected hull units at clearly stated per-unit cost. All game purchases use currency, not consumable real-world money.

Illustrative upgrade progression for balancing:

| System | Tiers | Suggested effect |
|---|---:|---|
| Cargo | 4 total | Increase shape grid as above |
| Engine | 3 total | Control-friendly gains in speed and acceleration, never mandatory to escape a boss |
| Rod | 3 total | Widen timing window, improve catch progress |
| Harpoon | 3 total | Damage and reload improvements |
| Buoy capacity | 3 total | Example 3/5/8 carried; buy refills individually |
| Hull repair | 5 health maximum at all times | Repair missing units; no permanent max-health upgrade |

Price tiers and catch values in a configurable balance table (seed: base repair 10–15 credits, buoy ~20, early upgrades ~50–100, later upgrades ~150–300; revise based on actual catch/hour and campaign length). A few early successful catches should purchase a useful upgrade; scarcity should not make baseline combat impossible. Provide audiovisual confirmation, visible balance and an accessible save action.

## 6. Input, UX and presentation

| Control | Gameplay | Context |
|---|---|---|
| WASD or arrow keys | Steer and apply thrust | Navigate menus if supported |
| Mouse move | Aim harpoon / target | Select inventory/shop items |
| Left button | Fire harpoon | Click or drag/confirm in menus |
| Right button | Drop buoy | Cancel drag where helpful, no weapon use in menu |
| Space | Interact: Fish Here / Dock | Timing attempt during reel game |
| Tab | Open/close cargo grid | Menu focus as appropriate |
| R | Rotate fish being placed | No unintended effect in exploration |
| Escape | Pause / cancel | Leave active modal first |

Implement edge-triggered actions separately from held movement. Clear modal inputs on transitions; never consume keyboard autorepeat as independent Space or weapon presses. Aim in world coordinates using exact inverse camera/projected ground-plane mapping, with consistent depth and offset. A native Prism hardware reticle indicates aim independently of CPU; change to pointer in menus. HUD: five readable hull symbols, money, harpoon reload cue, buoy count, compact boss HP/threat display only when relevant, context prompts. Show a compact local chart or waypoint guidance if navigation in later levels requires it, using simple original nautical artwork. Avoid walls of on-screen text or redundant labels.

Title screen: animated sunlit ocean or harbor and layered REEF wordmark in an original visual style; title theme and selectable New Game, Continue (disabled if no valid save), High Scores, Options, Credits. If feasible, idle attract mode plays a scripted or deterministic AI demonstration using the same native simulation. Include help/controls view, music/SFX volume or mute, clear confirmation for destructive "New Game" when save exists, and restart after death. Pause genuinely stops gameplay and encounter progression; audio behavior should be consistent (e.g. clear transient SFX, fade/duck music then resume). Victory screen stats are for meaningful feedback, not unnecessary busywork. Score system optional design: record levels cleared, earned credits, catches and enemies defeated using a documented formula; maintain a persistent top list with initials or short names, no network.

## 7. Visual direction and asset pipeline

**Art goal:** a vibrant, richly detailed, cohesive late-16-bit commercial-quality release, with generous animation and distinctive palettes. Painterly tropical shallows, sand, whitecaps, palm fronds, boats with readable hull shapes, little villages, lit harbors, shadows, coral, and layered shoreline details. Progress toward bruised skies, cold dark seas, deep shadows, strange ruins and ominous bioluminescence. Clear gameplay silhouettes and high contrast for hazards take precedence over decorative noise. Avoid inconsistent scale and generic placeholder tiles. Develop a visual style sheet with palette ramps, view angle, sun/shadow direction, sprite scale and sample screen before producing the campaign.

Favor a consistent elevated 3/4 orthographic projection of a world-plane position, e.g. oblique 2D map with the illusion of height from art, rather than unnecessarily computational full 3D. Choose one projection for terrain art, camera, collision and picking. Use native affine transforms for small boat angles or staged directional renders; directional animation should not look like a top-down object rotating in screen plane if it breaks the chosen perspective. Evaluate 16 directions for hulls, 8 for ambient craft/enemies, multiple bob/attack frames; decide based on VRAM measured quality. Larger objects use coordinated multi-sprite components. The environment should have color depth, animated surfaces, intentional foreground/background layering and readable scale.

Use original assets produced as needed by host Python/vector/pixel techniques, illustration tools, procedural art, or Blender orthographic models rendered into sprite sheets and reworked to native palettes. Blender is installed on the development Mac; it is a development tool only, not a runtime dependency. If used, script camera/light/material/rotation/bob frame generation, render lossless images with transparent background, quantize consistently, clean halos, and produce per-frame anchors, depth offsets, collision metadata and reflection footlines. Review native captures, not just large source renders. Use curated per-level shared palettes, with stable semantic indices for UI, transparency and water/reflection classes; quantize against those palettes and reserve key index 0 for layers/sprites as needed (framebuffer 0 is still visible). Keep originals and editable generation sources; commit regeneration instructions and stable deterministic seeds.

Use SDK `furyimg.py`, `furysprite.py`, `furytile.py`, `furylut.py` where appropriate. A packed indexed4 tile/sprite can use palette banks; prefer indexed8 for critical detailed art and LUT surfaces. Atlas deduplication including flips, reuse of common art/control elements, and level-specific overlays make more content viable. No borrowed game art, sprites, audio, fonts or level layouts. Supply a readable original bitmap font, with UI fitting at native resolution.

### Required art coverage

- Player boat (heading, bob, wake, repair/upgrades where visible), animation/sinking, harpoons and buoys with arm/explosion feedback.
- All creature types, underwater silhouettes, wakes, wind-up, impact, retreat and death frames; Kraken components.
- Modular shoreline/reef, shallow/deep water, elevation/cliffs, rocks, palm trees, docks, shops, harbor landmarks, wrecks and environmental details.
- Animated fish spots, fish shape icons, cargo/shops, reel wheel, HUD, cursor/aim reticle, navigation and menus.
- Seagulls (flight/dive), windsurfers (sail/steering/splash) and selected other ambient craft; flags, vegetation and moving cloud/rain/foam details.
- Title, distinct level-intro and victory treatments, game-over and final art. Include a coherent look at native resolution, not solely text placeholders.

## 8. FM-16 architecture and budgets

Revision 1 has two 12 MHz Gemini-16 cores, shared 256 KiB data RAM, 256 KiB program RAM, four DMA channels, Prism 1 MiB VRAM plus independent 64 KiB LUT SRAM, Clover 128 KiB ARAM, and 32 MiB FuryDisk 32. Physical video is 640×400 at 60 Hz; master clock is 24 MHz. All target code/data and assets must fit actual budgets. These are proposed starting allocations; emit measured per-build budgets and revise based on evidence.

### 8.1 Addressing and memory ownership

| Bus range | Resource | Notes |
|---|---|---|
| 0x000000–0x03FFFF | PRAM 256 KiB | Fetch/LPM/LPMB; locked while running, no runtime writes |
| 0x100000–0x13FFFF | DRAM 256 KiB | Shared data, stacks, buffers, atomics; respect FuryOS reservations |
| 0x200000–0x2FFFFF | VRAM 1 MiB | Prism offsets vs DMA bus addresses |
| 0x300000–0x31FFFF | ARAM 128 KiB | Clover byte-offset pointers except word-addressed FX_BASE |
| 0x320000–0x32FFFF | LUT 64 KiB | Prism combiner table, DMA/port access |
| 0xF20000 onward | System/MMIO | Only documented registers, word-wide accesses |

Byte addressing little-endian; align words, use even GPR pairs for pointers and correct upper bits. CPU cannot perform ordinary loads/stores in VRAM, ARAM or LUT; use DMA or documented data ports. Multibyte lengths/positions require explicit wide arithmetic to avoid 16-bit wrap. Use deterministic 16-bit fractional components or 32-bit fixed-point world coordinates as warranted; precompute direction table and distance squares with wide intermediates, avoid unnecessary DIV/MOD in hot loops.

Respect FuryOS file services' `0x120000–0x1297FF` scratch and `0x13FC80–0x13FEFF` reservation, DMA 1 for file services, DMA 0 for INT 0. The default stack at 0x140000 has only 256 safe bytes above the reserved area; move to a documented actual deeper non-overlapping stack. Startup should initialize all used RAM/device state explicitly (RUN may retain prior state). Example DRAM plan (review real compiler ABI/OS use):

- 0x100000–0x10FFFF: startup data, low-memory FuryOS filename/buffer staging plus data that is guaranteed not to be overwritten; synchronous file calls require low 64 KiB buffers.
- 0x110000–0x11FFFF: main gameplay pools, immutable world subsets, collision cell data, UI and simulation snapshots; partition further by measured capacity.
- 0x120000–0x1297FF: reserved for FuryOS.
- 0x129800–0x13BBFF: remaining runtime pools, descriptor/command staging, score/IO metadata; define actual boundaries from link map.
- 0x13BC00–0x13DBFF: proposed Core 1 descending 8 KiB stack (SP 0x13DC00).
- 0x13DC00–0x13FBFF: proposed Core 0 descending 8 KiB stack (SP 0x13FC00).
- 0x13FC00 and above: leave headroom and preserve OS area.

Audit map and stack high-water marks; use guard sentinels in debug builds. Never assume the full RAM is free.

### 8.2 Dual-core design

Core 0 is authoritative for game flow; owns input, UI, camera, player control, economy, save/load, disk orchestration, and all Prism MMIO, list submission and final damage/score/state transitions. Core 1 is a real, continuously participating simulation/audio worker and owns enemy AI/movement, NPC behavior, projectile movement, swept collisions, broad-phase queries, water ripple offset preparation, and Clover controls/score transitions. Partition by explicit ownership rather than writing shared fields from both cores. Core 0 publishes immutable player state and commands; Core 1 publishes new enemy/projectile/ambient states, hit candidates and audio/event requests; Core 0 validates and commits authoritative changes once. If worker detects hits between simulation entities it updates owned entities and publishes IDs/results to prevent duplicate damage. No ambiguous concurrent ownership of entity state.

Boot worker via documented BOOT_PC/BOOT_SP and CORE_CTL, with its own stack and entry alignment. Use one shared-data buffer protocol per direction, preferably ping-pong snapshots with bounded queue: fill, finish CPU/DMA writes, publish small token (type, buffer index, sequence/epoch) over 32-word FIFO; peer consumes then returns acknowledgment before reuse. Consider sequence IDs and reset epoch across level transitions. Use TRYSEND/TRYRECV and PIPESTAT, or bounded SIGNAL/WAIT with correct flags/event acknowledgement; CAS/XCHG for rare aligned shared counters/ownership when required, not spinlocks everywhere. Never have both cores block sending into full FIFOs. Use fences/ordering guaranteed by the actual machine/ABI and verify compiler-generated accesses. Shared frame counters and indices single-writer, stable until acknowledged.

Audio is scheduled on Core 1; Clover autonomously plays score events so neither core must synthesize/mix individual samples. Core 0 sends event requests for shop/level/fishing/UI and disk resource decisions. Core 1 handles audio completion/priority and gives safe release confirmations before ARAM replacement. Avoid CORE1 FuryOS INT 3/4 calls: Core 0 owns ROM file services. Continue audio scheduling even when simulation pause mode is active. During level load drain/cancel work with explicit epoch, stop GPU/score/worker access to replaced resources, transfer new level, reset pools and restart simulation without stale events.

### 8.3 Timing and workload

VBLANK event 7 at physical frame rollover, 400,000 master ticks/frame, about 200,000 core slots each before instruction fetch/execution and contention. Do not interpret 12 MHz as 12 million completed instructions/s. Fetch/execution consume slots; MUL and DIV/MOD more costly; DRAM arbiters and Prism/Clover impose contention. Measure on emulator at native timing.

Target 60 Hz stable presentation, 60 Hz input and motion, with fixed deterministic gameplay tick ideally 60 Hz. If profiling shows 60 Hz full simulation infeasible, use fixed 30 Hz simulation with interpolated 60 Hz display and independent per-display input/reel timing; tune fast projectiles with swept tests and keep controller latency low. Never speed up gameplay on faster host machines. Prefer visibility culling, spatial grids, regional sprite/particle caps, update staggering for far-away ambience, squared distances, table-driven trig, fixed-point math, static background reuse, native acceleration and reduced reflection area before reducing presentation quality. Document chosen simulation rate.

Core 1 worker counters should show real AI, collision, NPC and audio work across the frame. Include instrumented timing for GPU, DMA, Core 0/1, audio and disk load. Determine P50/P95/worst by scenario; target completed presentation within 400,000 master ticks typical and P95, stable frame pacing and no missed input/audio. Avoid assuming continuous VBLANK blanking interval: guide says there is no long blank; only framebuffer FLIP base is latched. Use completion/status and correct per-core ACK, no blind sleeps. Ready buffers can be used next frame rather than stalling or publishing partially written state.

DMA ownership default: channel 1 Core 0 ROM file calls; channel 0 Core 0 Prism commands/tables (serialize with INT 0); channel 2 Core 0 bulk resource copy/raw disk under a single arbiter; channel 3 Core 1 audio transfer when required, with coordinated buffer ownership. This is an initial assignment, not a hardware-imposed allocation. Exercise independent channels concurrently where it improves throughput; wait for destination completion before consumer access; never reuse a live descriptor or device index while DMA is active. Inspect DMA status, errors and coalesced events. Direct disk transfers may use one chosen idle DMA channel; serialize disk controller and media changes.

## 9. Prism rendering architecture

### 9.1 Display and layers

Start in mode 4, 640×400 indexed8 (256,000 bytes/page, 512,000 for two pages); this is the preferred showcase resolution. Mode 1, 320×200 indexed8 doubled to the same physical resolution, is only a measured fallback if even optimized mode 4 cannot meet smooth, high-quality play. Mode 5 full-resolution RGB565 double buffering leaves only 24,576 bytes for art/tables and is not appropriate for the primary indexed LUT workflow. Document mode choice with benchmark screenshots/timing. Indexed8 per-level 256-color shared palettes use RGB565 entries. Use indexed4 layers where sufficient to save memory, not packed pixels for indexed8 LUT byte effects.

Proposed composition at mode 4:
1. Framebuffer contains base water, shoreline underlay where needed, LUT-combined reflections, bounded shadow/ripple/particle effects or UI surfaces as appropriate. Keep persistent page content and selectively repair dirty rects. Avoid expensive full-screen redraws every tick.
2. Tilemap 0: scrolling shore/terrain, transparency over water; map entries carry appropriate priority and optional palette banks.
3. Tilemap 1: foreground/depth overlay, reef/foam/wave accents, palms/built structures or sparse weather pattern. It may use line-matrix effects for a gently rippling water accent, but its opaque pixels must not conceal required LUT reflections. Separate transparent masks and priority carefully. If necessary render reflections and water into the framebuffer, then layer transparent shoreline/accents above.
4. Up to 64 hardware sprites: player, boss components, ambient boats, gulls, projectiles/splashes, foreground accents and selected HUD. Sort by water-plane footline/y for consistent overlap, combine priority (0–15 for sprites) and descriptor order for ties; tile priorities may reach 30. Cull offscreen and lowest-value ambience before exceeding capacity. Multi-component bosses and larger sprites must honor descriptor budget.
5. HUD/modal composition: use suitable framebuffer/foreground tilemap or top-priority sprites with deliberate map-priority constraints; display HUD above action everywhere. When opening full menus, switch coherent scene layout instead of trying to fit all HUD, boss and modal objects in 64 descriptors. Native hardware cursor with custom pointer/reticle; use hardware activities for disk loads.

Mode changes/palette/descriptor bases are live. Prepare inactive descriptor tables and change base/count at a known safe boundary; only framebuffer base has FLIP latch. Keep data stable during scanout; capture correct hidden page and wait for flip completion before drawing there again. Command lists must be complete, checked and uploaded to VRAM before submission; wait/check GPU status and errors before reusing. Lists END, rectangle bounds incl pitch, alignment and explicit byte-width semantics validated. Use Prism blit operations for drawing/repairing small changed regions, masks or UI graphics; use line/triangle/rectangle primitives for reticle/reel/chart as suitable, affine copy for reflected staging or special assets. No busy-wait on CPU when other work could proceed.

Tilemap dimensions are 1–255 tiles each, 8×8 or 16×16 tile size, 4-byte entries. Use e.g. 16×16 tiles for larger-world maps; 3840×2400 projectable map = 240×150 cells, representable if straight projected grid. Full two maps of that size consume ~288,000 bytes; not automatically affordable in VRAM with two full mode 4 pages. Use a sliding/sparse viewport window (e.g. 56×40 tiles including margin) or selective chunk streaming if full map + atlas exceeds budget. Maintain world collision/nav separately in DRAM compact chunks/bitsets; never equate decorative layer data with collision. Use authored map chunk metadata; don't stream every pixel. Keep foreground travel smooth crossing chunk boundaries.

### 9.2 Mirror-like water reflections with the Prism LUT

**Required visual signature:** boats, structures at the waterline and nearby creatures cast convincing animated, vertically mirrored reflections, gently distorted with coherent randomized horizontal offsets. The goal is the illusion of reflected geometry, not merely a colored duplicate sprite.

Prism COMBINE looks up `LUT[(source_index << 8) | destination_index]` and replaces the destination byte. One 64 KiB LUT has 256×256 entries. Crucially, this operation reads VRAM surfaces directly, **not already scanout-composited hardware sprites/tilemaps**. Implement a separate reflection art/staging pipeline and do not assume readback of final screen composition.

1. Reserve semantic reflection-source indices and water destination indices in the shared palette. Generate palette-aware nearest-color blending table for water tones (e.g. 25–45% apparent reflectance, cool-tinted). Transparent source key and non-water destination classes preserve D. Reserve distinct source-index ranges or remap reflection sheets offline to support near/far strength and optionally shadow/lighting operations in a single table. Avoid accidentally matching land/UI colors; terrain/shoreline geometry masks reflection spans explicitly. The visible palette and table must be paired per level.
2. Produce pre-flipped/vertically compressed art variants or use documented affine copy with inverse mapping into bounded staging rectangles. Align each reflected sprite or building footprint to real waterline and projected ground contact; select correct heading/animation where meaningful. A depth-faded variant or per-row remapped source indices causes attenuation away from contact.
3. Use a regional staging source with key-zero background. CPU 1 calculates bounded coherent per-row x offsets (e.g. -2..+2 logical pixels, based on wave phase plus slowly changing seeded pseudo-random component) and visible water spans. Use per-row or grouped row COMBINE commands with source/dest offsets, or a staged affine/masked path, to blend only clipped spans into the hidden indexed8 framebuffer. Rows/spans should never write outside their reflection rectangle, land/shore, or HUD. Avoid in-place overlap hazards; restore previously altered regions before re-combining. Positive/negative offsets should vary temporally smoothly rather than redraw as chaotic per-pixel noise.
4. Player and nearby large objects are highest priority, with reflections for ambient boats, dock structures, palms/pilings close to water, and appropriate enemies as budget allows. Clip against water masks; reflections must not appear through land or over objects. Position reflection below its physical waterline, not simply centered beneath a bobbed sprite.
5. Use Prism transparent sprites/terrain layers after framebuffer combination so the primary object covers the reflection. Carefully test priority and tile transparency. Optional water accent plane can use raster/affine line matrices for subtle different wave effect; raster tables cannot magically distort an arbitrary composited framebuffer.
6. Upload one full LUT per level through DMA/disk (128 sectors); never try to fit it inside the boot file. COMBINE holds LUT lock from fetch through final pixel; wait for GPU completion before replacing it; CPU LUT_DATA writes during lock reject, LUT DMA waits. Avoid table rewrites each frame. Use one combined table or schedule distinct tables only at safe phase boundaries.

Performance: one COMBINE pixel needs three VRAM slots (source, dest, write); a full 640×400 page requires 768,000 slots, exceeding one 400,000-tick frame even before scanout. **Never full-screen COMBINE in a per-frame update.** Limit to moving visible footprints, clip and cap cost (initial target <~8,000 combined pixels/frame, then measure with scanout and list overhead). Track dirty rects independently for each framebuffer page, restore prior base pixels/water before applying new effect, preferably via small COPY/FILL regions/terrain patch staging; no accumulating ghosting. If large visual effects are needed, schedule them across frames or use sparse palette/raster effects; don't silently remove the LUT signature.

### 9.3 Water, light, movement and effects

- Animate subtle water palette entries, multiple looping tile/wave variants and raster palette bands for atmosphere and depth; reset palettes deterministically at frame start because raster palette changes persist across lines/frames. Keep UI and non-water colors stable.
- Use line-selected map affine matrices (six signed 16.16 coefficients, 24-byte aligned records) with `RASTER` table rows for all 400 physical lines; at low resolution duplicate row commands as appropriate. Choose restrained per-line shifts for sparse sea texture, wave roll or atmospheric effect. Do not exceed 32 records/row. Initialize unused slots to zero, use correct matrix address encoding and restore palette changes explicitly.
- Use affine sprite transform or pre-rendered headings for bob/turns; transform clipped rectangle does not expand automatically, so pad art; use inverse rather than forward matrices and correct hotspot/anchor. Profile fetch cost.
- Animate shoreline foam, wake trails, spray, splash ripples, rain, shipwreck details, flag/palm movement, dynamic shadow zones, storm flashes, glowing deep-water silhouettes. Palette cues should contribute to mood without visually obscuring damage indicators. Use renderer budgets, native combiners/graphics operations and LOD rather than CPU-per-pixel painting.
- Prism overlay disk activity during transfers and customized aim cursor/menu pointer. Native 16×16 cursor, physical coordinates, separate palette, hotspot; low logical resolution divides absolute mouse coords by two. Restore cursor/device UI settings on exit to FuryOS if supported.

### 9.4 Proposed VRAM working set at mode 4

| Reservation | Approx. KiB |
|---|---:|
| Two indexed8 framebuffer pages | 500 |
| Two viewport tilemap windows + descriptors | 24 |
| Resident terrain atlases/shared art | 150 |
| Dynamic sprite/animation sheets | 190 |
| UI/fonts and fragments | 36 |
| Reflection staging/masks/repair patches | 48 |
| Double sprite/map descriptors, command lists, raster/matrix data | 36 |
| Unallocated margin (from 1024 KiB) | 40 |

This is approximate (actual page bytes 512,000 = 500 KiB); derive actual offsets, alignment, max reads/extents and allocations including page pitch and large boss sprite assets. LUT/cursor/icon/palette have their own hardware memory. Budget scanout separately from VRAM capacity: 1,000 available access slots/physical line, subtract framebuffer row fetches, descriptor fetches, tile-map/atlas reads, matrices, raster commands, drawing and DMA. At mode 4 aligned framebuffer row consumes 160 slots; descriptor scans four slots per examined descriptor, even disabled. Reduce count to compact visible records. Test late crowded levels, dense pixel spans, max boss and modal UI; degrade optional particles/ambience, cap texture rotations or effect regions before changing mode. Keep end-of-drawing and scanout faults at zero.

## 10. Clover soundtrack and sound design

Clover runs natively at 22,050 stereo frames/s, four panned voices, two oscillators or one mono sample per voice, signed 12-bit processing stages and stereo 12-bit DAC. Music should be composed for its specific strengths rather than an off-device recording.

### 10.1 Music

Compose original tropical instrumental themes for each level: a bright opening lagoon theme with syncopated steel-pan/marimba-like melody, warm plucked bass and delicate percussion; breezy subsequent arrangements; minor/darker variations for storms, serpent and Kraken with dissonance, rhythmic urgency and oceanic textures. Include distinct title, harbor, fishing motif/catch stinger, combat variations, victory and defeat; themes/arrangements may share motifs or instruments. No copyrighted tunes. Target loops with melodic variation (not an endlessly repeated four-bar placeholder) and musical transition points. Use 3 concurrent voices normally:
- Voice 0 melodic dual-oscillator (sine/triangle, tuned interval, modulation, short pluck envelope, perhaps chorus).
- Voice 1 bass (pulse/sine/triangle, tuned second oscillator, low-pass resonant filter and filter envelope).
- Voice 2 syncopated percussion/chord accompaniment (noise, synth, carefully bounded sample where needed).
- Voice 3 reserve for priority sound effects/vocals. `SEQ_RESERVE=8` excludes it from auto allocation; explicit sequence commands can still use it, so verify scores do not interfere with reserved voice.

Use Clover presets, stereo panning, ADSR/filter ADSR, independent detune or ring/sync where artistically useful, LFO and selective delay/reverb/chorus/phaser with measured effect-buffer allocation. Keep master and gains calibrated to prevent clipping; audition actual output. Use native 8-byte sequence events stored in ARAM and autonomous PLAY/loop machinery. Timing deltas in audio frames, convert from absolute timestamps rounded to nearest frame; limit to one loop level, valid opcodes/voices, 128 events/frame, end outside loops. Explicit note-off/release when stopping (PLAY=0 does not release held notes). Core 1 handles transitions, loop restarts and events. Optional temporary effect voice borrowing only during marked musical rests/controlled transitions, never stealing critical music or stopping the primary loop. Keep a reproducible source format (CloverTracker or generated score project), presets and native compiled events; use `sdk/clovertracker.py` to check/render where applicable.

### 10.2 Sound effects and owner vocals

Use native synth/noise/filter effects for waves, gulls, reels, coin jingle, engine, weapon launch, splash, explosion, hit, sinking and eerie creature calls wherever possible. Use short PCM recordings for distinctive organic effects and owner voice. Voice 3 priority: critical threat/damage/victory > interaction/catch > weapons/explosions > ambient; cooldowns to prevent repeats; one-shot completion and queue/preemption rules explicit. Non-critical effects may be dropped or briefly interrupted by urgent speech, not vice versa. Pan based on source/player where feasible.

Owner will record vocal samples separately. Define stable sample IDs and a manifest linking source WAV/AIFF, native signed raw PCM and fallback synthesis. Suggested full recording list:

| ID | Voice | Trigger |
|---|---|---|
| SHARK | Shark! | First shark warning |
| AHOY | Ahoy, matey! | Arrival/greeting |
| KRAKEN | It's the Kraken! | Final reveal |
| FISH_ON | Fish on! | Hook starts |
| BEAUTY | She's a beauty! | Quality catch |
| WHOPPER | A whopper! | Large/rare catch |
| BLAST | Blast it! | Escape/miss |
| DOWN_THERE | Something's down there… | Unsettling encounter warning |
| DEAD_AHEAD | Dead ahead! | Imminent danger |
| ALL_HANDS | All hands! | Combat onset |
| BRACE | Brace yourself! | Telegraphed attack |
| TAKE_THAT | Take that! | Major enemy hit |
| WATER | We're taking on water! | Critical hull |
| PORT | Back to port! | Return/repair suggestion |
| BLOWS | Thar she blows! | Creature emerges |
| LAUGH / GASP / GRUNT / GROAN / ARGH | Nonverbal takes | Variety/context |

Record short high-quality masters, trim silence, normalize thoughtfully, avoid clipping, and convert via `sdk/furyaudio.py` to headerless signed two's-complement 8-bit mono PCM (0x00 silence; unsigned WAV must be converted). Native rate uses RATE=4096; START/END/LOOP are byte offsets, END exclusive, interpolation possible. Resampling lower source rate and adjusting RATE proportionally is acceptable for memory, after listening at actual output. Do not require a microphone, sampler expansion or any FuryLink device to play game. Owner may use the development virtual sampler hardware for capture, but import recorded assets into the disk image separately. Until recordings arrive, all IDs must be usable via clearly labeled temporary original synth cues or properly authorized placeholders; no fake owner recordings or runtime file error. List exactly which assets are pending.

### 10.3 ARAM planning and streaming

One native-rate second costs 22,050 bytes. Fifteen lines cannot fit together in 128 KiB with music and effects; **bank PCM**, synthesize most effects, and preload encounter-critical phrases before they are needed. Prefer per-level banks composed of selected common + level-exclusive cues, indexed lengths and replace inactive bank slots only. For noncritical optional speech, choose from resident bank or queue only when data is ready; never stop active music for every shot or sample. Disk's nonsequential access has 30 ms penalty plus transfer at 524,288 B/s; round to sectors, account for DMA arbitration, preload and prioritize. Keep critical shark/Kraken and damage cues resident or use immediate synth warning until ready.

Illustrative ARAM budget:
- 16 KiB score (may hold multiple compact arrangements or stage a second score; measure actual event count).
- 80 KiB PCM bank(s), total ≈3.72 seconds native-rate mono; can hold more shorter/downsampled cues; prioritize speech intelligibility.
- 24 KiB FX buffers (size based on effects; reverb min 8 KiB, chorus min 2,432 bytes, delay variable, phaser 0).
- 8 KiB spare/staging or expansion.
Ensure non-overlapping whole score, sample spans and all rings; FX_BASE word offsets not byte offsets; FX size words. Disable/release a ring before moving; no DMA to live ranges. Check SOUND_ERR and audio completion event bit 13, which is shared/coalesced (inspect PLAY/SEQ_ACTIVE and active PCM state). Validate new configuration before enabling audio. Never require host audio playback at runtime.

## 11. FuryDisk, native load and saving

### 11.1 Disk budget and packaging

FuryDisk 32 has 65,536 × 512-byte sectors = 32 MiB raw. FuryFS allocation structures, boot area, cluster rounding and save files reduce usable space. The image must remain a valid FuryFS volume; use `sdk/disk.py`, `sdk/furydisk.py`, actual packer and checks. Use uppercase names at most 12 chars including extension. Boot via root BOOT.EXE and normal DISKLOAD or mounted cold boot. Boot executable FM16 v1 is **2–127 sectors** (max 65,024 bytes total including first header sector; max 64,512 payload if one header sector, with at most 20 descriptors). PRAM is 256 KiB but runtime cannot arbitrarily load/write locked PRAM; all executable code and stored startup segments must fit loader contract. Measure compiler output early, favor small generic routines, data-driven content and compressed tables. Zero-fill segments where permitted. Do not assume arbitrary code overlays or increase boot limits without authorized change. Any temporary boot limitation workaround must use documented loader behavior only.

Keep most level data outside BOOT.EXE: common tile/sprite sheets, fonts, music and cues, tables, level manifest, maps, collision/nav, local art and palette, complete LUT, boss sprite animations, music bank, PCM banks, and optional cutscene art. Data is streamed into DRAM/VRAM/ARAM/LUT; no PRAM unlock.

Target budget (packed on one image, initial planning estimate):
| Contents | Ceiling |
|---|---:|
| BOOT.EXE + common assets, title, fonts, shared music/FX/vocals | 3 MiB |
| 9 level packs at average 2.6 MiB each | 23.4 MiB |
| Saves/high scores and FS/sector rounding | 0.6 MiB |
| Final art/campaign/packaging growth and free headroom | 5 MiB |
| Total target | 32 MiB |

Actual disk file sizes may differ, and these are caps rather than required consumption. Aim to keep used clusters below ~28–29 MiB including reservations/headroom. With five levels, prefer stronger art not redundant padding. Separate host source PNG, Blender project, WAV masters and build artifacts from distributable disk. Store native palette-indexed art, compact metadata, shared art references, tile dedup and compressed map structures if measured decompression cost makes sense. Don't rely on compression without a native decoder. Plan per-stage budget by real sector/cluster usage; produce report named e.g. `disk_budget.json` and human summary. Expand to nine only if real assets, distinct layouts and tested encounters fit without sacrificing RAM, load time or quality.

Example resource naming (adjust to SDK packer): `COMMON.PAK`, `LEVELS.TBL`, `L01.PAK` … `L09.PAK`, `SAV0.DAT`, `SAV1.DAT`, `SCORE.DAT`. Specify explicit endian versioned chunk format; offsets/lengths/CRC (or equivalent integrity hashes) and destination/decoded sizes checked before transfer. Group resources by sequential use, align chunks to sectors for direct streaming. Manifest has map dimensions, level IDs, palette, LUT, terrain and sprite atlases, map/collision chunks, harbor definitions/demand multipliers, fish spots, enemy configs, music/PCM offsets, required assets, spawn point and edge currents. Generic code must handle arbitrary authored levels within bounds; no hardwired five-level assumptions.

### 11.2 Streaming and transitions

Core 0 uses ROM INT 3 services as primary file interface when feasible; one file open at a time, synchronous buffers/names in first 64 KiB DRAM, async aligned 512-byte reads to valid banks with poll until complete. File calls serialize with DMA 1 and must respect reserved scratch. For bulk direct disk/DMA transfers, use only SDK-verified contiguous resource extents derived from final disk layout or a correct FAT-chain reader; do not infer that a FuryFS file is one contiguous LBA range. Never raw-write FS metadata for gameplay. Disk requires MEDIA and MEDIA_GEN checks, selected idle channel, supported status/error handling, even targets, sector counts and disk activity flag. On disk removal or corrupted/missing resource show a recovery message, safely abort/retry or return to title, not fault/hang. Preserve last good save.

Load title/common resources after boot; then load level resources at confirmed transition with full-screen presentation and hardware disk activity icon. Continue safe music if its ARAM remains owned; otherwise fade and release before replacing. Align and preload art/score/LUT where safe, stage collision/map chunks and run initialization. Use sequential transfer groups rather than thousands of small random reads. At 524,288 B/s a 512 KiB load has a ~1 s ideal transfer time plus seek/overhead; measure actual load durations with emulator timing. Target concise level-load screens (e.g. low single-digit seconds for working sets; don't load 2.6 MiB if only a smaller initial working set needed). Map windows may be populated incrementally during play, using RAM resident maps when affordable, otherwise prefetch neighboring chunks before approaching edge; visible gameplay must never expose uninitialized tiles or impassable invisible seams. Audio bank streaming can share the controller only through serialized scheduling.

### 11.3 Save / restore and high scores

Allow manual saving **only at harbor** or the safe level-start checkpoint, with automatic save on entering a new level (and initial campaign checkpoint). Player may restore the latest valid save any time via pause/title, with explicit confirmation if progress will be lost. No midway automatic combat saves. Harbor saves record enough complete deterministic state to resume without boss reset/farming: campaign order and level, money, upgrades, ammo, hull, fish and special cargo (item IDs/shapes/rotations), player dock/start coordinates, caught fish marker/spawn countdown, boss state/HP/position or valid sanctuary recovery state, buoys, fishing spot depletion/regeneration, relevant PRNG seed/state, stats and score. If simulation uses temporary objects, resume from dock without live projectiles/unsafe positions; document how nonessential transient ambient effects reset. Preserve boss HP and progression. Invalidate old level state only after successful transition checkpoint. Continue must never create duplicate catch/money or free repairs.

Use FAT-compatible files via Core 0 INT 3; writes are within fixed allocated length, format absence/creation per actual ROM, not host filesystem. Preallocate two fixed-size save slots on disk as appropriate. Two-slot rotating checkpoint journal (A/B) with magic, schema version, monotonic generation, payload length, CRC and validity marker; write inactive slot, validate readback, commit last header/marker and retain prior valid slot. Fallback to previous valid generation if interrupted/corrupt; test partial sector writes/media removal. File system itself is not journaled; don't promise immunity to all disk failures. Use independent high-score file or two-slot protection as feasible, schema version and bounds checking. Read-only media displays save unavailable, but game remains playable; never silently claim persistence. Reset/new game asks confirmation before replacing checkpoint. Keep distributable image pristine and test writes on copies.

## 12. Data model and determinism

Create bounded, data-driven entities with documented memory ownership. Suggested pools and data: PlayerState, Economy/UpgradeState, Item/CargoGrid, WorldChunk/nav collision, FishingSpot, FishDefinition, HarborDefinition, EnemyDefinition/EnemyState, Projectile, Buoy, AmbientNPC, VisualEvent/Particle and AudioEvent. Capacity limits in build constants; no unbounded allocations. Use broad-phase spatial bins or compact cell occupancy for proximity and collisions. World coordinates fixed point wide enough for maximum projected extents, velocity and intermediate squared distances. Collision calculations in plane, not bobbed sprite coordinates; swept segment vs circle/capsule hull/terrain for fast moving harpoons and charges. Round consistently. Test at edges, all directions, narrow channels, map/chunk movement and max entity count. RNG deterministic and separate gameplay RNG from decorative/wave randomness so aesthetic changes do not affect encounter/catch outcomes. Assign stable IDs for ownership, replay and persistence.

Use target-independent logic tests (host builds may run only for development/testing) and native integration tests; no actual guest functionality depends on host code. Seeded events and save/load should produce deterministic authoritative outcomes for identical control sequences and guest timing.

## 13. Development plan and acceptance gates

### Gate 0 — Toolchain and machine smoke tests
- Inspect actual guides/SDK and repository; verify compiler/linker/startup, code size and ROM services; identify gaps.
- Build minimal native C/C++ + assembly executable; boot from generated .f32, exercise keyboard/mouse, 2-core handshake, VRAM DMA, Clover tone and FuryOS open/read/write on disposable media.
- Run machine diagnostics, validate test results. Establish repository build commands, budget report, input replay and screenshot/audio capture workflow. No host game substitute.

### Gate 1 — Native vertical slice
- One beautiful scrolling lagoon, terrain collision and harbor, boat movement/bob/wake and mouse aim, actual hardware tilemaps/sprites/cursor, initial water palette and Prism COMBINE reflection visibly clipped and distorted.
- Core 1 simulates reef shark, projectiles/NPCs and collision; Core 0 renders, commits state; instrument worker.
- One looping Clover track at 3 voices, dedicated SFX voice, native cue placeholders; no audio drop during rendering.
- Actual disk streamed level palette/LUT/assets, splash spot, reel game, rotating cargo, sale, harpoon/buoy, five-point damage, boss win.
- Measure native performance and memory before producing remaining content. If visual design or core loop is poor, improve this slice first.

### Gate 2 — Complete gameplay and persistence
- All menu states, fishing species/shape economy, upgrades, multiple harbor prices, survival and recovery, ambient NPCs, damage/repair, game-over, deterministic encounters, full save/load, high scores.
- Harbor spawn restrictions, nonregenerating enemies, safe exits, no ammo softlock, carry-forward rules.
- Replay scripted input at native timing and run unit tests on state transitions and resource bounds.

### Gate 3 — Minimum five curated levels and full ending
- All required environments and unique creatures, each with distinctive palette/art/encounter/music; final multi-phase Kraken; level loading and transition tested end to end.
- Generate finalized assets and music source, evaluate native visual/audio captures and full-campaign disk usage.
- Add optional stages only after essential five are complete; target nine if they fit the budget and preserve quality.

### Gate 4 — Polish, optimization and release
- Art review at native output (actual emulator captures), musical review through Clover, optional vocals binding, native boot/load/save failure and timing tests.
- Profile crowded levels, reflections, weather, boss, collision and audio/DMA contention with debugging/telemetry; optimize hotspots in assembly/intrinsics where justified.
- Verify clean boot from a copied final distributable image and clean return to title/restart; produce documented deliverables and acceptance results.

## 14. Test and release checklist

| Area | Acceptance criteria |
|---|---|
| Boot | Cold mount launch and FuryOS DISKLOAD/RUN succeed on stock machine; BOOT.EXE sector/segment bounds pass; no machine changes |
| Native architecture | Both cores run useful work in parallel; worker outputs proven by native replay/instrumentation; no pipe deadlock on full queues, no stale epoch after load |
| Timing | Stable display, target 60 Hz at preferred 640×400 indexed8; report real achieved rates and master-tick P50/P95/worst, including busy scene; fixed simulation; no forced emulator speedup |
| Graphics | Actual hardware layer scroll/sprites, visible bob and direction, original curated art, palette/wave animation, hardware cursor, spatially clipped LUT reflections with horizontal variation; no ghosting/faults/tearing due to partial table changes |
| Renderer limits | All VRAM/atlas/descriptor/command/matrix addresses validated, max 64 sprites/2 maps, bounded dirty reflection work and GPU/DMA completion checks; screen corners/chunk boundaries correct |
| Sound | Distinct level music and combat arrangements; actual three music voices plus reserved SFX, stereo/presets/effects, valid bank/no overlapping ARAM, no clipping/dropouts under load; missing owner vocals use fallback |
| Input | WASD/arrow momentum, visible turning, mouse coordinate/aim correct, Space reel timing responsive, R rotate, modal inputs consumed once, pause and overflow recovery |
| Fishing | At least 12 species and different shapes/values, deplete/regenerate spots, timing success/failure, full cargo, rotate/cancel/drop, no overlap/duplication |
| Economy | Distinct harbor price offers, repairs/upgrades/ammo bounded, cannot overspend, inventory and cash carry forward as specified, hull resets, fish clear with warning |
| Combat | No boss spawn before first catch or while docked, offscreen fair spawns, varied telegraphs, baseline unlimited harpoon with reload, persistent buoys including self-damage, damage cooldown, death at zero, retreat without enemy HP reset |
| Progression | 5 or more curated levels with genuinely loaded resources, increasing size/complexity and distinct threats; clean transitions; final Kraken and victory; player death returns to menu |
| Saving | Manual only harbor/start; restore anytime with confirmation; latest valid generation load and corruption fallback; no save-on-death wipe; read-only/removal handled; no duplication |
| Disk | Real packed image <= 32 MiB, FuryFS check passes, adequate free clusters, all resource integrity and sector extents validated; visible loading icon and measured loads |
| Reliability | Test both max-level objects and worst-case pool limits, edge current/land collision, many buoys, input repeats/overflow, disk failures; no CPU faults, DMA/VIDEO_ERR/SOUND_ERR in normal operation |
| Replay | Native deterministic scripted sequence, including versioned save/restore where useful; capture frames and audio from emulator, verify results with guest state/diagnostics |
| Assets | Regenerable source/original art and music; native manifests; owner vocal replacement does not require code changes or external hardware |

Use repo's native emulator CLI and Mac front-end. Guides demonstrate e.g. `cmake --preset release`, `cmake --build --preset release --parallel 4`, SDK packers, `build/fm16 build/furyos.bin <master-ticks> --disk build/Reef.f32 --replay <events> --frame <capture>.ppm` (adjust actually supported flags and paths). Create deterministic keyboard/mouse replay, diagnostic counters and snapshots. Test pristine image and writable copies. Report measurements and failures honestly; a passing mock/host-only test is not proof of native features.
