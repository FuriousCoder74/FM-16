"""Indexed Prism artwork packers. Offsets are relative to VRAM."""

import math
import struct


def matrix(angle=0, pivot=15.5, shift=0):
    c, s = math.cos(angle), math.sin(angle)
    return struct.pack(
        "<6i",
        *(
            round(v * 65536)
            for v in (c, s, pivot * (1 - c - s) + shift, -s, c, pivot * (1 + s - c))
        )
    )


def raster(base, color, index, phase, unstable):
    rows = bytearray()
    for y in range(200):
        dx = (
            round(2 * math.sin(y * 0.32 + phase * math.pi / 4))
            if unstable and 42 <= y < 104
            else 0
        )
        addr = base + (dx + 2) * 24
        rows.extend(
            struct.pack(
                "<4H",
                256 + index,
                color(y, phase),
                (512 + (addr >> 16)) if dx else 0,
                addr & 65535,
            )
            * 2
        )
    return rows


class Tiles:
    def __init__(self):
        self.art = bytearray()
        self.index = {}

    def pack(self, image):
        entries = bytearray()
        for y in range(0, image.height, 16):
            for x in range(0, image.width, 16):
                cell = image.crop((x, y, x + 16, y + 16)).tobytes()
                if cell not in self.index:
                    self.index[cell] = len(self.index)
                    self.art.extend(cell)
                entries.extend(struct.pack("<HH", self.index[cell], 0))
        return entries
