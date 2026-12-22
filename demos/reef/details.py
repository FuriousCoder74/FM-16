"""Shared art in VRAM bank 15. The native sprite driver uses the offsets below."""

from math import atan2, cos, hypot, pi, sin
import random
import struct

from PIL import Image, ImageDraw


def foam():
    # A pair of divergent streams uses the same downstream heading samples.
    # The outer segment starts 26 pixels after the first. Keep the phase
    # continuous between the two and let the foam dissipate toward the end.
    data = bytearray()
    for heading in range(8):
        a = heading * pi / 8
        for segment in range(2):
            for phase in range(4):
                im = Image.new("L", (32, 32))
                pen = ImageDraw.Draw(im)
                rng = random.Random(712)
                for j in range(80):
                    t = (j * 0.65 + phase * 3.25) % 52
                    side = rng.gauss(0, 1) * (1.0 + t / 20) + sin(j * 0.5 + phase)
                    radius = rng.random()
                    colour = rng.choice([2, 3, 4, 6, 7])
                    if int(t / 26) != segment or radius < t / 86:
                        continue
                    u = t - 13 - 26 * segment
                    x = 15.5 + u * cos(a) - side * sin(a)
                    y = 15.5 + u * sin(a) + side * cos(a)
                    pen.line(
                        (round(x), round(y), round(x + 2 * cos(a)), round(y + 2 * sin(a))),
                        max(1, colour - int(t / 15)),
                        width=1 + (t < 22 and radius > 0.72),
                    )
                raw = im.tobytes()
                data += bytes((x << 4) | y for x, y in zip(raw[::2], raw[1::2]))
    return data


def dial():
    # A neutral face plus sparse green tile replacements for 24 layouts.
    # The assembly blitter reads a byte offset for each replacement list.
    tiles = {}
    data = bytearray(64)
    for variant in range(-1, 24):
        window = 2 + variant // 8
        center = 4 * (variant % 8)
        if variant >= 0:
            struct.pack_into("<H", data, variant * 2, len(data))
        im = Image.new("L", (144, 144), 1)
        for y in range(144):
            for x in range(144):
                u, v = x - 71.5, y - 71.5
                r = hypot(u, v)
                if not 53 <= r < 71:
                    continue
                angle = atan2(u, v) * 32 / pi
                green = variant >= 0 and abs((angle - center + 16) % 32 - 16) < window + 0.5
                c = 1
                if 58 <= r < 68:
                    c = (15 if r < 66 else 7) if green else (3 if r < 66 else 5)
                    if not green and abs(angle - round(angle)) < 0.075 and r < 61:
                        c = 2
                elif 69 <= r < 70:
                    c = 4
                elif 55 <= r < 57 and abs(angle - round(angle / 4) * 4) < 0.14:
                    c = 8
                im.putpixel((x, y), c)
        for y in range(0, 144, 8):
            for x in range(0, 144, 8):
                t = im.crop((x, y, x + 8, y + 8)).tobytes()
                tile = (15 * 65536 + 34816 - 36864) // 64 + tiles.setdefault(t, len(tiles))
                index = y // 8 * 18 + x // 8
                if variant < 0:
                    data += struct.pack("<H", tile)
                elif tile != struct.unpack_from("<H", data, 64 + 2 * index)[0]:
                    data += struct.pack("<HH", 16384 + (14 + y // 8) * 320 + (31 + x // 8) * 4, tile)
        if variant >= 0:
            data += bytes(2)
    return b"".join(tiles), data


def bank():
    data = foam()
    assert len(data) == 32768
    dot = Image.new("L", (16, 16))
    d = ImageDraw.Draw(dot)
    d.ellipse((0, 0, 15, 15), fill=1)
    d.ellipse((2, 2, 13, 13), fill=10, outline=7)
    d.ellipse((3, 3, 11, 11), fill=9)
    d.ellipse((5, 4, 8, 7), fill=7)
    data += dot.tobytes().ljust(1024, b"\0")
    icon = Image.new("L", (32, 32))
    d = ImageDraw.Draw(icon)
    d.ellipse((1, 1, 30, 30), fill=1, outline=9, width=2)
    d.ellipse((12, 5, 19, 12), outline=7, width=2)
    d.rectangle((15, 11, 16, 24), fill=7)
    d.line((10, 14, 21, 14), 7, 2)
    d.line((7, 18, 11, 23, 16, 25, 21, 23, 25, 18), 7, 2)
    d.polygon([(6, 17), (12, 18), (7, 22)], 7)
    d.polygon([(25, 17), (19, 18), (24, 22)], 7)
    data += icon.tobytes()
    data += dial()[0]
    assert len(data) <= 65536
    return data.ljust(65536, b"\0")
