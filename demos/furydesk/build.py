"""Pack native FuryDesk code, artwork and Prism source rectangles into BOOT.EXE."""

from pathlib import Path
from struct import pack, pack_into
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "sdk"))
import boot
import disk
import furyasm
from outputs import check_outputs, write_output

# Leave the 65 monitor colors intact during the first flip.
(
    INK,
    BLUE,
    FACE,
    LIGHT,
    EDGE,
    PAPER,
    WHITE,
    TEAL,
    ICE,
    GOLD,
    RED,
    SKY,
    MINT,
    ORANGE,
    GREEN,
    LILAC,
) = range(65, 81)
COLORS = (
    0x101A34,
    0x20355A,
    0xCED6DA,
    0xFFFCEC,
    0x788DA0,
    0xF4F3E8,
    0xFFFFFF,
    0x00606C,
    0x72F6DD,
    0xFFC351,
    0xF25A41,
    0x4986D8,
    0x449499,
    0xFF9333,
    0x13BC94,
    0x9087CE,
)
FONT = {
    c: bytes.fromhex(rows)
    for c, rows in (s.split() for s in (HERE / "font.txt").read_text().splitlines())
}
FONT[" "] = b""
PHYSICAL = ["DISK", "LINK1", "LINK2", "LINK3", "LINK4"]


