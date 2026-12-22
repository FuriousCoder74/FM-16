# FuryOS command set · draft 0.1

Design proposal for the 1992 FM-16. The [hardware specification](FM-16_Hardware_and_Emulator_Specification.md) and [current ROM behavior](Decisions.md) remain the baseline. This draft does not change the file format, hardware or ABI.

**Goal.** With an empty, formatted data disk and the ROM alone, an owner can create a directory, write a short note, copy it, read it back and remove it. With a game disk, the owner can start its default program or choose another executable. A game owns the machine after launch.

**Working today.** The ROM accepts `HELP`, `MEM`, `DIR`, `DISKINFO`, `DISKLOAD` and `RUN BOOT.EXE`. Directory listing and loading use the temporary fixed-root boot profile. Orbit writes its preallocated score sector. General file creation and arbitrary executable lookup still need native FuryFS services.

## At the READY prompt

| Command | Proposed behavior |
|---|---|
| `DIR [path]` | List names and byte counts, mark directories with `<DIR>`, finish with free bytes. |
| `CD [path]` | Print or change the current directory. `CD /` goes to root and `CD ..` goes up one level. |
| `MD path` | Make one directory. The parent must exist. |
| `RD path` | Remove one empty directory. Protect root and the current directory. |
| `TYPE file` | Display text. Render nonprinting bytes safely. |
| `COPY source destination` | Copy one file to another named file on this disk. `CON` as source accepts typed text. |
| `REN old new` | Rename within one directory. Refuse an existing destination. |
| `DEL file` | Delete one named file after confirmation. No recursive or wildcard deletion. |
| `DISKINFO` | Show the volume label, write protection, total space and free space. |
| `DISKLOAD` | Boot `/BOOT.EXE` from the root regardless of the current directory. |
| `RUN file` | Validate and launch the specified executable. Assume `.EXE` when omitted. |
| `MEM` | Report physical memory by region. Avoid implying an application heap or multitasking. |
| `MON` | Enter the built-in hardware monitor. |
| `HELP` | One screen of syntax and the keys for text entry. |
| `RESET` | Finish pending writes, then restart normally. Shift bypasses automatic boot. |

One drive, one working directory, case-insensitive uppercase short names. Propose 8.3 names within the existing 12-byte field, slash-separated paths and no spaces in names. Reserve `CON` for the console. Accept the path and confirmation characters in the keyboard translator and supply corresponding bitmap glyphs. Keep the simple `>` prompt. Resolve relative names against the current directory only. No search path, file associations, pipelines, scripting or resident shell under an application.

### Create and save a note

```text
> MD SAVES
> CD SAVES
> COPY CON NOTES.TXT
ENTER TEXT. CTRL-Z SAVES. ESC CANCELS.
THE BLUE KEY OPENS THE NORTH GATE.
^Z
> TYPE NOTES.TXT
THE BLUE KEY OPENS THE NORTH GATE.
> COPY NOTES.TXT BACKUP.TXT
> CD /
> RUN GAMES/ORBIT
```

The example illustrates the proposed interface. Enter commits a line to a temporary file. Ctrl-Z saves the current line and closes the file without storing a literal control byte. Esc cancels and frees temporary storage. Immediate Ctrl-Z creates a zero-byte file. Backspace edits the current line only. Existing files survive cancellation, a full disk or a failed replacement. Prompt before overwriting. A text editor can come later.

Games save their own progress using native file open, write and close services. The prompt has no implicit document or running game state to save. Keep raw binary `LOAD` and `SAVE` in the monitor, where the address and byte count have a clear meaning.

## Disk utilities

Put `FORMAT.EXE` on a utilities disk as the sole initial external command. Launch it with `RUN FORMAT`. It must fit in memory, wait for a disk swap, show the target label and require fresh confirmation for that exact medium. Refuse the source disk and write-protected media. A missing, blank or corrupt disk must never prompt an automatic format. This placement refines the command list in section 13 and needs approval before implementation. The ROM can still create files on any already formatted writable disk.

## Console behavior

- Blink an 8×8 block at the insertion point twice per second using virtual time. Erase it before printing or scrolling. Keep it independent of Prism's mouse arrow.
- Up and Down recall the last 16 nonempty lines. Preserve the unfinished line when browsing. Recall never runs a command or answers a confirmation. History lasts until reset or application launch.
- At the prompt, show `DISK INSERTED.` or `DISK REMOVED.` on its own line and redraw unfinished input. Check MEDIA_GEN because a completed disk operation also raises event 9. On a change, invalidate old handles, reset the working directory to root and cancel pending writes or confirmations. Do not auto-run on insertion. During a game, leave notification to the game.
- A normal boot without media stays quiet apart from the startup fanfare. A failed operation such as `DIR` without a disk prints `NO DISK.` and plays two short dissonant buzzes once. Use the same cue for write protection, media errors and disk full, with distinct text. A typo gets text only. Avoid a repeating alarm or a second alert for the same failure.
- **Selected and implemented** — [Ring-modulated double buzz](audio/error-ring.wav). The [ROM routine](../firmware/buzz.inc) multiplies 143 Hz and 161 Hz pulse waves, holding each burst for 100 ms with 80 ms between release and retrigger. Timer 0 handles the transitions. The [original audition source](audio/error-ring.asm) remains available for comparison.

## Hardware monitor

Use a single dot prompt with hexadecimal addresses and counts. Keep the first version small.

| Syntax | Function |
|---|---|
| `R` | Show the saved entry registers of the calling core, PC and flags. Label what was captured. |
| `M address count` | Dump bytes in hexadecimal and ASCII from readable RAM or ROM. Refuse side-effecting I/O reads. |
| `D address count` | Disassemble instructions in PRAM or ROM using the canonical opcode table. |
| `I` | Show peer run status, local pipe counts, DMA status, disk and four FuryLink identities. |
| `LOAD file address` | Load a binary into a checked free DRAM range. Report the byte count. Never execute it. |
| `SAVE file address count` | Save an explicit range of DRAM to a file. Follow normal overwrite rules. |
| `X` | Return to READY. |

Enter through `MON` at READY. A cooperative software trap or fault handler could later supply a guest register frame. The proposed monitor cannot inspect a running peer's private register file, stop an arbitrary game with a global key or peek at host debugger state. Those would need a separate architecture decision. Reserve monitor scratch and stack before accepting binary transfers. Refuse addresses that wrap, overlap live workspace or reach protected regions.

## Drivers

Use small ROM routines for the built-in disk, input, display and sound. FuryLink enumeration reads device identities and capabilities. A game or utility that uses an expansion ships the matching register-level routines linked into its executable. The Mac Hardware menu attaches an emulated device. The guest discovers and operates it. No resident driver loader or background device manager is needed.

## Suggested implementation order

1. Prove prompt editing, cursor timing, media changes and the error cue with native keyboard and disk tests. Preserve the approved three-chord startup sound.
2. Freeze FuryFS paths, allocation, directory records, error codes and file handles. Boot a multi-file disk, navigate nested directories and run a non-boot executable through the existing validated loader. Keep direct DMA for payloads.
3. Add writes. Test creating, copying, renaming and deleting files and directories across a real unmount and remount. Cover cancellation, read-only media, full disk, corrupted chains and disk replacement during confirmation.
4. Add the ROM monitor within the 32 KiB budget. Verify disassembly against FuryASM and protect the monitor's own memory. Defer general-purpose applications and extra utilities.
