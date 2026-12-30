"""Indexed artwork and shared 6x8 type for native FuryDesk controls."""

from pathlib import Path

HERE = Path(__file__).resolve().parent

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


def glyphs():
    for prefix, color in [("glyph_", INK), ("white_", WHITE), ("mint_", ICE), ("amber_", GOLD)]:
        for i in range(32, 127):
            t = Tile(6, 8)
            t.text(0, 0, chr(i), color)
            yield prefix + str(i), t


def rgb565(rgb):
    r, g, b = rgb >> 16, rgb >> 8 & 255, rgb & 255
    return (round(r * 31 / 255) << 11) | (round(g * 63 / 255) << 5) | round(b * 31 / 255)