class Tile:
    def __init__(self, w, h, fill=0):
        self.w, self.h = w, h
        self.data = bytearray([fill]) * (w * h)

    def rect(self, x, y, w, h, color):
        assert 0 <= x <= self.w - w and 0 <= y <= self.h - h
        for row in range(y, y + h):
            start = row * self.w + x
            self.data[start : start + w] = bytes([color]) * w

    def bevel(self, x, y, w, h):
        for inset, color in enumerate((INK, EDGE, FACE)):
            self.rect(x + inset, y + inset, w - 2 * inset, h - 2 * inset, color)
        self.rect(x + 1, y + 1, w - 3, 1, LIGHT)
        self.rect(x + 1, y + 1, 1, h - 3, LIGHT)

    def text(self, x, y, string, color=INK, bold=False):
        for c in string:
            for j, bits in enumerate(FONT[c]):
                for i in range(5):
                    if bits & (16 >> i):
                        self.rect(x + i, y + j, 1 + bold, 1, color)
            x += 6 + bold

    def mark(self, x, y):
        for i, color in enumerate((RED, ORANGE, GOLD, GREEN, SKY, LILAC)):
            for j in range(11):
                self.rect(x + 3 * i + (10 - j) // 2, y + j, 3, 1, color)


def backdrop():
    page = Tile(640, 400)
    page.data = bytearray((HERE / "coast.img").read_bytes())
    assert len(page.data) == 640 * 400 and max(page.data) < 47
    page.data = page.data.translate(bytes((i + 81) % 256 for i in range(256)))
    page.rect(0, 0, 640, 21, INK)
    page.rect(0, 0, 640, 19, PAPER)
    page.rect(0, 0, 640, 1, WHITE)
    page.rect(0, 18, 640, 1, EDGE)
    page.mark(8, 4)
    for x, name in [
        (37, "FuryDesk"),
        (115, "Drives"),
        (180, "About"),
        (240, "Window"),
        (303, "Files"),
        (354, "Terminal"),
        (442, "Quit"),
        (508, "Prefs"),
    ]:
        page.text(x, 6, name, BLUE if x == 508 else INK, True)
    for x in (101, 495, 555):
        page.rect(x, 3, 1, 13, EDGE)
        page.rect(x + 1, 3, 1, 13, WHITE)
    return page.data


def icon(hard):
    t = Tile(32, 24)
    if hard:
        for j in range(12):
            left = 5 - j // 2
            t.rect(left, j + 1, 32 - 2 * left, 1, INK)
            if j:
                t.rect(left + 1, j + 1, 30 - 2 * left, 1, FACE)
        t.rect(6, 2, 20, 1, WHITE)
        for y in range(5, 12, 2):
            t.rect(11, y, 10, 1, EDGE)
        t.bevel(0, 12, 32, 11)
        t.rect(4, 16, 17, 2, INK)
        t.rect(24, 16, 4, 3, INK)
        t.rect(25, 16, 2, 2, ICE)
    else:
        t.rect(4, 0, 24, 24, INK)
        t.rect(5, 1, 22, 22, SKY)
        t.rect(9, 0, 14, 10, INK)
        t.rect(10, 1, 12, 8, FACE)
        t.rect(17, 2, 3, 6, BLUE)
        t.rect(7, 12, 18, 12, INK)
        t.rect(8, 13, 16, 10, LIGHT)
        t.rect(8, 13, 16, 3, RED)
        t.rect(10, 18, 11, 1, EDGE)
        t.rect(10, 20, 8, 1, EDGE)
    return t


def window_tiles():
    # Repeat the 64-pixel horizontal strips and crop the final segment.
    # The front and back groups use the same order for title selection.
    for state, color, line, pen in [("front", TEAL, MINT, WHITE), ("back", FACE, EDGE, BLUE)]:
        bar = Tile(64, 20, INK)
        bar.rect(0, 1, 64, 1, LIGHT)
        bar.rect(0, 2, 64, 1, FACE)
        bar.rect(0, 3, 64, 15, color)
        for j in range(4):
            bar.rect(0, 6 + j * 3, 64, 1, line)
        bar.rect(0, 19, 64, 1, FACE)
        yield "bar_" + state, bar
        for key, text in [
            ("drive", "Drive information"),
            ("about", "About FuryDesk"),
            *((f"terminal_{i}", f"Terminal {i+1}") for i in range(4)),
            *((f"folder_{i}", name) for i, name in enumerate(PHYSICAL)),
        ]:
            t = Tile(len(text) * 7 + 16, 15, color)
            t.text(8, 4, text, pen, True)
            yield key + "_" + state, t
        close = Tile(20, 20)
        close.bevel(4, 4, 13, 13)
        close.rect(8, 8, 5, 5, RED if state == "front" else BLUE)
        yield "close_" + state, close

    end = Tile(20, 20)
    end.bevel(3, 4, 14, 13)
    end.rect(6, 7, 6, 5, INK)
    end.rect(7, 8, 4, 3, LIGHT)
    end.rect(9, 10, 6, 5, INK)
    end.rect(10, 11, 4, 3, LIGHT)
    yield "depth_tile", end

    for name, colors in [
        ("left_edge", (INK, LIGHT, FACE, INK)),
        ("right_edge", (INK, FACE, EDGE, INK)),
    ]:
        t = Tile(4, 400)
        for x, color in enumerate(colors):
            t.rect(x, 0, 1, 400, color)
        yield name, t
    t = Tile(64, 22, FACE)
    for y, color in [(0, INK), (1, LIGHT), (20, EDGE), (21, INK)]:
        t.rect(0, y, 64, 1, color)
    yield "bottom_edge", t
    for name, w, h in [("shadow_side", 4, 400), ("shadow_bottom", 64, 4)]:
        t = Tile(w, h)
        for j in range(h):
            for i in range(j % 2, w, 2):
                t.rect(i, j, 1, 1, INK)
        yield name, t

    grip = Tile(16, 16)
    grip.bevel(0, 0, 16, 16)
    for i in range(3):
        for j in range(9 - 3 * i):
            grip.rect(4 + 3 * i + j, 12 - j, 1, 1, BLUE)
    yield "grip_tile", grip
    for name, text in [
        ("drive_keys", "Tab  Drive    Open        R  Refresh    Esc  Close"),
        ("about_keys", "W  Next window          Esc  Close"),
    ]:
        t = Tile(6 * len(text), 8)
        t.text(0, 0, text, BLUE)
        yield name, t

    labels = Tile(60, 58)
    labels.rect(0, 0, 1, 58, EDGE)
    labels.rect(1, 0, 1, 58, WHITE)
    for i, name in enumerate(("Volume", "Drive", "Access")):
        labels.text(12, 3 + 23 * i, name, TEAL, True)
    yield "drive_labels", labels

    # A small wordmark and two text lines, independent of the window size.
    logo = Tile(82, 11)
    logo.mark(0, 0)
    logo.text(26, 2, "FuryDesk", WHITE, True)
    t = Tile(266, 70)
    for i, pixel in enumerate(logo.data):
        if pixel:
            t.rect(2 * (i % logo.w), 2 * (i // logo.w), 2, 2, pixel)
    t.text(178, 12, "0.7", GOLD, True)
    t.text(0, 39, "FM-16   /   FuryOS 2.1   /   Prism mode 4", ICE)
    t.text(0, 57, "640 x 400 pixels    256 colors    60 Hz", WHITE)
    yield "about_content", t

    selected = Tile(58, 17, TEAL)
    selected.text(8, 5, "Window", WHITE, True)
    yield "selected_menu", selected
    menu = Tile(184, 86)
    menu.bevel(0, 0, 184, 86)
    menu.rect(2, 2, 180, 82, PAPER)
    menu.rect(6, 42, 172, 1, EDGE)
    for j, (name, key) in enumerate(
        [
            ("Drive information", "D"),
            ("About FuryDesk", "A"),
            ("Next window", "W"),
            ("Reset layout", "L"),
        ]
    ):
        y = 9 + 20 * j
        menu.text(21, y, name)
        menu.text(164, y, key, TEAL, True)
    yield "window_menu", menu
    row = Tile(184, 22, PAPER)
    row.data[: 19 * 184] = menu.data[20 * 184 : 39 * 184]
    row.rect(2, 0, 180, 19, PAPER)
    row.data[19 * 184 :] = menu.data[-3 * 184 :]
    yield "menu_folder", row
    yield "focus_mark", Tile(6, 6, TEAL)
    yield "open_mark", Tile(6, 6, EDGE)
    # Prism XOR toggles between normal and contrasting palette banks.
    yield "outline_mask", Tile(640, 2, 128)


def browser_tiles():
    # The drawer, folded page, spectrum application and landscape share
    # a 32 x 24 canvas with the drive icons.
    t = Tile(32, 24)
    t.rect(2, 1, 12, 6, INK)
    t.rect(2, 4, 28, 18, INK)
    t.rect(3, 2, 10, 4, GOLD)
    t.rect(3, 5, 26, 15, ORANGE)
    t.rect(5, 7, 22, 5, BLUE)
    t.rect(6, 8, 20, 4, WHITE)
    for y in range(12):
        x = 3 - y // 4
        t.rect(x, 11 + y, 29, 1, INK)
        if 0 < y < 11:
            t.rect(x + 1, 11 + y, 27, 1, LIGHT if y == 1 else GOLD if y < 10 else ORANGE)
    yield "art_folder", t

    t = Tile(32, 24)
    t.rect(7, 0, 18, 24, INK)
    t.rect(8, 1, 16, 22, WHITE)
    for j in range(6):
        t.rect(18 + j, j, 7 - j, 1, 0)
        t.rect(18, j, 1 + j, 1, INK)
        if j > 1:
            t.rect(19, j, j - 1, 1, FACE)
    t.rect(18, 6, 7, 1, INK)
    t.rect(10, 4, 6, 2, MINT)
    for j in range(4):
        t.rect(10, 10 + 3 * j, 9 if j == 3 else 12, 1, BLUE)
    yield "art_file", t

    for name in ("app", "image"):
        t = Tile(32, 24)
        t.bevel(1, 1, 30, 22)
        t.rect(4, 4, 24, 16, INK)
        if name == "app":
            t.mark(5, 6)
        else:
            t.rect(5, 5, 22, 14, SKY)
            t.rect(9, 7, 4, 4, GOLD)
            for j in range(9):
                t.rect(18 - j, 10 + j, 2 * j + 1, 1, BLUE)
                if j < 6:
                    t.rect(10 - j, 13 + j, 2 * j + 2, 1, GREEN)
        yield "art_" + name, t

    for name, label in (
        ("folder", "Folder"),
        ("file", "File"),
        ("app", "Program"),
        ("image", "Image"),
    ):
        t = Tile(len(label) * 6, 8)
        t.text(0, 0, label, TEAL)
        yield "kind_" + name, t

    for name, label in (("parent", "< Parent"), ("prev", "< Prev"), ("next", "Next >")):
        for state, color in [("on", BLUE), ("off", EDGE)]:
            t = Tile(8 + 6 * len(label), 16)
            t.bevel(0, 0, t.w, t.h)
            t.text(4, 4, label, color)
            yield name + "_" + state, t
    for state, label in (("grid", "List"), ("list", "Icons")):
        t = Tile(44, 16)
        t.bevel(0, 0, t.w, t.h)
        t.text(22 - 3 * len(label), 4, label, TEAL)
        yield "view_" + state, t

    for name, label in [
        ("reading", "Reading folder..."),
        ("changed", "Disk changed. Reopen the drive to browse."),
        ("retry", "Cannot read folder. Click here or press R to retry."),
        ("blank", "Empty folder"),
        ("long", "Path exceeds 127 characters"),
        ("dots", ".../"),
        ("bytes", "bytes"),
        ("locked", "Read only"),
        ("open", "Return to open"),
    ]:
        t = Tile(6 * len(label), 8)
        t.text(0, 0, label, BLUE)
        yield "msg_" + name, t


def terminal_tiles():
    here = Tile(92, 16)
    here.bevel(0, 0, 92, 16)
    here.text(7, 4, "Terminal here", TEAL)
    yield "terminal_here", here
    for i in range(4):
        tile = Tile(60, 8)
        tile.text(0, 0, f"Terminal {i+1}")
        yield f"menu_term_{i}", tile
    controls = Tile(210, 16)
    for x, w, label in [
        (0, 48, "Older"),
        (52, 48, "Newer"),
        (106, 24, "<"),
        (134, 24, ">"),
        (164, 46, "Live"),
    ]:
        controls.bevel(x, 0, w, 16)
        controls.text(x + w // 2 - 3 * len(label), 4, label, BLUE)
    yield "term_controls", controls
    pager = Tile(108, 16)
    for x, w, label in [(0, 56, "More"), (60, 48, "Stop")]:
        pager.bevel(x, 0, w, 16)
        pager.text(x + w // 2 - 3 * len(label), 4, label, TEAL)
    yield "term_paging", pager
    for name, label in [
        ("windows", "Eight windows open. Close a window first."),
        ("terms", "Four terminals open. Close a terminal first."),
        ("input", "Line full. Edit the command before pressing Return."),
    ]:
        tile = Tile(390, 17, INK)
        tile.text(8, 5, label, GOLD)
        yield "limit_" + name, tile


def file_tiles():
    for label, color in (("RO", GOLD), ("RW", ICE)):
        tile = Tile(22, 14, INK)
        tile.text(5, 3, label, color, True)
        yield "access_" + label, tile
    # Buttons share the same raised edges as the navigation controls.
    for name, width, label in [
        ("actions_tile", 64, "Actions"),
        ("cancel_tile", 60, "Cancel"),
        ("review_tile", 80, "Review"),
        ("create_tile", 80, "Create"),
        ("rename_tile", 80, "Rename"),
        ("copy_tile", 80, "Copy here"),
        ("delete_tile", 80, "Delete"),
        ("launch_tile", 80, ""),
    ]:
        tile = Tile(width, 16)
        tile.bevel(0, 0, width, 16)
        tile.text(width // 2 - 3 * len(label), 4, label, TEAL if name != "delete_tile" else RED)
        yield name, tile
    for label, key in zip(("Copy", "Paste", "New dir", "Rename", "Delete"), "CBMEX"):
        tile = Tile(64, 16)
        tile.bevel(0, 0, 64, 16)
        tile.text(5, 4, label, BLUE if label != "Delete" else RED)
        tile.text(52, 4, key, TEAL, True)
        yield "tool_" + label.split()[0], tile
    for label in ("New folder", "Rename", "Copy file", "Delete file"):
        tile = Tile(80, 8)
        tile.text(0, 0, label, GOLD, True)
        yield "heading_" + label.split()[0], tile
    ghost = Tile(40, 30)
    for x in range(0, 40, 6):
        for y in (0, 29):
            ghost.rect(x, y, 3, 1, TEAL)
    for y in range(3, 28, 6):
        for x in (0, 39):
            ghost.rect(x, y, 1, 3, TEAL)
    ghost.rect(12, 4, 16, 22, TEAL)
    ghost.rect(13, 5, 14, 20, WHITE)
    for y in range(9, 22, 4):
        ghost.rect(16, y, 8, 1, TEAL)
    yield "copy_ghost", ghost
    tile = Tile(390, 17, INK)
    tile.text(8, 5, "File selected. Open a destination and choose Paste (B).", GOLD)
    yield "limit_clip", tile


def assets():
    yield from file_tiles()
    yield from terminal_tiles()
    yield from browser_tiles()
    yield from window_tiles()
    # Consecutive descriptors for the five physical names and for ASCII.
    yield "floppy_icon", icon(False)
    yield "hard_icon", icon(True)
    focus = Tile(42, 32, ICE)
    focus.rect(1, 1, 40, 30, TEAL)
    yield "focus_tile", focus
    for name, label in [
        ("empty", "No disk"),
        ("untitled", "Untitled"),
        ("failed", "Read error"),
        ("invalid", "Invalid header"),
        ("protected", "Read only"),
        ("writable", "Writable"),
        ("absent", "-"),
        ("duplicate", "Duplicate label"),
        ("f32_type", "F32   /   32 MiB"),
        ("hd_type", "HD-256   /   256 MiB"),
    ]:
        t = Tile(6 * len(label), 8)
        t.text(0, 0, label, BLUE)
        yield "msg_" + name, t
    for i, name in enumerate(PHYSICAL):
        t = Tile(42, 8)
        t.text(0, 0, name + ":/", INK)
        yield "path_" + str(i), t
    for i, name in enumerate(PHYSICAL + ["Empty", "Error"]):
        t = Tile(42, 13, INK)
        t.text(21 - len(name) * 3, 3, name, WHITE)
        yield "caption_" + str(i), t
    for length in range(1, 13):
        yield "name_" + str(length), Tile(8 + 6 * length, 13, INK)
    for prefix, color in [("glyph_", INK), ("white_", WHITE), ("mint_", ICE), ("amber_", GOLD)]:
        for i in range(32, 127):
            t = Tile(6, 8)
            t.text(0, 0, chr(i), color)
            yield prefix + str(i), t


def rgb565(rgb):
    r, g, b = rgb >> 16, rgb >> 8 & 255, rgb & 255
    return (round(r * 31 / 255) << 11) | (round(g * 63 / 255) << 5) | round(b * 31 / 255)


def channels(color):
    return (color >> 11, (color >> 6) & 31, color & 31)


def palettes():
    # The wallpaper uses 40 inks. Reserve seven fixed colors for the swatches
    # so the choices remain recognizable during a live palette change.
    assert max((HERE / "coast.img").read_bytes()) < 40
    source = (HERE / "coast.pal").read_bytes()
    colors = [int.from_bytes(source[i : i + 2], "little") for i in range(0, 80, 2)]
    swatches = [0x19355B, 0x318AA5, 0x97DBF0, 0x5B4489, 0xDA97CA, 0xA23A45, 0xFFCB82]
    for accent, gradient in [
        (COLORS[TEAL - INK], []),
        (0x584588, [0x141736, 0x44347A, 0x986CB6, 0x77D7C1, 0xFFF5DE]),
        (0x943F34, [0x221836, 0x7F324A, 0xE56340, 0xFFBE66, 0xFFF9DA]),
    ]:
        ui = list(COLORS)
        ui[TEAL - INK] = accent
        wallpaper = list(colors)
        if gradient:
            stops = [channels(rgb565(rgb)) for rgb in gradient]
            for i, color in enumerate(colors):
                r, g, b = channels(color)
                step, f = divmod(3 * r + 6 * g + b, 78)
                r, g, b = [
                    round((a * (78 - f) + b * f) / 78) for a, b in zip(stops[step], stops[step + 1])
                ]
                wallpaper[i] = (r << 11) | (g << 6) | ((g >> 4) << 5) | b
        inks = [0] * 65 + list(map(rgb565, ui)) + wallpaper + list(map(rgb565, swatches))
        bank = pack("<128H", *inks)
        yield bank + bytes(b ^ 255 for b in bank)


def pref_tiles(themes):
    tile = Tile(176, 14, TEAL)
    tile.mark(0, 2)
    tile.text(32, 4, "Desktop preferences", WHITE, True)
    yield "prefs_title", tile
    page = backdrop()
    for name, palette in zip(("Coast", "Aurora", "Ember"), themes):

        def color(index):
            return channels(int.from_bytes(palette[2 * index : 2 * index + 2], "little"))

        fixed = [i for i in range(65, 81) if i != TEAL] + list(range(121, 128))
        nearest = [
            min(fixed, key=lambda j: sum((a - b) ** 2 for a, b in zip(color(i), color(j))))
            for i in range(121)
        ]
        tile = Tile(108, 48)
        for y in range(tile.h):
            for x in range(tile.w):
                tile.data[y * tile.w + x] = nearest[
                    page[(21 + y * 379 // tile.h) * 640 + x * 640 // tile.w]
                ]
        yield "swatch_" + name, tile
    for name in ("Cancel", "Use", "Save"):
        tile = Tile(80, 20)
        tile.bevel(0, 0, 80, 20)
        tile.text(40 - len(name) * 7 // 2, 6, name, TEAL if name == "Save" else BLUE, True)
        yield "prefs_" + name + "_tile", tile
    tile = Tile(80, 20, FACE)
    tile.text(26, 6, "Save", EDGE, True)
    yield "prefs_Locked_tile", tile


def build(output):
    themes = list(palettes())
    palette, aurora, ember = themes

    # Runtime locates any destination pixel with a scanline lookup and one add.
    table = bytearray().join(pack("<I", y * 640) for y in range(400))
    atlas = bytearray()
    constants = [
        f".equ paper_color,{PAPER}",
        f".equ ink_color,{INK}",
        f".equ gold_color,{GOLD}",
        f".equ face_color,{FACE}",
        f".equ ice_color,{ICE}",
        f".equ teal_color,{TEAL}",
    ]
    for name, t in assets():
        constants.append(f".equ {name},{0x2000 + len(table)}")
        table.extend(pack("<IHH", 0xC0000 + len(atlas), t.w, t.h))
        atlas.extend(t.data)
    # Reserve up to 38 KiB at F0000 for the command list.
    panel = bytearray()
    for name, t in pref_tiles(themes):
        constants.append(f".equ {name},{0x2000 + len(table)}")
        table.extend(pack("<IHH", 0xFA000 + len(panel), t.w, t.h))
        panel.extend(t.data)
    assert len(panel) <= 0x6000
    assert len(atlas) <= 0x30000 and len(table) <= 0x1800
    with tempfile.TemporaryDirectory() as tmp:
        src = Path(tmp) / "desk.asm"
        constants.append(f'.include {str(HERE / "main.asm")!r}')
        src.write_text("\n".join(constants), encoding="utf-8")
        code = furyasm.assemble(src)[0]
    assert len(code["DRAM"]) <= 0x6800
    exe = boot.pack_segments(
        [
            ("PRAM", 0, code["PRAM"]),
            ("DRAM", 0, code["DRAM"][:0x1000]),
            ("DRAM", 0x1000, palette),
            ("DRAM", 0x2000, table),
            ("DRAM", 0x5C00, aurora + ember + code["DRAM"][0x6000:]),
            ("VRAM", 0x80000, backdrop()),
            ("VRAM", 0xC0000, atlas),
            ("VRAM", 0xFA000, panel),
        ],
        stack=0x13F000,
        version=2,
    )
    targets = [output / "FuryDesk.exe", output / "FuryDesk.f32"]
    check_outputs(targets, set())
    guide = HERE / "GUIDE.TXT"
    floppy = disk.build(exe, [], set(), raw=[f"GUIDE.TXT={guide}"])
    for path, data in zip(targets, (exe, floppy)):
        write_output(path, data, set())


if __name__ == "__main__":
    build(Path(sys.argv[1]))
