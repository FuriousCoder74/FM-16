"""Indexed pixel artwork for Project Blackout. All geometry on the logical grid."""

import math
import random
from PIL import Image, ImageDraw
from prism3d.assets import letters, rgb
from prismfx.packing import Tiles, matrix, raster
import rooms

letters.update(
    {
        ":": "0036360000",
        ">": "0041221408",
        "<": "0814224100",
        "!": "00005f0000",
        "?": "0201590906",
        "+": "08083e0808",
        "%": "2313086462",
        "'": "0000030000",
        "=": "1414141414",
    }
)
# Permanent inks followed by steel, distant iron, sky and signal ramps.
colors = """000000 040812 0a1122 121d32 223253 364871 607398 899eb9
b6cbe3 e3f4ff ffffff 531126 a71b2b eb2330 ff5960 ffa1a1
071225 0c1b33 142946 223d5e 30547a 436c90 6586a9 86a8cc
afcbe7 d4eaff 402114 90401d df6515 ff9e12 ffd547 fff2ae
03101d 0b172c 11213e 182d4d 243959 304768 42587c 576d93
082437 064562 087593 00b9cb 12edfa 91ffff d8ffff ffffff
182241 232d51 2d3b60 394971 495b85 5d7195 738aab 93a8c2
4c102b 83213e e63244 ff6c36 ffa440 ffe878 ffffd2 ffffff""".split()
base = [tuple(bytes.fromhex(c)) for c in colors]


def palette(theme):
    result = []
    for i, (r, g, b) in enumerate(base):
        if 16 <= i <= 25 or 32 <= i <= 39 or 48 <= i <= 55:
            if theme == 1:
                r, g, b = g * 1.12, g * 0.79, b * 0.69
            if theme == 2:
                r, g, b = r * 0.6, g * 1.13, b * 0.89
            if theme == 3:
                if i >= 48:
                    r, g, b = g * 1.4, g * 0.59, b * 0.69
                elif i >= 32:
                    r, g, b = g * 0.92, g * 0.63, b * 0.86
                else:
                    r, g, b = g * 1.05, g * 0.82, b * 0.93
            if theme >= 5:
                # Bio-glass, molten brass, ultraviolet relay and reactor steel.
                tint = [
                    (0.48, 1.18, 0.95),
                    (1.52, 0.87, 0.47),
                    (1.07, 0.74, 1.27),
                    (1.42, 0.49, 0.64),
                ][theme - 5]
                r, g, b = g * tint[0], g * tint[1], b * tint[2]
            if theme == 4:
                r, g, b = r * 0.24, g * 0.23, b * 0.34
        result.append(rgb(*(min(255, v) for v in (r, g, b))))
    return result


def canvas(w, h):
    global im, d
    im = Image.new("L", (w, h))
    d = ImageDraw.Draw(im)
    return im


def box(x, y, w, h, c):
    if w > 0 and h > 0:
        d.rectangle((x, y, x + w - 1, y + h - 1), c)


def line(x, y, u, v, c, w=1):
    d.line((x, y, u, v), c, w)


def oval(x, y, r, c):
    d.ellipse((x - r, y - r, x + r, y + r), c)


def text(x, y, s, c, scale=1):
    for a in s:
        for u, b in enumerate(bytes.fromhex(letters.get(a, letters[" "]))):
            for v in range(7):
                if b >> v & 1:
                    box(x + u * scale, y + v * scale, scale, scale, c)
        x += 6 * scale


def panel(x, y, w, h, c):
    box(x, y, w, h, 1)
    box(x + 1, y + 1, w - 2, h - 2, c - 2)
    box(x + 1, y + 1, w - 3, h - 3, c)
    box(x + 1, y + 1, w - 2, 1, c + 2)
    box(x + 1, y + 1, 1, h - 2, c + 1)


def lamp(x, y, c=60):
    box(x - 3, y - 1, 7, 3, c - 3)
    box(x - 2, y, 5, 1, c)
    box(x - 1, y, 3, 1, c + 2)


