# Splashdown on the FM-16

![The native title screen](splashdown.png)

## Start a game

1. Copy `build/Splashdown.f32` outside `build/` to protect your saves.
   In `build/FM-16.app`, choose **Disk → Mount FuryDisk…**, select your
   copy and enable **Allow guest writes to this image**.
2. Press **Command-R**. After the memory check and disk load, use
   **1**, **2** or **3**. You can also use the up and down arrows and Return.
3. Choose **Play Splashdown**. Press Space when the continuation
   prompt appears. At `>` type `ABOUT` or `LOOK` and press Return.
   Backspace removes the last character. `HELP` opens the story's hints.
4. Use `SAVE` before leaving. **Esc** immediately returns to the
   title and discards unsaved progress. `QUIT` asks for confirmation.
   **Exit** on the title returns to FuryOS. `RUN` starts the application
   again without another memory check.

On a later visit, choose **Disk → Mount FuryDisk…** and select the same
copy. Enable **Allow guest writes** if you want to save. Restart,
choose Play, advance to the first prompt and type `RESTORE`.

## Commands and files

| Command | Action |
|---|---|
| `SAVE` | Press a digit from 1 through 4 to replace that slot. Any other key cancels. Wait for `Ok.` before ejecting. |
| `RESTORE` | Pick a slot on the mounted disk. Loading also works on read-only media. An empty or damaged slot can fail without replacing the current position. |
| `UNDO` | Return to the previous turn using the in-memory snapshot, when available. |
| `RESTART` | Follow the story's confirmation prompt to begin again. Saved slots remain on disk. |
| `SCRIPT` / `UNSCRIPT` | Start or stop a transcript on writable media. Extract `SCRIPT.TXT` after unmounting. Read up to the first zero byte. The session buffer holds 65,535 bytes and starts over on a fresh game. |
| `VERIFY` | Check the story against its original Z-machine checksum. |

Use **Command-E** to flush and unmount the disk before copying it or
opening it in FuryStudio. A save contains the story's mutable memory,
interpreter state, random seed and stack. The display is redrawn on
restore. The save format is local to this demo. Use the same disk
revision for restores. Back up a copy before replacing important slots.

## Read the manual

All ten pages include the PDF's original artwork, text, map and sample
transcript. A disk read can take a moment. Wait for the activity indicator.

| Key | Action |
|---|---|
| Up / Down | Scroll 40 pixels |
| Space | Advance about a screen with overlap, then continue to the next column or page |
| Left / Right | Move between pages. When enlarged, move across the two overlapping halves before changing page |
| Z | Toggle between the overview and enlarged text |
| Esc | Return to the title |

The copyright notice is near the bottom of page 2. Page 5 begins the
play instructions. On a long line in enlarged view, press Right to
read the other half at the same vertical position and Left to return.

## Build and verify

```sh
cmake --preset release
cmake --build --preset release --parallel 4
ctest --preset release -R splashdown_native --output-on-failure
build/fm16 build/furyos.bin 110000000 --disk build/Splashdown.f32 --frame build/title.ppm
```

The [guest source](../demos/splashdown/main.asm) implements the menu,
reader and a Version 5 interpreter for the supplied release 1 story.
The disk contains the unmodified story as `SPLASH.Z5` and the original
PDF as `ORIGINAL.PDF`. Preserve both files and the notices with the game.
Keep disk resources at their original offsets. The native interpreter
uses the supplied story's header, standard alphabet and memory layout.

The interpreter is an independent FuryASM implementation. Frotz served
as a comparison during development. The terminal provides an 80 × 25
monochrome display with bold and reverse video. The supported profile
does not include timed input, command-file playback or recording,
external sound resources, general Unicode rendering, color changes,
other story versions or Quetzal save interchange. The story's own
puzzles, scoring, messages and hints run from its bytecode.

The normal build uses `pages.zlib`, a compressed cache of the menu, font
and page rasters. The SDK validates the PDF revision and expands the
cache into raw resources at build time. To regenerate it after artwork
changes on macOS, run these commands from the repository root.

```sh
mkdir -p build/splashdown
swiftc -O -module-cache-path build/splashdown/cache \
  demos/splashdown/render.swift -o build/splashdown/render
build/splashdown/render demos/splashdown/Splashdown.pdf build/splashdown
python3 demos/splashdown/build.py build/splashdown --refresh
cmake --build --preset release --parallel 4
```

The [integration test](../tests/splashdown.cpp) boots the image, checks
the rendered tile map and drives the keyboard, hints, score, save
slots, transcript and manual. It boots a second machine with the saved
disk and verifies restore, damaged-slot handling and read-only behavior.
For instruction formats see the [Z-machine opcode table](https://inform-fiction.org/zmachine/standards/z1point1/sect14.html).
