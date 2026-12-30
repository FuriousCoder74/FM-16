"""Indexed art source. Coordinates are pixels on the projected sea plane."""

import random
import struct
from math import cos, hypot, pi, sin

import details
import numpy as np
from music import bank
from PIL import Image, ImageDraw, ImageFilter

R = random.Random(797)
ri = R.randint


def words(*a):
    return struct.pack("<" + "H" * len(a), *(int(x) & 65535 for x in a))


def rgb(c):
    return tuple(bytes.fromhex(c))


def ramp(a, b, n):
    return [tuple(round(x + (y - x) * i / (n - 1)) for x, y in zip(rgb(a), rgb(b))) for i in range(n)]


def palette(l):
    deep, shallow, surf, sand, grass = [
        ("056597", "19c8c9", "afffea", "ffdc87", "208650"),
        ("143f87", "08b7c5", "afffe8", "ffc599", "217a69"),
        ("303860", "957386", "ffd492", "7e5153", "7a4439"),
        ("101e43", "24607b", "6dceb5", "665971", "225557"),
        ("151133", "393680", "7d88ee", "585078", "303569"),
        ("08608a", "28d6ba", "dffff6", "ffdc99", "47a45d"),
        ("153d55", "368284", "afdacf", "c18453", "876643"),
        ("142d58", "49719d", "c3dfea", "81909a", "34635c"),
        ("170c38", "56328d", "6effd9", "967bc7", "296580"),
    ][max(0, l - 1)]
    p = list(
        map(
            rgb,
            "000000 091731 122944 214365 3d6881 88afbe d2eee4 fffff0 fff2ac ffca48 fa852d eb4931 9d2436 601e37 331934 53f5cc".split(),
        )
    )
    p += ramp(deep, shallow, 16) + ramp(shallow, surf, 8) + ramp("502836", sand, 7) + [rgb("fff3be")]
    p += ramp("102338", grass, 8) + ramp(grass, "c4e766" if l < 3 else "ff9a51" if l == 3 else "5fa1ab", 8)
    for a, b in [
        ("311936", "efae61"),
        ("662039", "ff7552"),
        ("142347", "87cad7"),
        ("133054", "faf9e8"),
        ("4e1d55", "ff8bae"),
        ("411a59", "b696f9"),
        ("09243d", "45fbd8"),
        ("9b3233", "ffef79"),
    ]:
        p += ramp(a, b, 8)
    p += ramp("075697", "84ebe1", 24) + ramp("84ebe1", "fff6bb", 16) + ramp("2083a5", "90f7ed", 16)
    for c in ("131932", "6fe2ee", "fff4bd", "fe7b42"):
        p += [tuple((a * 2 + b) // 3 for a, b in zip(v, rgb(c))) for v in p[16:32]]
    return p + [p[24], p[26], p[27], p[29], p[32], p[35], p[37], p[39]]


def color(v):
    r, g, b = v
    return (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)


def oval(d, x, y, a, b, c):
    d.ellipse((x - a, y - b, x + a, y + b), fill=c)


def line(d, xy, c, w=1):
    d.line(xy, c, width=w)


def poly(d, xy, c):
    d.polygon(xy, fill=c)


def canvas(w, h):
    im = Image.new("L", (w, h))
    return im, ImageDraw.Draw(im)


# Hand-lettered five by seven face, columns stored as bitfields.
letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!?-+.:/$><[]'"
glyphs = "7e0909097e 7f49494936 3e41414122 7f4141221c 7f49494941 7f09090901 3e4149497a 7f0808087f 00417f4100 2040413f01 7f08142241 7f40404040 7f020c027f 7f0408107f 3e4141413e 7f09090906 3e4151215e 7f09192946 2649494932 01017f0101 3f4040403f 1f2040201f 7f2018207f 6314081463 0304780403 6151494543 3e4549513e 00427f4000 6251494946 2241494936 1814127f10 2745454539 3e49494932 0171090503 3649494936 264949493e 00005f0000 0201590906 0808080808 08083e0808 0060600000 0036360000 6010080403 244a7f4a32 4122140800 0008142241 007f414100 0041417f00 0004030000".split()


def glyph(d, x, y, ch, c, s=1):
    if ch not in letters:
        return
    for i, col in enumerate(bytes.fromhex(glyphs[letters.index(ch)])):
        for j in range(7):
            if col >> j & 1:
                d.rectangle((x + i * s, y + j * s, x + i * s + s - 1, y + j * s + s - 1), c)


def common(backdrop):
    data = bytearray(65536)
    for i in range(256):
        im, d = canvas(8, 8)
        if i % 128 < 16:
            d.rectangle((0, 0, 7, 7), i % 128)
        else:
            d.rectangle((0, 0, 7, 7), 1)
            glyph(d, 1, 0, chr(i % 128), 9 if i >= 128 else 7)
        data[36864 + i * 64 : 36928 + i * 64] = im.tobytes()
    for i in range(7):
        a = 54000 + i * 24
        data[a : a + 24] = struct.pack("<6i", 65536, 0, (i - 3) * 65536, 0, 65536, 0)
    for y in range(464):
        a = 55000 + y * 4
        data[a : a + 4] = words(
            0x200, 54000 + 24 * round(3 + 2.4 * sin(y * pi / 16) + 0.5 * sin(y * pi / 4))
        )
    # Cargo icons. Tile numbers 328–391, two by two per species.
    for i in range(16):
        im, d = canvas(16, 16)
        d.rectangle((0, 0, 15, 15), 2)
        c = 72 + i % 7 * 8
        h = [2, 2, 4, 4, 4, 6, 5, 2, 4, 2, 3, 5, 4, 2, 2, 4][i]
        poly(d, [(0, 3), (6, 8), (0, 13)], c + 4)
        poly(d, [(5, 6), (6, 1), (12, 7)], c + 5)
        oval(d, 8, 8, 6, h, c + 3)
        oval(d, 9, 8, 5, h - 1, c + 6)
        if i % 2 == 0:
            for x in range(5, 10, 3):
                line(d, (x, 8 - h, x + 1, 8 + h), 7)
        else:
            line(d, (3, 8, 10, 8), c + 2)
        oval(d, 12, 7, 1, 1, 1)
        d.point((12, 6), 7)
        for j in range(4):
            a = 57856 + i * 256 + j * 64
            x, y = j % 2 * 8, j // 2 * 8
            data[a : a + 64] = im.crop((x, y, x + 8, y + 8)).tobytes()
    # Sparse wave layer for the title, selected per physical line.
    # All foreground paint uses indices below 163. Allow for the largest
    # horizontal raster displacement in either direction, even at tile seams.
    dry = np.array(backdrop) < 163
    for i in range(40 * 12):
        a = 61952 + 4 * i
        x, y = (i % 40) * 16, 206 + (i // 40) * 16
        tile = (i * 13 + i // 40 * 3) % 6
        if dry[y : y + 16, max(0, x - 3) : x + 19].any():
            tile = 0
        data[a : a + 4] = words(tile, 0)
    for i in range(1, 6):
        im, d = canvas(16, 16)
        line(d, (i, i * 3, 14, i * 3), 167 if i == 3 else 181)
        a = 63872 + i * 256
        data[a : a + 256] = im.tobytes()
    return data


def palm(d, x, y, s, lean):
    oval(d, x + 9, y, 17, 4, 51)
    for j in range(s):
        u = x + int(lean * (j / s) ** 2)
        line(d, (u - 2, y - j, u + 3, y - j), 65)
        line(d, (u - 1, y - j, u + 1, y - j), 69 if j % 5 else 67)
    y -= s
    x += lean
    for k in range(10):
        a = k * 2.4
        for j in range(24):
            u = x + int(cos(a) * j * s / 35)
            v = y + int((sin(a) * 0.72 - 0.85) * j + 0.041 * j * j)
            t = int(4 * sin(j * pi / 24)) + 1
            line(d, (u, v, u - 1, v + t + ri(0, 3)), 50 + k % 7, 2)
            line(d, (u, v, u, v + t // 2), 57 + k % 6, 2)
    for k in range(3):
        oval(d, x + k * 3 - 4, y + 4 + k % 2 * 2, 2, 2, 70)


def hut(d, x, y):
    oval(d, x + 4, y, 24, 6, 50)
    d.rectangle((x - 14, y - 18, x + 14, y), 45)
    d.rectangle((x + 5, y - 16, x + 14, y), 67)
    for t in [-10, -2, 8]:
        d.rectangle((x + t, y - 11, x + t + 4, y - 3), 1)
        d.rectangle((x + t, y - 10, x + t + 3, y - 6), 9)
    for j in range(3):
        poly(
            d,
            [(x - 20, y - 14 - j), (x - 9, y - 27 - j), (x + 10, y - 27 - j), (x + 20, y - 14 - j)],
            [65, 74, 78][j],
        )
    for j in range(-8, 12, 3):
        line(d, (x + j, y - 28, x + j * 1.6, y - 17), 76)


def island(l, k):
    w, h = [(320, 240), (256, 192), (176, 128), (112, 96)][k]
    im, d = canvas(w, h)
    x = w // 2
    y = h // 2 + 16
    rx = x - 31
    ry = h // 2 - 42
    for j, c in [
        (23, 27),
        (21, 30),
        (15, 32),
        (10, 34),
        (6, 253),
        (4, 39),
        (2, 42),
        (0, 45),
        (-4, 46),
        (-9, 44),
        (-12, 52),
        (-15, 55),
    ]:
        pts = []
        for a in range(180):
            b = a * pi / 90
            r = 1 + 0.046 * sin(b * 5) + 0.04 * sin(9 * b + 4 * k) + 0.015 * sin(23 * b) + ri(-1, 1) * 0.007
            pts.append((x + (rx + j) * r * cos(b), y + (ry + j * 0.75) * r * sin(b)))
        poly(d, pts, c)
    for _ in range(w * 4):
        u = ri(2, w - 5)
        v = ri(2, h - 3)
        c = im.getpixel((u, v))
        if 27 <= c <= 39 or 43 <= c <= 46 or 52 <= c <= 55:
            line(d, (u, v, u + ri(1, 4), v), c + ri(-1, 1))
    for _ in range(w // 4):
        u = x + ri(-rx, rx)
        v = y + ri(-ry, ry)
        if im.getpixel((u, v)) in range(50, 60):
            r = ri(3, 10)
            for i in range(4):
                oval(d, u - i, v - i, r - i, r - i, 50 + i * 3 + ri(0, 1))
    if k == 0:
        for u in [x - 11, x + 10]:
            line(d, (u, y + 25, u, h - 3), 64, 4)
        for j in range(y + 24, h - 7, 4):
            line(d, (x - 14, j, x + 14, j), 66, 4)
            line(d, (x - 14, j - 1, x + 14, j - 1), ri(69, 71))
            if j % 16 == 0:
                for u in [x - 12, x + 12]:
                    oval(d, u, j, 3, 4, 64)
                    oval(d, u, j - 3, 3, 2, 46)
        for u, v in [(-44, 2), (34, -16), (55, 11), (1, 17)]:
            hut(d, x + u, y + v)
        u = x - 3
        v = y - 10
        for j in range(66):
            r = 13 - j // 10
            line(d, (u - r, v - j, u + r, v - j), 74 if j // 14 % 2 else 90)
            line(d, (u - r + 2, v - j, u + 2, v - j), 78 if j // 14 % 2 else 7)
        for j, c in enumerate([1, 8, 9, 1, 76]):
            d.rectangle((u - 10, v - 69 - j * 4, u + 10, v - 66 - j * 4), c)
        poly(d, [(u - 13, v - 85), (u, v - 96), (u + 13, v - 85)], 11)
    if k == 1:
        if l == 3:
            for i in range(65):
                r = 86 - i
                line(d, (x - r, y - i, x + r, y - i), ri(64, 66))
                line(d, (x - r, y - i, x - r // 2, y - i), ri(68, 69))
                line(d, (x + 11 * sin(i / 8), y - i, x + 11 * sin(i / 8) + 4, y - i), 10, 3)
            oval(d, x, y - 65, 23, 6, 11)
            oval(d, x, y - 66, 20, 3, 9)
        elif l == 6:
            # Sailcloth windmill on the trading quay.
            for u in (-48, 48):
                hut(d, x+u, y)
            poly(d, [(x-19,y), (x-9,y-55), (x+9,y-55), (x+19,y)], 8)
            poly(d, [(x-16,y-52), (x,y-70), (x+16,y-52)], 11)
            for j in range(4):
                a = j*pi/2 + 0.4
                poly(d, [(x, y-44), (x+41*cos(a), y-44+41*sin(a)),
                         (x+38*cos(a+.24), y-44+38*sin(a+.24))], 7)
            oval(d,x,y-44,4,4,1)
        elif l == 7:
            for u in (-46, 46):
                d.rectangle((x+u-12,y-44,x+u+12,y), 66)
                for j in range(4):
                    line(d,(x+u-12,y-j*12,x+u+12,y-j*12),70,2)
            for j in range(2):
                line(d,(x-46,y-42+j*8,x+46,y-72+j*8),10,3)
            line(d,(x+18,y-60,x+18,y-21),1,2)
            d.rectangle((x+7,y-21,x+29,y-5),68,outline=9)
        elif l == 8:
            for u in (-48,0,48):
                line(d,(x+u,y,x+u,y-69),2,5)
                for j in range(3):
                    v = y-26-j*16
                    line(d,(x+u-16,v,x+u+16,v),5,3)
                    oval(d,x+u,v,5,4,9)
                oval(d,x+u,y-71,4,4,7)
        elif l == 9:
            for j in range(-2,3):
                u, v = x+j*27, y-80+abs(j)*17
                d.rectangle((u-9,v,u+9,y), 2, outline=5)
                poly(d, [(u-9,v),(u,v-13),(u+9,v),(u,v+15)],15)
                line(d,(u,v+20,u,y-5), 106, 3)
        elif l >= 4:
            for u in range(x - 60, x + 63, 29):
                v = y + ri(-14, 16)
                z = v - ri(36, 70)
                d.rectangle((u - 7, z, u + 7, v), 3)
                d.rectangle((u - 6, z, u, v), 5)
                d.rectangle((u - 10, z - 6, u + 10, z), 4)
                line(d, (u - 10, z - 5, u + 10, z - 5), 15)
                oval(d, u, v, 10, 4, 2)
        else:
            for u in range(-42, 43, 34):
                hut(d, x + u, y + 8)
    if k < 3 and (l < 4 or l == 6):
        for a in [-0.7, 0.64, -0.5, 0.43] if k != 2 else [-0.4, 0.24]:
            palm(d, x + int(rx * a), y + ri(-8, 14), ri(33, 54), ri(-15, 15))
    else:
        for j in range(6):
            u = x + ri(-rx // 2, rx // 2)
            v = y + ri(-6, 10)
            poly(d, [(u - 13, v), (u, v - 24), (u + 14, v)], 3)
            poly(d, [(u - 13, v), (u, v - 24), (u - 3, v - 4)], 5)
    if k in (2, 3) and l == 2:
        for j in range(25):
            u = x + ri(-rx, rx)
            v = y + ri(-ry, ry)
            for n in range(4):
                line(d, (u, v, u + ri(-6, 6), v - ri(3, 13)), ri(96, 103), 3)
    if k == 2 and l in (4, 5, 7, 8):
        # Broken schooner with a listing mast.
        poly(d, [(x - 39, y - 8), (x + 41, y - 17), (x + 25, y + 6), (x - 21, y + 11)], 64)
        for j in range(3):
            line(d, (x - 32 + j * 4, y - 6 + j * 5, x + 34 - j * 5, y - 13 + j * 5), 68, 2)
        line(d, (x, y, x - 15, y - 52), 65, 4)
        line(d, (x - 31, y - 31, x + 13, y - 41), 67, 3)
        poly(d, [(x - 7, y - 34), (x + 11, y - 39), (x + 16, y - 21), (x + 4, y - 28), (x - 1, y - 18)], 90)
    return im, rx, ry


# Tile coordinates of port, landmark, cay and reef centers.
routes = [
    (80, 50, [(17, 14)], [(59, 14)], [(40, 33), (68, 41)], [(39, 8), (11, 37), (54, 30)]),
    (
        100,
        64,
        [(17, 14), (83, 42)],
        [(52, 12), (28, 51)],
        [(36, 30), (67, 34), (49, 50), (80, 13)],
        [(47, 27), (55, 35), (15, 39), (68, 50), (66, 18), (34, 11)],
    ),
    (
        120,
        76,
        [(17, 14), (99, 23)],
        [(54, 16), (66, 52), (27, 61)],
        [(40, 35), (89, 58), (103, 45), (79, 10), (13, 44)],
        [(61, 33), (71, 31), (34, 21), (47, 60), (79, 46), (111, 62)],
    ),
    (
        140,
        88,
        [(17, 14), (109, 66)],
        [(65, 42), (117, 17), (29, 62)],
        [(49, 15), (85, 27), (85, 61), (55, 71), (18, 40), (126, 48)],
        [(34, 31), (52, 37), (95, 13), (72, 70), (101, 42), (41, 51), (14, 74), (117, 35)],
    ),
    (
        160,
        100,
        [(17, 14), (136, 73)],
        [(76, 15), (76, 81), (128, 23), (28, 72)],
        [(49, 25), (47, 68), (108, 32), (107, 60), (81, 47), (143, 46), (14, 47)],
        [
            (42, 45),
            (61, 32),
            (94, 23),
            (65, 58),
            (91, 69),
            (112, 46),
            (24, 30),
            (34, 56),
            (123, 86),
            (61, 87),
        ],
    ),
]


# IDs 1..5 keep their original maps and checkpoint meanings.
routes.extend([
    (112, 72, [(17,14),(93,53)], [(56,36)], [(34,56),(79,16),(96,26)],
     [(13,40),(42,17),(67,58),(28,31),(83,39),(53,9)]),
    (132, 84, [(17,14),(114,65)], [(60,21),(81,62)],
     [(42,38),(56,50),(73,34),(92,44),(108,19),(28,65)],
     [(15,41),(35,22),(46,67),(62,65),(82,15),(100,57),(118,35)]),
    (140, 88, [(17,14),(68,70),(121,17)], [(70,21),(117,64)],
     [(42,45),(87,40),(24,66),(105,31)],
     [(11,40),(49,16),(52,62),(62,47),(89,67),(105,53),(128,41)]),
    (160, 100, [(17,14),(141,78)], [(80,50),(126,23)],
     [(36,74),(53,32),(100,78),(122,56)],
     [(15,52),(46,55),(72,17),(67,81),(99,29),(97,55),(140,41),(54,87)]),
])


def world(l, m):
    w, h, *groups = routes[l - 1]
    m[256:264] = [
        w,
        h,
        len(groups[0]),
        sum(map(len, groups)),
        [6, 9, 12, 15, 20, 10, 13, 14, 16][l - 1],
        0,
        100 + l * 4,
        125 + l * 6,
    ]
    if len(groups[0]) == 3:
        m[264] = 190
    tiles = {}

    def tile(data):
        return tiles.setdefault(data, len(tiles))

    for i in range(48):
        im, d = canvas(16, 16)
        for j in range(ri(1, 5)):
            x = ri(-4, 15)
            y = ri(0, 15)
            line(d, (x, y, x + ri(2, 10), y), ri(248, 251) if j else ri(20, 24))
        if i % 6 == 0:
            line(d, (2, 9, 6, 8, 11, 8, 14, 7), 252)
            line(d, (5, 9, 10, 9), 254)
        tile(im.tobytes())
    cells = [ri(0, len(tiles) - 1) for _ in range(w * h)]

    def place(im, x, y):
        for j in range(im.height // 16):
            for i in range(im.width // 16):
                t = im.crop((16 * i, 16 * j, 16 * i + 16, 16 * j + 16)).tobytes()
                if any(t):
                    cells[(y + j) * w + x + i] = tile(t)

    n = 0
    for k, centers in enumerate(groups):
        im, a, b = island(l, k)
        for x, y in centers:
            place(im, x - im.width // 32, y - im.height // 32)
            m[280 + n * 4 : 284 + n * 4] = [16 * x, 16 * y + 16, a + 10, b + 7]
            n += 1
    # Reusable underwater coral clusters, visible between schools.
    coral, brush = canvas(80, 48)
    for j in range(95):
        u, v = ri(-34, 34), ri(-16, 16)
        if (u / 34) ** 2 + (v / 16) ** 2 > 1:
            continue
        oval(brush, 40 + u, 24 + v, ri(2, 6), ri(1, 3), ri(18, 22))
    for j in range(19):
        x, y = ri(14, 66), ri(19, 36)
        for k in range(4):
            u, v = x + ri(-6, 6), y - ri(3, 13)
            line(brush, (x, y, u, v), ri(25, 29), 2)
            oval(brush, u, v, 1, 1, ri(30, 34) if l != 2 else ri(98, 101))
    for i in range(8 + l * 3):
        x, y = (32, 30) if not i else (ri(2, w - 8), ri(2, h - 6))
        if all(cells[(y + j) * w + x + k] < 48 for k in range(5) for j in range(3)):
            place(coral, x, y)

    def clear(x, y):
        return all(
            ((x - u) / (a + 46)) ** 2 + ((y - v) / (b + 46)) ** 2 > 1
            for u, v, a, b in [m[280 + 4 * i : 284 + 4 * i] for i in range(n)]
        )

    spots = [(449, 363)]
    for j in range(2, 24):
        for _ in range(500):
            x, y = ri(64, w * 16 - 64), ri(70, h * 16 - 70)
            if clear(x, y) and all(hypot(x - u, y - v) > 145 for u, v in spots):
                spots.append((x, y))
                break
        if len(spots) >= 9 + 2 * l:
            break
    # All schools must be reachable and outside harbor refuge.
    spots = [
        (x, y) for x, y in spots if all(hypot(x - u * 16, y - v * 16 - 131) > 100 for u, v in groups[0])
    ]
    m[261] = len(spots)
    for j, (x, y) in enumerate(spots):
        m[400 + 3 * j : 403 + 3 * j] = [x, y, ([0, 2, 4, 6, 8, 3, 5, 6, 8][l - 1] + (j * 5 + 4) % 8)]
    data = b"".join(words(i, 0) for i in cells) + b"".join(tiles)
    assert len(data) <= 196608, len(data)
    from lanes import lanes

    lanes(m)
    return data.ljust(196608, b"\0") + details.bank()


def craft(l, i):
    im, d = canvas(64, 64)
    a = i * pi / 8 if i < 16 else (i - 16) * pi / 4

    def pt(x, y, z=0):
        return (round(32 + x * cos(a) - y * sin(a)), round(38 + 0.74 * (x * sin(a) + y * cos(a)) - z))

    def shape(points, z, c):
        poly(d, [pt(x, y, z) for x, y in points], c)

    if i < 16:
        hull = [(-21, -10), (5, -12), (17, -8), (26, 0), (17, 8), (5, 12), (-21, 10)]
        oval(d, 34, 43, 21, 9, 17)
        for j in range(12):
            shape(hull, j, [1, 2, 3, 11, 11, 77, 89, 91, 94, 7, 67, 70][j])
        for x in range(-18, 19, 4):
            line(d, (*pt(x, -7, 11), *pt(x, 7, 11)), 68)
        for j in range(12, 25):
            shape(
                [(-10, -8), (6, -8), (6, 8), (-10, 8)],
                j,
                7 if j < 16 or j == 23 else 2 if j in (16, 22) else 84,
            )
        for x in [-10, -2, 6]:
            for y in [-8, 8]:
                line(d, (*pt(x, y, 15), *pt(x, y, 22)), 7, 2)
        for j, c in enumerate([1, 11, 10]):
            shape([(-12, -10), (9, -10), (9, 10), (-12, 10)], 24 + j, c)
        line(d, (*pt(-5, 0, 25), *pt(-5, 0, 37)), 1, 2)
        u, v = pt(-5, 0, 37)
        poly(d, [(u, v), (u - 11, v + 2), (u, v + 5)], 9)
        oval(d, *pt(15, 0, 13), 4, 3, 2)
        line(d, (*pt(15, 0, 14), *pt(26, 0, 17)), 5, 3)
        for y in (-10, 10):
            oval(d, *pt(-16, y, 10), 3, 3, 1)
            oval(d, *pt(-16, y, 10), 1, 1, 7)
    elif i < 24:
        if l == 5:
            for j in range(7):
                oval(d, 32 - j, 34 - j, 29 - j, 26 - j, 104 + j)
            for u in [13, 51]:
                oval(d, u, 38, 9, 10, 1)
                oval(d, u, 39, 7, 7, 10)
                oval(d, u, 39, 2, 6, 1)
            oval(d, 32, 36, 9, 13, 13)
            oval(d, 32, 36, 7, 11, 9 if i % 2 else 11)
            oval(d, 32, 36, 4, 8, 7)
            for u in range(13, 55, 7):
                line(d, (u, 51, u + 3, 59, u + 7, 52), 106, 4)
        else:
            col = [0, 80, 88, 88, 112, 0, 96, 64, 112, 104][l]
            shape([(-16, 0), (-31, -12), (-27, 0), (-30, 12)], 0, col + 2)
            shape([(3, 0), (-11, -23), (12, -5), (12, 5), (-11, 23)], 1, col + 3)
            for j in range(8):
                shape(
                    [
                        (-27, 0),
                        (-6, -10 + j // 2),
                        (14, -10 + j // 2),
                        (26, 0),
                        (14, 10 - j // 2),
                        (-6, 10 - j // 2),
                    ],
                    j,
                    col + [1, 7, 7, 2, 3, 4, 4, 5][j],
                )
            if l == 2:
                shape([(17, -18), (24, -18), (24, 18), (17, 18)], 6, 92)
            if l == 6:
                shape([(-21,0),(-13,-14),(23,0),(-13,14)], 8, 7)
            if l == 7:
                for u in (-12,-4,4,12):
                    shape([(u,-9),(u+6,-6),(u+6,6),(u,9)], 9, 69)
            if l == 8:
                for side in (-1,1):
                    shape([(-24,side*6),(-14,side*19),(5,side*8)], 7, 15)
            if l == 9:
                shape([(-21,0),(-5,-29),(18,0),(-5,29)], 7, 107)
                for side in (-1,1):
                    line(d, (*pt(-5,side*27,7), *pt(18,0,7)), 15, 2)
                oval(d,*pt(12,0,10),5,4,9)
            if l == 4:
                for s in [-1, 1]:
                    poly(d, [pt(8, s * 6, 6), pt(-16, s * 15, 24), pt(1, s * 10, 5)], 15)
            poly(d, [pt(4, 0, 7), pt(-9, 0, 24), pt(-7, 0, 7)], col + 1)
            for s in (-1, 1):
                oval(d, *pt(19, s * (16 if l == 2 else 5), 7), 2, 2, 11)
    elif i < 28:
        for j in range(3):
            r = (i * 6 + j * 8) % 24 + 4
            d.arc((32 - r, 45 - r // 3, 32 + r, 45 + r // 3), 15, 323, 7)
        u = 21 + (i - 24) * 6
        v = 35 - round(14 * sin((i - 24) * pi / 3))
        oval(d, u, v, 8, 4, 2)
        poly(d, [(u - 6, v), (u - 13, v - 3), (u - 10, v + 6)], 2)
        line(d, (u - 4, v + 2, u + 5, v + 2), 15)
        oval(d, u + 4, v - 1, 1, 1, 7)
        # A fish and its reflection share a sprite. Reflect about the surface
        # at row 45, compress vertically and shear each scanline with the jump.
        for row in range(v - 5, v + 7):
            dest = 46 + round((45 - row) * 0.57)
            for col in range(u - 13, u + 9):
                ink = im.getpixel((col, row))
                if ink in (2, 15):
                    dx = round(1.6 * sin(dest * 1.9 + i))
                    if not im.getpixel((col + dx, dest)):
                        d.point((col + dx, dest), 185 if ink == 2 else 215)
        for j in range(12):
            oval(d, ri(14, 50), ri(30, 46), 1, 1, 7)
    elif i == 28:
        line(d, (10, 48, 51, 48), 1, 4)
        line(d, (9, 47, 51, 47), 9, 2)
        poly(d, [(30, 6), (14, 38), (39, 42)], 7)
        poly(d, [(30, 10), (19, 31), (36, 36)], 11)
        line(d, (30, 6, 40, 47), 1, 2)
        oval(d, 44, 31, 3, 3, 69)
        line(d, (44, 33, 47, 47), 2, 3)
    elif i == 29:
        for j in range(44):
            t = ri(0, 62)
            line(d, (t, ri(15, 47), t + ri(1, 6), ri(26, 36)), R.choice([7, 38, 252]))
    elif i in (30, 31) and l == 6:
        # A pair of porpoises cresting and sounding in the wind channel.
        y = 32 if i == 30 else 41
        d.arc((6,39,56,46), 0, 180, 7, 2)
        poly(d, [(10,y+5),(20,y-4),(21,y-13),(28,y-7),(37,y-6),
                 (49,y+1),(54,y+1),(50,y+4),(36,y+2),(14,y+9)], 2)
        poly(d, [(14,y+5),(29,y-5),(42,y-3),(50,y+2),(29,y)], 84)
        oval(d,42,y-1,1,1,7)
    elif i in (30, 31) and l == 7:
        oval(d,32,43,19,4,19)
        d.rectangle((20,22,44,42),68,outline=1)
        for x in (21,39):
            d.rectangle((x,23,x+4,41),9)
        line(d,(20,29,44,29),1,2)
        d.rectangle((29,28,34,34),7)
        if i == 30:
            line(d,(39,11,39,23),7)
            line(d,(33,17,45,17),7)
    elif i in (30, 31):
        for j in range(1, 57):
            u = 32 + int(13 * sin(j / 11 + i))
            r = 2 + j // 7
            oval(d, u, j, r, r, 105)
            oval(d, u - 2, j, r - 2, r - 2, 109)
            oval(d, u + r - 2, j, 2, 1, 99)
    elif i in (32, 33):
        oval(d, 32, 34, 11, 6, 1)
        oval(d, 32, 30, 8, 8, 11)
        oval(d, 30, 27, 4, 3, 10)
        line(d, (32, 21, 32, 16), 1, 3)
        oval(d, 32, 15, 3, 3, 9 if i == 32 else 7)
    elif i == 34:
        for r in [29, 26, 21]:
            d.ellipse((32 - r, 32 - r, 32 + r, 32 + r), outline=10 if r != 26 else 7, width=2)
        line(d, (32, 14, 32, 36), 11, 5)
        oval(d, 32, 43, 3, 3, 11)
    elif i in (35, 36):
        line(d, (21, 29 + i % 2 * 8, 27, 30, 32, 35, 37, 30, 43, 29 + i % 2 * 8), 1, 4)
        line(d, (21, 28 + i % 2 * 8, 27, 29, 32, 34, 37, 29, 43, 28 + i % 2 * 8), 7, 3)
    elif i == 37:
        for j in range(40):
            t = ri(0, 628) / 100
            r = ri(3, 29)
            oval(
                d, 32 + int(r * cos(t)), 32 + int(r * sin(t)), ri(1, 4), ri(1, 4), R.choice([7, 9, 10, 11])
            )
    elif i == 38:
        oval(d, 32, 32, 5, 5, 1)
        oval(d, 32, 32, 3, 3, 9)
    else:
        for j in range(15):
            x, y = ri(4, 63), ri(0, 54)
            line(d, (x, y, x - 4, y + 8), 86)
    return im


def fleet(l):
    ims = [craft(l, i) for i in range(40)]
    data = bytearray()
    for i, im in enumerate(ims):
        r = 8 if i == 38 else 16 if i in (32, 33, 35, 36) else 32
        data += im.crop((32 - r, 32 - r, 32 + r, 32 + r)).tobytes().ljust(4096, b"\0")
    for im in ims[:24] + [ims[28]]:
        data += (
            im.crop((0, 0, 64, 56)).resize((64, 20), 0).transpose(Image.Transpose.FLIP_TOP_BOTTOM).tobytes()
        )
    assert len(data) <= 196608
    return data.ljust(196608, b"\0")


def title():
    im, d = canvas(640, 400)
    for y in range(400):
        line(d, (0, y, 639, y), 128 + y * 39 // 205 if y < 205 else 168 + (y - 205) * 15 // 195)
    oval(d, 473, 151, 47, 47, 8)
    oval(d, 473, 151, 41, 41, 7)
    for j in range(55):
        u, v = ri(0, 620), ri(14, 188)
        for k in range(6):
            oval(d, u + ri(-39, 39), v, ri(10, 27), ri(1, 6), ri(162, 167))
    for j in range(3):
        for x in range(640):
            h = max(
                0,
                int(
                    (
                        abs(x - 399) / 7
                        + 12
                        + 15 * sin(x / 62 + j)
                        + 9 * sin(x / 28 + j)
                        + 4 * sin(x / 9 + j)
                        + ri(0, 3)
                    )
                    * (3 - j)
                    / 2
                ),
            )
            line(d, (x, 205, x, 205 - h), 85 - 2 * j)
    for _ in range(3800):
        x, y = ri(0, 639), ri(206, 399)
        line(d, (x, y, x + ri(1, 26), y), ri(169, 183) if abs(x - 464) > ri(5, 75) else ri(163, 167))
    for x, y in [(42, 260), (88, 253), (581, 235), (617, 232)]:
        hut(d, x, y)
    for x, y, s, a in [(18, 277, 101, 41), (124, 273, 61, -17), (606, 266, 85, -32), (623, 288, 114, 22)]:
        palm(d, x, y, s, a)
    for j in range(4):
        x, y = 449 + j * 21, 156 + j % 2 * 11
        line(d, (x, y, x + 5, y + 3, x + 10, y - 1), 1, 2)
    for x, y in [(149, 317), (502, 287)]:
        # Distorted silhouette below the waterline, painted behind the hull.
        for j in range(0, 41):
            if j % 5 == 3:
                continue
            u = x + round(3 * sin(j * 1.6))
            w = round(37 * (1 - j / 41))
            line(d, (u - w, y + 11 + j, u + w, y + 11 + j), 168 if j < 5 else (163 if j % 3 else 181))
            if j > 6:
                line(d, (u - w, y + 11 + j, u - 2, y + 11 + j), 166 if j % 3 else 183)
        poly(d, [(x - 37, y), (x + 44, y), (x + 29, y + 11), (x - 25, y + 11)], 1)
        line(d, (x - 32, y + 3, x + 40, y + 3), 11, 3)
        line(d, (x, y, x, y - 86), 2, 3)
        poly(d, [(x - 3, y - 80), (x - 40, y - 8), (x - 3, y - 4)], 7)
        poly(d, [(x + 3, y - 69), (x + 36, y - 6), (x + 3, y - 8)], 9)
    logo, ink = canvas(640, 400)
    for i, ch in enumerate("REEF"):
        glyph(ink, 159 + 84 * i, 47, ch, 255, 14)
    outline = logo.filter(ImageFilter.MaxFilter(11))
    for y in range(12, -1, -1):
        im.paste(1, (0, y), outline)
    im.paste(17, (0, 7), logo)
    im.paste(15, (0, 4), logo)
    im.paste(64, (0, 2), logo)
    fill, fd = canvas(640, 400)
    for y in range(47, 146):
        line(fd, (0, y, 639, y), 7 if y < 66 else 8 if y < 92 else 127 - (y - 92) // 10)
    im.paste(fill, (0, 0), logo)
    for x, y in [(161, 61), (260, 50), (483, 47), (326, 138)]:
        poly(
            d,
            [
                (x - 13, y),
                (x - 2, y - 2),
                (x, y - 15),
                (x + 2, y - 2),
                (x + 13, y),
                (x + 2, y + 2),
                (x, y + 15),
                (x - 2, y + 2),
            ],
            7,
        )
    return im


def generate(out):
    backdrop = title()
    (out / "COMMON.PAK").write_bytes(common(backdrop))
    for l in range(len(routes) + 1):
        p = palette(l)
        m = [0] * 1024
        m[:256] = list(map(color, p))
        m[270:273] = [0x5246, 1, l]
        for y in range(16):
            for x in range(16):
                r = hypot(x - 7, y - 7)
                v = (
                    1
                    if 5 <= r < 6 or (r < 2 or r > 4) and (x == 7 or y == 7)
                    else 2
                    if 4.5 <= r <= 6.6
                    else 0
                )
                m[600 + 4 * y + x // 4] |= v << (12 - x % 4 * 4)
        data = bank(l, m, out)
        if l:
            lut = bytearray()
            for s, (r, g, b) in enumerate(p):
                tone = 0 if r + g + b < 270 else 3 if r > g * 1.45 else 1 if b > r else 2
                lut += bytes(184 + 16 * tone + d - 16 if s and 16 <= d < 32 else d for d in range(256))
            terrain = world(l, m)
            data += lut + fleet(l) + terrain
            (out / f"C{l}.MAP").write_bytes(chart(m, terrain))
        else:
            data += backdrop.tobytes().ljust(262144, b"\0")
        name = f"L{l}.PAK" if l else "TITLE.PAK"
        for j in range(len(data) // 65536):
            w = np.frombuffer(data[j * 65536 : j * 65536 + 65536], dtype="<u2")
            m[700 + 2 * j : 702 + 2 * j] = [int(w.sum()) & 65535, int(w.cumsum().sum()) & 65535]
        crc = 65535
        for v in m[:1023]:
            crc ^= v & 65535
            for _ in range(16):
                crc = ((crc << 1) ^ (4129 if crc & 32768 else 0)) & 65535
        m[1023] = crc
        assert len(m) == 1024
        (out / name).write_bytes(words(*m) + data)
        print(name, len(data) + 2048)


def chart(m, terrain):
    """Trace the actual tile art, including piers and shallows, at chart scale."""
    w, h = m[256:258]
    cells = np.frombuffer(terrain, "<u2", w * h * 2)[::2].reshape(h, w)
    tiles = np.frombuffer(terrain, "u1", (int(cells.max()) + 1) * 256, 4 * w * h)
    sea = tiles.reshape(-1, 16, 16)[cells].transpose(0, 2, 1, 3).reshape(h * 16, w * 16)
    sea[sea == 0] = 19
    im, d = canvas(640, 400)
    d.rectangle((0, 0, 639, 399), 1)
    im.paste(Image.fromarray(sea).resize((576, 352), Image.Resampling.NEAREST), (32, 24))
    d.rectangle((30, 22, 609, 377), outline=9)
    for x in range(32, 609, 32):
        for y in range(24, 377, 32):
            d.line((x-2, y, x+2, y), 5)
            d.line((x, y-2, x, y+2), 5)
    for i in range(m[258]):
        x, y = m[280 + i*4:282 + i*4]
        x, y = 32 + x*36//w, 24 + (y+115)*22//h
        d.ellipse((x-6, y-6, x+6, y+6), fill=1, outline=9)
        glyph(d, x-2, y-3, "H", 9)
    return im.tobytes()