def sky(sector):
    canvas(320, 64)
    rng = random.Random(892 + sector)
    for y in range(64):
        for x in range(320):
            im.putpixel((x, y), min(55, 48 + (y + rng.randrange(8)) // 9))
    for x in range(0, 320, 8):
        y = rng.randrange(17, 45)
        box(x, y, 8, 64, 49)
        if x % 5 == 0:
            box(x + 2, y - 11, 2, 12, 49)
            box(x + 2, y - 12, 2, 1, 59)
    for x in range(16, 320, 64):
        y = rng.randrange(3, 17)
        if sector == 1:  # lit glass towers
            box(x, y, 22, 64, 48)
            for j in range(y+2, 48, 4):
                for i in range(x+2, x+20, 4):
                    box(i, j, 2, 2, rng.choice([49, 51, 53]))
        elif sector == 2:  # furnace chimneys
            box(x, y, 9, 64, 48)
            box(x-1, y, 11, 3, 58)
            line(x, y+8, x+19, y-1, 51, 2)
        elif sector == 3:  # antenna dishes
            line(x, y+9, x, 58, 48, 3)
            for i in range(-13, 14):
                box(x+i, y+9-i*i//19, 1, 3, 48)
            line(x, y+8, x, y, 49)
            box(x-1, y, 3, 2, 59)
        elif sector == 4:  # cooling towers
            for j in range(48):
                r = 9 + (j-13)**2//60
                box(x-r, y+j, 2*r, 1, 48)
            box(x-12, y, 24, 2, 59)
    return im.tobytes()


def cone():
    # Tapered LUT lighting cone in the same bank.
    mask = Image.new("L", (96, 64))
    for y in range(64):
        for x in range(96):
            if abs(x - 12 - y * 0.79) < 3 + y * 0.44:
                mask.putpixel((x, y), 1 if abs(x - 12 - y * 0.79) < 2 + y * 0.35 else 2)
    return mask.tobytes()


def background(i):
    canvas(512, 192)
    rng = random.Random(17 + i)
    # Suspended tramway, distant pressure tanks and communication aerials.
    for x in range(0, 512, 8):
        y = 36 + i % 3 * 5
        box(x, y, 8, 1, 35)
        box(x, y + 4, 8, 1, 33)
        line(x, y, x + 5, y + 4, 34)
        box(x, y, 1, 5, 33)
    for x in range(6, 512, 96):
        y = rng.randrange(20, 36)
        for j in range(0, 18, 6):
            box(x + 12 + j, y - j // 3 - 3, 2, 8, 33)
        box(x + 20, y - 9, 1, 10, 33)
        lamp(x + 20, y - 9, 58)
        d.ellipse((x, y, x + 60, y + 14), 34)
        box(x, y + 7, 61, 60, 33)
        box(x + 3, y + 9, 7, 40, 34)
        box(x + 11, y + 9, 6, 40, 35)
        box(x + 18, y + 9, 12, 40, 34)
        box(x + 51, y + 9, 8, 40, 32)
        box(x, y + 5, 61, 4, 32)
        for j in range(4, 58, 4):
            box(x + j, y + 6, 3, 2, rng.choice([35, 36, 28, 29]))
        for k in range(4):
            box(x + 33 + 5 * k, y + 10, 1, 25, 34)
        for k in range(3):
            box(x + 2, y + 13 + k * 5, 11, 1, 33)
        text(x + 22, y + 13, "B-" + str(i + 1), 38)
        # Tension cables, steam vents and beacons
        line(x + 61, y + 24, x + 78, y - 4, 34)
        line(x + 91, y + 23, x + 78, y - 4, 34)
        box(x + 76, y - 4, 5, 40, 32)
        box(x + 77, y - 4, 1, 34, 36)
        for k in range(4):
            box(x + 74, y + k * 7, 9, 2, 34)
        lamp(x + 78, y - 4, 58)
    box(0, 62, 512, 128, 33)
    for x in range(0, 512, 64):
        panel(x, 68, 62, 112, 35)
        box(x + 5, 72, 52, 96, 33)
        for j in range(0, 48, 8):
            box(x + 6 + j, 74, 2, 90, 34)
        for y in (82, 114, 146):
            line(x, y, x + 31, y + 30, 32, 5)
            line(x + 31, y + 30, x + 62, y, 32, 5)
            line(x, y, x + 31, y + 30, 36)
            line(x + 31, y + 30, x + 62, y, 36)
        for y in (104, 160):
            panel(x, y, 64, 6, 36)
            lamp(x + 30, y + 4, 60 if i % 2 else 43)
        for j in range(3):
            u = x + 45 + j * 5
            box(u, 77, 5, 110, 32)
            box(u + 1, 77, 2, 110, 36)
        if i in (2, 4):
            for y in range(84, 160, 6):
                box(x + 8, y, 20, 4, 34)
                box(x + 9, y, 18, 1, 43 if i == 2 else 58)
    # Flanged header pipe
    for x in range(0, 512, 32):
        for j, c in enumerate(
            [32, 37, 38, 37, 36, 36, 35, 35, 35, 34, 34, 33, 33, 32, 32, 32]
        ):
            box(x, 54 + j, 32, 1, c)
        panel(x, 52, 7, 20, 35)
        for y in [55, 66]:
            box(x + 2, y, 2, 2, 38)
        if x % 128 == 0:
            for j in range(3):
                d.arc((x - 48, 30 + j * 3, x + 72, 76 + j * 3), 12, 168, 32, 2)
    # Striped maintenance ducts
    for x in range(0, 512, 32):
        for j in range(4):
            box(x + 8 + 6 * j, 71, 4, 3, 36)
            box(x + 8 + 6 * j, 72, 4, 1, 32)
        box(x + 5, 58, 2, 1, 38)
        box(x + 6, 65, 2, 1, 36)
    # Repeated cabinet seams, subfloor work lights, room-specific machines.
    for x in range(0, 512, 64):
        for y in (108, 164):
            for z in range(12):
                w = 5 + z
                box(x + 30 - w, y + z, 2 * w, 1, 35 if z < 5 else 34)
            lamp(x + 30, y, 60)
        for j in range(4):
            box(x + 46 + j * 4, 76, 1, 28, 37 - j)
            box(x + 46 + j * 4, 111, 1, 43, 36 - j)
        if i == 1:
            for y in (83, 123):
                panel(x + 3, y, 38, 22, 35)
                for k in range(6):
                    box(x + 6, y + 3 + 3 * k, 31, 2, 26)
                    box(x + 8, y + 3 + 3 * k, 27, 1, 28 if k < 4 else 27)
        if i == 3:
            for y in (82, 116):
                panel(x + 2, y, 42, 30, 36)
                for k in range(5):
                    box(x + 5, y + 3 + k * 5, 35, 4, 32)
                    box(x + 7, y + 4 + k * 5, 10 + k * 3, 1, 41)
                    box(x + 34, y + 4 + k * 5, 3, 1, 43 if k % 2 else 58)
        if i == 5:
            for k in range(3):
                panel(x + 3 + 12 * k, 81, 11, 76, 36)
                box(x + 6 + 12 * k, 84, 4, 70, 32)
                for j in range(7):
                    box(x + 7 + 12 * k, 88 + 9 * j, 2, 4, 58)
    if i >= 10:
        # Service bays between the landmark rooms. These share the outer
        # structure, with a different machine occupying each recessed bay.
        for x in range(32, 512, 64):
            panel(x - 25, 74, 50, 90, 36)
            box(x - 22, 78, 44, 82, 32)
            if i == 10:
                for j in range(4):
                    u = x - 18 + j * 10
                    box(u, 81, 7, 74, 40)
                    box(u + 1, 88 + 8 * j, 3, 66 - 8 * j, 41)
                    for y in range(87, 144, 12):
                        box(u + 2, y + j * 2, 2, 2, 42)
            elif i == 11:
                for y in range(85, 154, 17):
                    panel(x - 22, y, 44, 16, 35)
                    for j in (-13, 0, 13):
                        oval(x + j, y + 8, 6, 32)
                        oval(x + j, y + 8, 4, 27)
                        box(x + j - 2, y + 6, 4, 3, 28)
            elif i == 12:
                for y in range(80, 155, 9):
                    panel(x - 21, y, 42, 8, 36)
                    for j in range(5):
                        box(x - 18 + j * 7, y + 3, 4, 2, 42 if (y + j) % 3 else 57)
            else:
                for y in range(84, 148, 8):
                    box(x - 18, y, 36, 6, 56)
                    box(x - 14, y + 2, 28, 2, 57)
                    box(x - 7, y + 2, 14, 1, 58)
                for j in (-20, 14):
                    panel(x + j, 82, 6, 74, 36)
            lamp(x, 76, 43)
    elif i >= 6:
        # A landmark repeats in parallax behind the traversal layer.
        for x in range(64, 512, 128):
            panel(x - 45, 76, 90, 94, 35)
            box(x - 41, 80, 82, 86, 32)
            if i == 6:
                # Stasis cylinders with suspended specimens and bubbles.
                for u in (x - 20, x + 20):
                    for w, c in [(17, 34), (14, 41), (11, 40)]:
                        box(u - w, 91, 2 * w, 62, c)
                    for y in (84, 151):
                        panel(u - 17, y, 34, 10, 37)
                        lamp(u, y + 3, 43)
                    oval(u, 111, 7, 33)
                    d.polygon(
                        [
                            (u - 5, 118),
                            (u + 5, 118),
                            (u + 8, 126),
                            (u, 146),
                            (u - 7, 130),
                        ],
                        33,
                    )
                    line(u - 4, 109, u - 1, 106, 42)
                    box(u - 13, 95, 2, 54, 42)
                    for j in range(9):
                        oval(u + 9 + (j * 7) % 4, 99 + 6 * j, 1, 42)
            elif i == 7:
                # Hot crucible with a segmented blast shield.
                for r, c in [
                    (39, 36),
                    (35, 33),
                    (31, 26),
                    (28, 27),
                    (23, 28),
                    (19, 26),
                ]:
                    oval(x, 122, r, c)
                for j in range(12):
                    a = j * math.pi / 6
                    u, v = round(33 * math.cos(a)), round(33 * math.sin(a))
                    oval(x + u, 122 + v, 2, 37)
                for y in range(99, 147, 8):
                    panel(x - 26, y, 52, 6, 35)
                    box(x - 18, y + 5, 36, 1, 28)
                for u in (-39, 34):
                    box(x + u, 87, 5, 72, 26)
                    box(x + u + 1, 89, 2, 68, 28)
            elif i == 8:
                # Tracking display and a roof-mounted dish.
                for r in range(8, 40, 9):
                    d.ellipse((x - r, 122 - r, x + r, 122 + r), outline=41)
                for j in (-20, 0, 20):
                    line(x + j, 84, x + j, 160, 35)
                    line(x - 38, 122 + j, x + 38, 122 + j, 35)
                d.polygon([(x, 122), (x + 23, 96), (x + 34, 114)], 40)
                line(x, 122, x + 23, 96, 43)
                for u, v in [(-14, 20), (12, -18), (22, 4)]:
                    oval(x + u, 122 + v, 2, 42)
                d.pieslice((x - 38, -10, x + 38, 48), 15, 160, 34, outline=38, width=2)
                line(x - 20, 24, x, 44, 37)
                line(x, 44, x, 54, 32, 6)
                lamp(x - 20, 24, 60)
            else:
                # Containment torus and magnetic field coils.
                for r, c in [
                    (41, 34),
                    (38, 36),
                    (33, 32),
                    (29, 56),
                    (24, 57),
                    (22, 32),
                    (14, 56),
                    (10, 58),
                    (6, 60),
                ]:
                    oval(x, 123, r, c)
                for j in range(8):
                    a = math.pi * j / 4

                    def pt(r):
                        return x + round(r * math.cos(a)), 123 + round(r * math.sin(a))

                    line(*pt(15), *pt(38), 34, 7)
                    line(*pt(18), *pt(35), 37, 2)
                    oval(*pt(31), 2, 58)
    box(0, 188, 512, 20, 0)
    box(0, 0, 512, 12, 0)
    # Small patterned wear in construction steel, reused from tile to tile.
    for y in range(54, 188):
        for x in range(512):
            c = im.getpixel((x, y))
            if 33 <= c <= 37 and ((x % 16) * 37 + (y % 16) * 13) % 17 == 0:
                im.putpixel((x, y), c + 1)
    return im


def horizon():
    canvas(512, 192)
    rng = random.Random(1655)
    for y in range(12, 188):
        box(0, y, 512, 1, 48 + min(7, (y - 12) // 11))
    for _ in range(56):
        box(rng.randrange(512), rng.randrange(14, 54), 1, 1, 8)
    for r, c in [(37, 54), (32, 60), (29, 30), (26, 31)]:
        oval(231, 62, r, c)
    for y in range(66, 92, 5):
        box(193, y, 76, 2, 54)
    for i in range(28):
        x = rng.randint(0, 490)
        y = rng.randrange(44, 90)
        box(x, y, rng.randint(12, 70), 1, 52)
    for x in range(0, 512, 16):
        y = rng.randrange(76, 104)
        box(x, y, 16, 96, 35)
        box(x + 4, y - 6, 6, 10, 35)
        box(x + 6, y - 15, 1, 12, 35)
        box(x + 6, y - 16, 1, 2, 59)
    for x in range(0, 512, 32):
        y = rng.choice([96, 112, 128])
        panel(x, y, 32, 62, 34)
        for j in range(6):
            box(x + 2 + j * 5, y + 4, 2, 52, 32)
            for k in (6, 12, 18, 24):
                box(x + 2 + j * 5, y + k, 2, 2, 42 if j % 2 else 27)
    box(0, 188, 512, 4, 0)
    return im


def skyline():
    canvas(640, 192)
    for x in range(0, 640, 64):
        y = 144 + (x // 64 % 3) * 16
        box(x, y, 64, 188 - y, 2)
        for j in range(5):
            u = x + 3 + j * 12
            box(u, y - 10, 8, 10, 2)
            box(u + 2, y - 20, 3, 10, 2)
            lamp(u + 3, y - 20, 58)
            box(u, y + 4, 5, 2, 27)
    return im


def shuttle(frame):
    canvas(64, 32)
    d.polygon(
        [
            (8, 13),
            (4, 1),
            (10, 1),
            (23, 10),
            (40, 10),
            (54, 15),
            (63, 20),
            (57, 24),
            (12, 24),
            (6, 20),
        ],
        1,
    )
    d.polygon(
        [(10, 14), (7, 3), (10, 3), (23, 12), (41, 12), (58, 19), (53, 21), (12, 20)], 7
    )
    d.polygon([(26, 12), (32, 6), (43, 6), (57, 16), (30, 16)], 3)
    d.polygon([(31, 12), (34, 8), (42, 8), (50, 13)], 43)
    line(33, 9, 41, 9, 45)
    box(15, 18, 39, 2, 13)
    box(24, 15, 14, 2, 4)
    d.polygon([(38, 18), (21, 29), (11, 29), (21, 17)], 1)
    d.polygon([(34, 18), (20, 27), (14, 27), (21, 18)], 6)
    line(18, 25, 27, 19, 8)
    panel(6, 13, 16, 9, 6)
    box(8, 15, 12, 2, 8)
    box(0 if frame else 3, 16, 8 if frame else 5, 5, 43)
    box(3, 17, 6, 2, 10)
    lamp(14, 26, 58)
    box(52, 20, 6, 1, 30)
    return im


def girder(x, y, h):
    box(x, y, 24, h, 17)
    for j in range(0, h - 20, 20):
        line(x + 1, y + j, x + 21, y + j + 20, 20, 3)
        line(x + 21, y + j, x + 1, y + j + 20, 20, 3)
        line(x + 1, y + j, x + 21, y + j + 20, 22)
    for dx in [0, 20]:
        box(x + dx, y, 4, h, 18)
        box(x + dx, y, 1, h, 22)


def tread(x, y, w, belt):
    for j in range(0, w, 16):
        u = x + j
        panel(u, y, 16, 10, 21)
        box(u, y, 16, 1, 24)
        box(u + 2, y + 3, 1, 2, 17)
        box(u + 13, y + 3, 1, 2, 17)
        box(u, y + 8, 16, 2, 16)
        for a in range(0, 16, 4):
            box(u + a, y + 8, 2, 1, 19)
        if belt or j in (0, w - 16):
            box(u, y + 1, 16, 4, 2)
            for a in range(4):
                for b in range(2):
                    box(u + 3 - a + b * 8, y + 1 + a, 4, 1, 29 + a % 2)


def foreground(i):
    canvas(640, 192)
    ladder, top, lift, _, _, fan, _, _ = rooms.anchors(i, 0)[:8]
    for x in (16, 592):
        girder(x, 12, 132)
        panel(x - 4, 82, 32, 62, 19)
        box(x, 88, 24, 56, 2)
        box(x + 2, 90, 20, 54, 17)
        for j in range(9):
            box(x + 3, 92 + j * 5, 18, 1, 19)
        box(x - 2, 100, 1, 39, 28)
        box(x + 24, 100, 1, 39, 29)
        for j in range(0, 21, 5):
            box(x + j, 89, 1, 54, 18)
        text(x + 4, 103, "%02d" % (i + 1), 22)
        lamp(x + 12, 85, 44)
        box(x + 6, 120, 13, 3, 3)
        for k in range(3):
            box(x + 7 + 4 * k, 121, 2, 1, 42)
    panel(fan - 20, 57, 40, 40, 19)
    oval(fan, 77, 17, 22)
    oval(fan, 77, 16, 1)
    for side in (-10, 6):
        panel(lift + side, 48, 6, 140, 20)
        for y in range(52, 184, 16):
            box(lift + side + 2, y, 1, 8, 29)
    panel(lift - 14, 43, 28, 10, 21)
    lamp(lift, 48)
    for l, r, y, b in rooms.decks[i]:
        w = r - l
        if y >= 96:
            girder(l + 16, y, 188 - y)
            if w >= 112:
                girder(r - 40, y, 188 - y)
        if not b:
            for j in range(l + 6, r - 16, 20):
                box(j, y - 10, 1, 10, 29)
                box(j, y - 10, 20, 1, 30)
                box(j, y - 5, 20, 1, 28)
        tread(l, y, w, b)
    for x in range(0, 640, 64):
        tread(x, 176, 64, False)
        box(x, 186, 16, 2, 17)
    for j in range(top, 176, 5):
        box(ladder - 5, j, 11, 2, 27)
        box(ladder - 5, j, 11, 1, 30)
    for x in [ladder - 6, ladder + 5]:
        box(x, top - 5, 2, 181 - top, 28)
        box(x, top - 5, 1, 181 - top, 31)
    return im


def runner(frame):
    canvas(32, 32)
    # Armoured runner. Draw the rear leg and pack behind the breastplate.
    phases = [
        (13, 20, 12, 26, 18, 21, 20, 26),
        (11, 20, 7, 24, 19, 20, 21, 26),
        (12, 21, 9, 26, 20, 18, 17, 23),
        (16, 21, 13, 26, 17, 20, 21, 24),
        (20, 18, 18, 24, 13, 21, 10, 26),
        (20, 19, 24, 25, 12, 20, 7, 23),
        (13, 21, 7, 24, 21, 17, 19, 22),
        (15, 22, 14, 26, 18, 22, 20, 26),
    ]
    a, b, c, e, f, g, h, j = phases[frame]
    k = frame in (2, 4, 7)
    for u, v, x, y, lo, hi in [(a, b, c, e, 5, 7), (f, g, h, j, 6, 9)]:
        for w, col in ((6, 1), (4, lo), (2, hi)):
            line(15, 16 + k, u, v, col, w)
            line(u, v, x, y, col, w)
        box(x - 2, y - 1, 6, 3, 1)
        box(x - 1, y - 1, 4, 2, 4)
        box(x, y - 1, 2, 1, 44)
        box(u - 2, v - 1, 4, 3, 3)
        box(u - 1, v - 1, 3, 1, hi)
    panel(6, 8 + k, 7, 9, 5)
    box(7, 10 + k, 2, 4, 44)
    d.polygon(
        [
            (10, 16 + k),
            (11, 8 + k),
            (18, 7 + k),
            (21, 10 + k),
            (18, 18 + k),
            (12, 18 + k),
        ],
        1,
    )
    box(12, 10 + k, 7, 5, 6)
    box(13, 9 + k, 6, 3, 9)
    box(13, 13 + k, 3, 2, 42)
    box(12, 16 + k, 6, 1, 7)
    box(16, 16 + k, 2, 1, 30)
    panel(13, 1 + k, 9, 8, 6)
    box(14, 3 + k, 6, 2, 8)
    box(16, 4 + k, 7, 3, 1)
    box(17, 5 + k, 5, 1, 44)
    box(20, 5 + k, 2, 1, 10)
    box(17, 7 + k, 4, 1, 7)
    panel(17, 9 + k, 8, 5, 6)
    box(18, 10 + k, 5, 1, 9)
    box(22, 8 + k, 9, 4, 1)
    box(23, 9 + k, 7, 1, 8)
    box(27, 10 + k, 4, 1, 44)
    box(23, 12 + k, 3, 2, 2)


def bot(kind, phase):
    canvas(32, 32)
    if kind == 1:
        for x in (8, 16, 24):
            oval(x, 24, 4, 1)
            oval(x, 24, 3, 5)
            oval(x, 24, 2, 2)
            box(x - 1 + phase, 23, 1, 2, 8)
        panel(4, 14, 23, 9, 5)
        panel(8, 10, 17, 8, 6)
        for dx in (7, 16, 24):
            box(dx, 23, 2, 2, 8)
            box(dx - 1, 25, 3, 1, 5)
        box(10, 14, 16, 4, 1)
        lamp(22, 15, 13)
        box(9, 19, 5, 2, 29)
        line(10, 11, 8, 6, 1, 2)
        box(7, 6, 2, 1, 13)
    if kind == 2:
        for x in (4, 22):
            panel(x, 11, 7, 9, 6)
            box(x + 2, 20, 3, 2 + phase * 2, 28)
            box(x + 3, 20, 1, 2 + phase, 31)
        oval(16, 15, 9, 1)
        oval(16, 14, 7, 6)
        box(12, 9, 8, 2, 9)
        oval(16, 16, 6, 2)
        oval(16, 16, 4, 12)
        oval(17, 15, 2, 14)
        box(17, 14, 2, 2, 10)
        line(19, 8, 22, 3, 6, 2)
        box(22, 2, 2, 2, 13)
    if kind == 3:
        panel(2, 20, 26, 9, 6)
        tread(0, 24, 32, True)
        oval(13, 15, 9, 1)
        oval(13, 15, 7, 5)
        panel(3, 6, 17, 12, 6)
        box(5, 8, 12, 2, 9)
        lamp(8, 13, 13)
        line(18, 13, 29, 13 - phase * 5, 1, 7)
        line(18, 12, 29, 12 - phase * 5, 7, 4)
        line(18, 11, 29, 11 - phase * 5, 9)
        panel(26, 9 - phase * 5, 5, 8, 5)


def sprites():
    global im
    buf = bytearray()
    defines = ""

    def add(name):
        nonlocal defines
        assert len(buf) % 64 == 0
        if name:
            defines += f"#define S_{name} {len(buf)//64}\n"
        buf.extend(im.tobytes())

    for j in range(8):
        runner(j)
        add("RUN" if not j else "")
    for i in range(1, 4):
        for j in range(2):
            bot(i, j)
            add("BOT" if i == 1 and not j else "")
    canvas(32, 32)
    for t in range(6):
        p = t * math.pi / 3

        def point(r, a):
            return (
                round(15.5 + r * math.cos(p + a)),
                round(15.5 + r * math.sin(p + a)),
            )

        d.polygon([point(2, 0), point(14, -0.25), point(15, 0.36), point(10, 0.46)], 20)
        d.line([point(2, 0), point(14, -0.25), point(15, 0.36)], 22)
    oval(16, 16, 4, 1)
    oval(16, 16, 3, 22)
    oval(16, 16, 2, 18)
    add("FAN")
    canvas(32, 16)
    tread(0, 0, 32, True)
    lamp(16, 11)
    add("LIFT")
    canvas(64, 8)
    box(0, 0, 64, 1, 7)
    box(0, 1, 64, 1, 4)
    for j in range(3):
        line(1 + j * 4, 3, 4 + j * 4, 0, 13)
    add("EDGE")
    for j in range(4):
        canvas(32, 32)
        panel(6, 14, 20, 18, 5)
        panel(3, 3, 26, 18, 6)
        box(6, 6, 20, 12, 1)
        c = [44, 30, 13, 7][j]
        text(8, 9, ["PWR", "GET", "OUT", "OK"][j], c)
        box(9, 23, 14, 2, c)
        box(10, 28, 4, 1, 7)
        add("TERM" if not j else "")
    canvas(16, 64)
    for y in range(0, 64, 8):
        panel(0, y, 16, 9, 6)
        box(4, y + 4, 8, 1, 13)
    add("GATE")
    for phase in range(4):
        canvas(16, 64)
        rng = random.Random(49 + phase)
        path = (
            [(8, 3)] + [(rng.randrange(4, 13), y) for y in range(8, 59, 5)] + [(8, 61)]
        )
        for w, c in [(7, 40), (5, 42), (3, 44), (1, 10)]:
            d.line(path, c, w)
        for y in (0, 60):
            panel(0, y, 16, 5, 6)
            lamp(8, y + 2, 43)
        add("ARC" if not phase else "")
    for c, name in [(43, "PULSE"), (13, "FIRE")]:
        canvas(16, 8)
        box(0, 3, 12, 2, c - 2)
        box(5, 2, 10, 4, c - 1)
        box(6, 3, 10, 2, c + 1)
        box(9, 3, 6, 1, 10)
        add(name)
    for c, name in [(13, "AIM"), (30, "SPARK"), (44, "ION")]:
        canvas(8, 8)
        oval(4, 4, 2, c - 2)
        oval(4, 4, 1, c)
        box(4, 4, 1, 1, 10)
        add(name)
    canvas(16, 64)
    for y in range(0, 64, 8):
        panel(0, y, 16, 9, 5)
        box(2, y + 2, 12, 4, 1)
        for x in (3, 9):
            line(x, y + 5, x + 3, y + 2, 29, 2)
    add("SHUTTER")
    for j in range(6):
        canvas(32, 32)
        rng = random.Random(83)
        for k in range(16):
            u, v = rng.randrange(-7, 8), rng.randrange(-7, 8)
            x, y = 16 + u * (j + 1) // 3, 16 + v * (j + 1) // 3
            for r, c in [(9, 11), (8, 13), (6, 28), (5, 30), (3, 10)]:
                if r > j:
                    oval(x, y, r - j, c)
        add("BLAST" if j == 0 else "")
    for j, (s, c) in enumerate([(">", 44), ("!", 30), ("E", 10), ("+", 44), ("<", 44)]):
        canvas(16, 16)
        d.polygon([(0, 8), (8, 0), (15, 8), (8, 15)], 1, outline=c)
        text(6, 5, s, c)
        add("MARK" if not j else "")
    canvas(32, 32)
    panel(6, 14, 20, 18, 5)
    panel(3, 3, 26, 18, 6)
    box(6, 6, 20, 12, 1)
    text(8, 9, "LNK", 44)
    lamp(16, 25, 43)
    add("LINK")
    for i in range(2):
        canvas(32, 32)
        for r, c in [
            (15, 1),
            (14, 7),
            (12, 4),
            (10, 11),
            (8, 12),
            (6, 13 + i),
            (3, 30 + i),
        ]:
            oval(16, 16, r, c)
        for x in (0, 24):
            panel(x, 2, 8, 11, 6)
            panel(x, 20, 8, 11, 6)
            box(x + 1, 7, 5, 2, 13 + i)
            box(x + 1, 24, 5, 2, 13 + i)
        box(12, 15, 8, 2, 10)
        add("WARDEN" if not i else "")
    for j in range(2):
        canvas(32, 16)
        for x in range(0, 32, 4):
            h = (x * 7 // 4 + j * 7) % 10 + 4
            box(x, 16 - h, 4, h, 41)
            box(x + 1, 15 - h, 2, h, 43)
            box(x + 1, 15 - h, 2, 2, 45)
        add("VENT" if not j else "")
    for j in range(2):
        shuttle(j)
        add("SHIP" if not j else "")
    # Italic double-height title with a cut steel extrusion.
    canvas(256, 64)
    for y, s, scale in [(1, "HOSTILE", 5), (33, "SYSTEM", 5)]:
        for k in range(4, -1, -1):
            x = 128 - (len(s) * 6 - 1) * 3 - k
            for a in s:
                for u, b in enumerate(bytes.fromhex(letters[a])):
                    for v in range(7):
                        if b >> v & 1:
                            for t in range(4):
                                row = v * 4 + t
                                col = (
                                    1
                                    if k == 4
                                    else (
                                        (4 if y == 1 else 11)
                                        if k
                                        else (
                                            [10, 9, 8, 7, 6, 5, 7, 8, 9][row * 9 // 28]
                                            if y == 1
                                            else [15, 14, 13, 12, 13, 14, 13][v]
                                        )
                                    )
                                )
                                box(x + u * 6 + (14 - row) // 4, y + row + k, 6, 1, col)
                x += 36
    for x in [4, 9, 14, 237, 242, 247]:
        line(x, 29, x - 4, 38, 13, 3)
    logo = im
    for x in range(0, 256, 64):
        im = logo.crop((x, 0, x + 64, 64))
        add("LOGO" if not x else "")
    assert len(buf) <= 65536
    return buf, defines


def resources():
    tiles = Tiles()
    maps = bytearray()
    for make, count in [(background, 14), (foreground, len(rooms.decks))]:
        for i in range(count):
            entries = tiles.pack(make(i))
            assert len(entries) <= 2048
            maps.extend(entries.ljust(2048, b"\0"))
        entries = tiles.pack(horizon() if make == background else skyline())
        maps.extend(entries.ljust(2048, b"\0"))
    print("Resident tiles", len(tiles.art) // 256)
    assert len(tiles.art) <= 6 * 65536 and len(maps) <= 65536
    layers, maps = maps, bytearray(24576)
    maps.extend(b"".join(matrix(i * math.tau / 32) for i in range(32)))
    shifts = len(maps)
    maps.extend(b"".join(matrix(shift=i) for i in range(-2, 3)))
    maps = maps.ljust(26624, b"\0")
    for i in range(12):

        def band(y, p):
            v = max(0, 48 - abs(y - (p % 6) * 32))
            return rgb(180 + v, 22 + v * 3, 34 + v * 2)

        maps.extend(raster(0xF0000 + shifts, band, 58, i, i >= 6))
    assert len(maps) <= 65536
    font = bytearray()
    for c in [9, 44, 30, 14]:
        for i in range(128):
            canvas(8, 8)
            text(0, 0, chr(i), c)
            font.extend(im.tobytes())
    spritesheet, defines = sprites()
    lut = bytes(
        (
            56 + min(7, (v - 48) // 2 + int(row == 1) * 2)
            if row in (1, 2) and 48 <= v < 56
            else max(48, v - 2) if row == 3 and 48 <= v < 56 else v
        )
        for row in range(256)
        for v in range(256)
    )
    return {
        "SKY.BIN": (34, sky(0) + sky(1) + cone()),
        "FONT.BIN": (35, font),
        "SPRITES.BIN": (36, spritesheet),
        "STEEL.BIN": (39, tiles.art),
        "TOWERS.BIN": (45, sky(2) + sky(3) + sky(4)),
        "LAYERS.BIN": (46, layers),
        "MAPS.BIN": (47, maps),
        "LIGHT.LUT": (50, lut),
    }, defines
