# FuryDesk SDK 0.9

Build a single-tasking FM-16 application with buttons, text and indexed artwork. The generated FM16 v2 executable contains the application, input loop, controls, renderer and assets. It runs directly on FuryOS 2.1. It needs no resident desktop and makes no private ROM calls.

## Run the example

Use Python 3.9 or later. From the root of the extracted `FuryDeskSDK.zip` or the source tree, choose a fresh output directory.

```sh
mkdir calc-build
python3 demos/deskcalc/build.py calc-build
```

Boot `calc-build/DeskCalc.f32` in the internal drive, or add `calc-build/DeskCalc.exe` to a working HD with the full FurySDK disk tools. Try `255*16` and Return. Decimal 4080, hex 0FF0 and the same 16 bits appear together. Esc exits to READY or returns to the desktop that launched it.

The calculator works on unsigned 16-bit words. Operations run left to right, results wrap modulo 65,536 and integer division rounds down. A zero divisor displays an error. The next digit starts fresh.

| Action | Keys |
|---|---|
| Decimal or hex input | N or H. A–F also enable hex |
| Arithmetic | `+` `-` `*` `/` and `=` or Return |
| AND, OR, XOR, NOT | `&` `\|` `^` `~` |
| Clear or erase a digit | K or Backspace |
| Focus and activate a button | Tab then Return |

## Make a client

Copy [the example](../../demos/deskcalc/build.py) and its sibling files to a new directory under `demos/`. Change the output names before building. The Python builder adds the local `sdk/` directory to the import path, loads the layout, statically assembles the guest and wraps the executable in an F32. The only build dependency is Python. The kit includes the subset of the assembler and disk tools used by this workflow.

```python
from furydesk import Button, application

groups = {"controls": [Button(280, 190, 80, 20, 27, "Close")]}
exe = application(HERE / "client.inc", groups)
```

A minimal `client.inc` implements four callbacks. This client treats any button activation as Close. The SDK consumes the callback result and owns the flip.

```asm
.section PRAM
app_init:
ret

app_draw:
ldi r6,controls&65535
jmp ui_draw

app_click:
ldi r6,controls&65535
call ui_hit
jmp handle

app_key:
ldi r6,controls&65535
call ui_key

handle:
test r0,r0
jz done
ldi r1,9
cmp r0,r1
ldi r0,1
jz done
ldi r0,2
done:
ret
```

### Callback contract

| Entry | Inputs | Required behavior |
|---|---|---|
| `app_init` | Widgets reset on standalone startup | Initialize all client state, including after a previous program |
| `app_key` | R0 key press | Return 0 for no change, 1 to redraw or 2 to close |
| `app_click` | R2 x and R3 y on a left-button press | Return the same action codes |
| `app_draw` | R8:R9 positioned at the next command | Paint from state and return with the updated command pointer |

R10:R11 addresses low DRAM at 0x100000 and R12:R13 addresses the system registers at 0xF20000. Preserve both pairs and balance the stack. R0–R7 are scratch. During painting, use R8:R9 only through the drawing helpers. The host owns input sampling, DMA, page submission and exit. Handlers run synchronously on Core 0. Keep them short. The supplied loop sleeps between inputs and presents the full panel on a back page. It has no timer or background task API.

In the full tree, FuryDesk provides its own adapter for the same [calculator source](../../demos/deskcalc/calculator.inc). It routes modal events ahead of the focused window, starts with a reset group and repaints both covered pages on dismissal. A built-in must call `ui_reset` when opening. Standalone clients use [standalone.inc](standalone.inc) instead. The two adapters use the same [widget code](widgets.inc) and [drawing code](canvas.inc).

### Button contract

`Button(x, y, width, height, key, label, face)` uses absolute 640 × 400 pixels. The first four arguments are positional (`x`, `y`, `w`, `h`). Choose FACE (default), TEAL or GOLD from `furydesk.art`. Supply a single character or integer key 1–479. Each group has unique keys. Tab (9) is reserved. Labels must be printable ASCII and fit inside the button. The builder rejects overlaps and off-screen controls. Left and top edges are inclusive, right and bottom exclusive.

- Set R6 to the low word of the group symbol before each call. `ui_draw` emits all controls. It expects a zero drawing origin. `ui_key` accepts R0, and `ui_hit` accepts R2 and R3. Both return a key code or zero. Tab returns 9 to request a repaint.
- Tab advances focus and wraps. Return activates the focused button. Without focus, Return uses its own binding. A successful activation clears focus. Client code handles key aliases and case folding.
- Store one key code at `[r10],ui_selected` for a gold selected face and one at `[r10],ui_disabled` for a button skipped by hit testing and focus. Zero clears either state. Call `ui_reset` before switching groups. One group can own focus at a time.
- The generated group contains 16-byte records with eight little-endian words for key, x, y, width, height, face, label offset and label length. A zero key terminates the group. The 0.9 source contract keeps the 0.8 layout. These tables live inside each executable. No control pointers or runtime addresses are stored in user preferences.

### Canvas and storage

Pass optional `(name, Tile)` pairs to `application` as the third argument. A tile contains indexed pixels in row order. Index zero is transparent when stamped. The kit supplies palette indices 65–80, ASCII glyphs and scanline offsets. Keep custom drawing inside the page. The low-level routines do not clip.

| Routine | Inputs |
|---|---|
| `fill_area` | R0 color, R2 x, R3 y, R4 width, R5 height |
| `stamp` | R0 generated tile descriptor, R2 x, R3 y |
| `draw_text` | R6 low DRAM string offset, R0 character limit, R1 glyph bank, R2 x, R3 y. Stops at NUL, advances R2 by six pixels per character |

The glyph banks begin at `glyph_32`, `white_32`, `mint_32` and `amber_32`. Store literals with `.section DRAM` and `.org 0x106000` through 0x1063FF, then switch back to `.section PRAM`. The button tables occupy 0x106400–0x1067FF. The command buffer starts at 0x106800. The standalone client can use offsets 0x5380–0x53FF for small mutable state and bank 17 for larger buffers. Initialize these explicitly. The ROM owns bank 18 for file I/O. The stack descends from 0x13F000.

Prism mode 4 uses VRAM pages at 0 and 0x40000, a tile atlas at 0xC0000 and the command list at 0xF0000. DMA 2 uploads the list. DMA 1 stays available to FuryOS. The 0.9 API covers static single-panel applications. Movable windows, terminal sessions, file operations and preferences belong to the desktop.
