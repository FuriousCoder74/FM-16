#!/usr/bin/env python3
"""Generate Apex Circuit's art, palette, track and lookup tables.

Everything is drawn here from code, so there are no binary sources.
Outputs, written to the directory given as the first argument:

  art.bin    VRAM blob streamed from disk to VRAM offset ART_BASE
  consts.inc FuryASM constants (include first)
  tables.inc FuryASM palette, DRAM tables, track and objects
  scores.bin initial SCORES.DAT
"""
import math
import sys
from pathlib import Path

out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)

# ---------------------------------------------------------------- geometry
ART_BASE = 0x20000          # VRAM offset where art.bin lands
H = 128                     # camera height: lateral texels per pixel = H/dy
F = 256                     # focal length in logical pixels
ZK = H * F                  # depth for screen line dy is ZK/dy
HORIZON = 71                # logical row of dy = 0
DY_MIN = 8                  # rows above this are haze
DY_MAX = 128                # bottom row 199
U_CENTER = 2048             # road center in texture texels
ROAD_HALF = 128
RUMBLE = 16
LAP = 32768                 # track length in texels (power of two)
CURV_SHIFT = 6              # curvature table entry per 64 texels

# ---------------------------------------------------------------- palette
palette = [0] * 256
used = {}


def rgb565(r, g, b):
    return (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)


def fixed(index, rgb):
    palette[index] = rgb565(*rgb)
    used[rgb] = index


fixed(0, (0, 0, 0))            # transparent key everywhere
fixed(1, (90, 150, 230))       # SKY, rewritten per line by the raster table
fixed(2, (62, 118, 54))        # FARGRASS beyond the road texture
fixed(3, (248, 248, 248))      # text white
fixed(4, (255, 220, 40))       # text yellow
fixed(5, (255, 70, 60))        # text red
fixed(6, (90, 230, 255))       # text cyan
fixed(7, (16, 20, 48))         # text shadow
fixed(8, (110, 240, 90))       # text green
next_free = [16]


def col(rgb):
    rgb = tuple(max(0, min(255, int(v))) for v in rgb)
    if rgb in used:
        return used[rgb]
    i = next_free[0]
    if i > 255:
        raise SystemExit('palette full')
    next_free[0] += 1
    palette[i] = rgb565(*rgb)
    used[rgb] = i
    return i


def shade(rgb, k):
    return tuple(min(255, max(0, int(v * k))) for v in rgb)


# ---------------------------------------------------------------- canvas
class Canvas:
    def __init__(self, w, h, fill=0):
        self.w, self.h = w, h
        self.p = bytearray([fill]) * (w * h)

    def put(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.p[y * self.w + x] = c

    def get(self, x, y):
        return self.p[y * self.w + x]

    def rect(self, x0, y0, x1, y1, c):
        for y in range(max(0, y0), min(self.h, y1)):
            for x in range(max(0, x0), min(self.w, x1)):
                self.p[y * self.w + x] = c

    def ellipse(self, cx, cy, rx, ry, c):
        for y in range(int(cy - ry) - 1, int(cy + ry) + 2):
            for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
                if ((x + .5 - cx) / rx) ** 2 + ((y + .5 - cy) / ry) ** 2 <= 1:
                    self.put(x, y, c)

    def poly(self, pts, c):
        ys = [p[1] for p in pts]
        for y in range(int(min(ys)), int(max(ys)) + 1):
            yc = y + .5
            xs = []
            for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]):
                if (y0 <= yc < y1) or (y1 <= yc < y0):
                    xs.append(x0 + (yc - y0) * (x1 - x0) / (y1 - y0))
            xs.sort()
            for a, b in zip(xs[::2], xs[1::2]):
                for x in range(int(math.ceil(a - .5)), int(math.floor(b - .5)) + 1):
                    self.put(x, y, c)

    def blit(self, other, ox, oy):
        for y in range(other.h):
            for x in range(other.w):
                v = other.get(x, y)
                if v:
                    self.put(ox + x, oy + y, v)

    def crop(self, x0, y0, w, h):
        c = Canvas(w, h)
        for y in range(h):
            for x in range(w):
                c.p[y * w + x] = self.get(x0 + x, y0 + y)
        return c

    def mirrored(self):
        c = Canvas(self.w, self.h)
        for y in range(self.h):
            for x in range(self.w):
                c.p[y * self.w + x] = self.get(self.w - 1 - x, y)
        return c


# 5x7 glyphs in the same row format as the FuryOS ROM font.
GLYPHS = {
    'A': '0e11111f111111', 'B': '1e11111e11111e', 'C': '0f10101010100f', 'D': '1e11111111111e',
    'E': '1f10101e10101f', 'F': '1f10101e101010', 'G': '0f10101711110f', 'H': '1111111f111111',
    'I': '0e04040404040e', 'J': '0702020212120c', 'K': '11121418141211', 'L': '1010101010101f',
    'M': '111b1515111111', 'N': '11191513111111', 'O': '0e11111111110e', 'P': '1e11111e101010',
    'Q': '0e11111115120d', 'R': '1e11111e141211', 'S': '0f10100e01011e', 'T': '1f040404040404',
    'U': '1111111111110e', 'V': '11111111110a04', 'W': '11111115151b11', 'X': '11110a040a1111',
    'Y': '11110a04040404', 'Z': '1f01020408101f', '0': '0e11131519110e', '1': '040c040404040e',
    '2': '0e11010204081f', '3': '1e01010e01011e', '4': '02060a121f0202', '5': '1f10101e01011e',
    '6': '0e10101e11110e', '7': '1f010204080808', '8': '0e11110e11110e', '9': '0e11110f01010e',
    '-': '0000001f000000', '.': '00000000000c0c', '>': '00100804081000', '?': '0e110102040004',
    '/': '01010204081010', ':': '000c0c000c0c00', '!': '04040404040004', "'": '04040800000000',
    '<': '01020408040201', '=': '00001f001f0000', '%': '19190204081313', '+': '0004041f040400',
}


def glyph_rows(ch):
    return bytes.fromhex(GLYPHS.get(ch, '00' * 7))


def draw_text(cv, x, y, text, c, scale=1, shadow=None, spacing=6):
    for i, ch in enumerate(text):
        rows = glyph_rows(ch)
        for gy, row in enumerate(rows):
            for gx in range(5):
                if row >> (4 - gx) & 1:
                    px, py = x + (i * spacing + gx) * scale, y + gy * scale
                    if shadow is not None:
                        cv.rect(px + scale // 2 + 1, py + scale // 2 + 1,
                                px + scale + scale // 2 + 1, py + scale + scale // 2 + 1, shadow)
        for gy, row in enumerate(rows):
            for gx in range(5):
                if row >> (4 - gx) & 1:
                    px, py = x + (i * spacing + gx) * scale, y + gy * scale
                    cv.rect(px, py, px + scale, py + scale, c)


# ---------------------------------------------------------------- VRAM blob
blob = bytearray()
equ = {}


def place(name, data, align=4):
    while len(blob) % align:
        blob.append(0)
    equ[name] = ART_BASE + len(blob)
    blob.extend(data)
    return equ[name]


def tiles_from(cv, size=16):
    """Split a canvas into deduplicated tiles. Returns (atlas bytes, map words)."""
    cols, rows = cv.w // size, cv.h // size
    seen, atlas, entries = {}, bytearray(), []
    for ty in range(rows):
        for tx in range(cols):
            t = bytes(cv.crop(tx * size, ty * size, size, size).p)
            if t not in seen:
                seen[t] = len(seen)
                atlas.extend(t)
            entries += [seen[t], 0]
    return atlas, entries, len(seen)


# Road texture: u across the track, v along it. The base pattern repeats
# every 64 texels: grass bands, road shade, rumble blocks and lane dashes
# all change together at v = 32. A line whose ground spacing (dz texels)
# approaches half that period can't resolve the stripes and they shimmer,
# so the texture holds the pattern at several contrasts, each texel mixed
# toward its column's average. Nearby lines use full contrast and the
# stripes fade smoothly toward the horizon. Lane dashes keep full contrast
# at every level, so the lanes run all the way to the horizon.
FADE_LEVELS = (1, .7, .45, .25)          # 64 rows each
DZ_FULL, DZ_FLAT = 6, 20                 # dz where the fade starts and ends
GRASS_RGB, GRASS_DRGB = (74, 168, 58), (58, 142, 46)
ROAD_RGB, ROAD_DRGB = (118, 118, 128), (106, 106, 116)
RUMBLE_RRGB, RUMBLE_WRGB = (214, 36, 36), (240, 240, 240)
LANE_RGB = (236, 236, 228)
GRASS_L, GRASS_D = col(GRASS_RGB), col(GRASS_DRGB)
ROAD_L, ROAD_D = col(ROAD_RGB), col(ROAD_DRGB)
RUMBLE_R, RUMBLE_W = col(RUMBLE_RRGB), col(RUMBLE_WRGB)
LANE = col(LANE_RGB)


def mix(a, b, k=.5):
    return tuple(x + (y - x) * k for x, y in zip(a, b))


def column(rel):
    """The (near, far) colors of one road column: v < 32 and v >= 32."""
    if -ROAD_HALF <= rel < ROAD_HALF:
        return ROAD_RGB, ROAD_DRGB
    if -ROAD_HALF - RUMBLE <= rel < ROAD_HALF + RUMBLE:
        return RUMBLE_RRGB, RUMBLE_WRGB
    return GRASS_RGB, GRASS_DRGB


road = Canvas(255 * 16, 64 * len(FADE_LEVELS))
for u in range(road.w):
    rel = u - U_CENTER
    near, far = column(rel)
    avg = mix(near, far)
    lane = -ROAD_HALF <= rel < ROAD_HALF and any(-2 <= rel - m < 2 for m in (-64, 0, 64))
    for level, k in enumerate(FADE_LEVELS):
        cn = LANE if lane else col(mix(avg, near, k))
        cf = col(mix(avg, far, k))
        for v in range(64):
            road.p[(level * 64 + v) * road.w + u] = cn if v < 32 else cf
atlas, entries, n = tiles_from(road)
place('ROAD_TILES', atlas)
place('ROAD_MAP', b''.join(w.to_bytes(2, 'little') for w in entries))
equ['ROAD_MAP_W'] = 255
equ['ROAD_MAP_H'] = road.h // 16

# Mountains: a far snowy range and nearer wooded hills, 1024 texels around.
MW = 1024
mount = Canvas(MW + 320, 32)
far_rock, far_dark = (112, 120, 176), (88, 96, 150)
snow, snow_shade = (240, 244, 255), (196, 206, 236)
hill, hill_dark = (52, 104, 86), (40, 84, 70)
treeline = (30, 70, 52)


def ridge(x, waves):
    return sum(a * math.sin(2 * math.pi * (f * x / MW) + p) for a, f, p in waves)


far_w = [(6, 3, .3), (4, 7, 1.7), (2.2, 13, .9), (1.2, 29, 2.2)]
near_w = [(3, 5, 2.1), (2, 11, .4), (1, 23, 1.3)]
for x in range(MW):
    hf = 15 + ridge(x, far_w)
    slope = ridge(x + 1, far_w) - ridge(x - 1, far_w)
    top = 31 - max(2, min(30, hf))
    for y in range(int(top), 32):
        depth = y - top
        if depth < 4 and hf > 17:
            c = snow if slope < 0 else snow_shade
        else:
            c = far_rock if slope < 0 else far_dark
        mount.put(x, y, col(c))
    hn = 7 + ridge(x, near_w)
    nslope = ridge(x + 1, near_w) - ridge(x - 1, near_w)
    ntop = 31 - max(1, min(16, hn))
    for y in range(int(ntop), 32):
        mount.put(x, y, col(hill if nslope < 0 else hill_dark))
    for y in range(28 + (x * 7 % 3 == 0), 32):
        mount.put(x, y, col(treeline))
for x in range(320):
    for y in range(32):
        mount.put(MW + x, y, mount.get(x, y))
atlas, entries, n = tiles_from(mount)
place('MOUNT_TILES', atlas)
place('MOUNT_MAP', b''.join(w.to_bytes(2, 'little') for w in entries))
equ['MOUNT_MAP_W'] = mount.w // 16
equ['MOUNT_MAP_H'] = 2
equ['MOUNT_WIDTH'] = MW

# Font atlas: glyphs 32..95 in 8x8 cells, one 512x8 strip per color.
FONT_COLORS = [3, 4, 5, 6]
font = bytearray()
for c in FONT_COLORS:
    strip = Canvas(512, 8)
    for g in range(64):
        rows = glyph_rows(chr(32 + g))
        for gy, row in enumerate(rows):
            for gx in range(5):
                if row >> (4 - gx) & 1:
                    strip.put(g * 8 + gx + 2, gy + 1, 7)
        for gy, row in enumerate(rows):
            for gx in range(5):
                if row >> (4 - gx) & 1:
                    strip.put(g * 8 + gx + 1, gy, c)
    font.extend(strip.p)
place('FONT', font)

# Title logo, 256x24.
logo = Canvas(256, 24)
LOGO_HI, LOGO_LO = col((255, 214, 60)), col((236, 96, 30))
LOGO_SH = col((60, 20, 40))
draw_text(logo, 4, 1, 'APEX', LOGO_SH, scale=3, spacing=6)
draw_text(logo, 2, 0, 'APEX', LOGO_HI, scale=3, spacing=6)
for y in range(12, 21):
    for x in range(256):
        if logo.get(x, y) == LOGO_HI:
            logo.put(x, y, LOGO_LO)
draw_text(logo, 82, 8, 'CIRCUIT', LOGO_SH, scale=2, spacing=6)
draw_text(logo, 80, 7, 'CIRCUIT', col((250, 250, 250)), scale=2, spacing=6)
place('LOGO', logo.p)
equ['LOGO_W'] = 256
equ['LOGO_H'] = 24

# ---------------------------------------------------------------- cars
TIRE, TIRE_HI = col((22, 22, 26)), col((62, 62, 70))
METAL, DARK = col((90, 92, 100)), col((40, 40, 46))
LIGHT = col((255, 40, 30))
SHADOW = col((24, 40, 24))
LIVERIES = [
    ((222, 30, 36), (248, 248, 248), (255, 220, 40)),   # player: red and white
    ((40, 90, 220), (240, 240, 240), (250, 250, 250)),  # blue
    ((250, 200, 30), (30, 30, 36), (40, 160, 255)),     # yellow
    ((30, 160, 80), (240, 240, 240), (255, 120, 40)),   # green
    ((140, 60, 200), (255, 220, 60), (240, 240, 240)),  # purple
    ((255, 120, 20), (20, 60, 160), (255, 255, 255)),   # orange
]


def car(livery, view):
    """64x32 rear view. view -1, 0, +1 shifts the upper body for steering."""
    body, wing, helmet = livery
    cb, cw, ch = col(body), col(wing), col(helmet)
    cbd = col(shade(body, .7))
    cv = Canvas(64, 32)
    cv.ellipse(32, 29.5, 31, 2.8, SHADOW)
    s = view * 3
    # rear tires
    for x0 in (3, 47):
        cv.rect(x0, 12, x0 + 14, 30, TIRE)
        cv.rect(x0 + 1, 11, x0 + 13, 12, TIRE)
        for y in range(14, 29, 3):
            cv.rect(x0 + 2, y, x0 + 12, y + 1, TIRE_HI)
    # sidepods and engine cover
    cv.poly([(17, 27), (17 + s, 16), (24 + s, 9), (40 + s, 9), (47 + s, 16), (47, 27)], cb)
    cv.poly([(17, 27), (17 + s, 21), (47 + s, 21), (47, 27)], cbd)
    # diffuser, exhaust and rain light
    cv.rect(20, 25, 44, 29, DARK)
    for x in range(22, 43, 4):
        cv.rect(x, 25, x + 2, 29, METAL)
    cv.rect(29, 21, 35, 24, LIGHT)
    # helmet above the engine cover
    cv.ellipse(32 + s * 1.5, 6, 5, 4.5, ch)
    cv.rect(28 + int(s * 1.5), 6, 37 + int(s * 1.5), 8, DARK)
    # rear wing and endplates
    cv.rect(7 + s, 8, 57 + s, 12, cw)
    cv.rect(7 + s, 11, 57 + s, 12, col(shade(wing, .75)))
    cv.rect(6 + s, 6, 9 + s, 15, cb)
    cv.rect(55 + s, 6, 58 + s, 15, cb)
    cv.rect(30 + s, 12, 34 + s, 17, DARK)
    return cv


cars = bytearray()
for liv in LIVERIES:
    for view in (0, -1, 1):
        cars.extend(car(liv, view).p)
place('CARS', cars)
equ['CAR_BYTES'] = 2048
equ['LIVERY_BYTES'] = 3 * 2048

# Explosion, three frames of 64x32.
FIRE = [col(c) for c in ((255, 250, 180), (255, 210, 40), (255, 130, 20), (220, 50, 20))]
SMOKE = [col(c) for c in ((70, 70, 76), (110, 110, 118))]
boom = bytearray()
for frame in range(3):
    cv = Canvas(64, 32)
    r = 9 + frame * 4
    pts = [(32, 22), (20, 20), (44, 19), (26, 14), (40, 13), (32, 10)]
    for i, (x, y) in enumerate(pts):
        rr = r - i % 3 * 2
        cv.ellipse(x + (frame - 1) * (i % 2 * 2 - 1) * 3, y - frame * 2, rr * 1.1, rr * .8,
                   SMOKE[i % 2] if frame == 2 else FIRE[3])
    for i, (x, y) in enumerate(pts[:5]):
        rr = (r - 3 - i % 3 * 2) * (1 if frame < 2 else .6)
        if rr > 1:
            cv.ellipse(x, y - frame, rr, rr * .7, FIRE[2])
            cv.ellipse(x, y - frame, rr * .6, rr * .45, FIRE[1])
            if frame < 2:
                cv.ellipse(x, y - frame, rr * .3, rr * .25, FIRE[0])
    boom.extend(cv.p)
place('BOOM', boom)

# ---------------------------------------------------------------- roadside
POST, POST_D = col((150, 150, 158)), col((96, 96, 104))
WOOD = col((110, 72, 40))


def billboard(text, bg, fg, edge):
    cv = Canvas(128, 64)
    cv.rect(18, 36, 24, 64, POST_D)
    cv.rect(104, 36, 110, 64, POST_D)
    cv.rect(19, 36, 22, 64, POST)
    cv.rect(105, 36, 108, 64, POST)
    cv.rect(2, 4, 126, 40, col(edge))
    cv.rect(5, 7, 123, 37, col(bg))
    w = len(text) * 6 * 3 - 3
    draw_text(cv, 64 - w // 2, 12, text, col(fg), scale=3, shadow=col(shade(bg, .45)))
    return cv


def chevron():
    cv = Canvas(64, 64)
    cv.rect(29, 34, 35, 64, POST_D)
    cv.rect(30, 34, 33, 64, POST)
    cv.rect(6, 6, 58, 36, col((24, 24, 28)))
    yel = col((255, 210, 30))
    for k in range(3):
        x = 14 + k * 14
        cv.poly([(x + 10, 10), (x + 4, 10), (x - 4, 21), (x + 4, 32), (x + 10, 32), (x + 2, 21)], yel)
    return cv


def tree():
    cv = Canvas(64, 64)
    cv.ellipse(32, 61, 18, 2.5, SHADOW)
    cv.rect(29, 46, 35, 62, WOOD)
    greens = [col(c) for c in ((24, 90, 40), (34, 116, 52), (50, 140, 64))]
    for i, (y0, w) in enumerate(((2, 9), (12, 15), (22, 21), (32, 27))):
        cv.poly([(32, y0), (32 - w, y0 + 18), (32 + w, y0 + 18)], greens[0])
        cv.poly([(32, y0 + 2), (32 - w + 5, y0 + 17), (32, y0 + 17)], greens[1])
        cv.poly([(31, y0 + 3), (32 - w + 9, y0 + 15), (29, y0 + 15)], greens[2])
    return cv


def gantry():
    cv = Canvas(256, 64)
    for x0 in (2, 246):
        cv.rect(x0, 8, x0 + 8, 64, POST_D)
        cv.rect(x0 + 2, 8, x0 + 5, 64, POST)
    black, white = col((20, 20, 24)), col((246, 246, 246))
    for y in range(6, 26):
        for x in range(10, 246):
            cv.put(x, y, black if ((x - 10) // 6 + (y - 6) // 5) % 2 else white)
    cv.rect(84, 8, 172, 24, col((200, 20, 30)))
    draw_text(cv, 92, 9, 'FINISH', col((255, 255, 255)), scale=2, spacing=6)
    return cv


roadside = {}


def add_art(name, cv):
    roadside[name] = place(name, cv.p)


boards = [('FM-16', (200, 24, 32), (255, 255, 255), (250, 250, 250)),
          ('PRISM', (90, 40, 170), (255, 220, 60), (240, 240, 240)),
          ('CLOVER', (20, 130, 70), (255, 255, 255), (250, 230, 60)),
          ('FURYOS', (24, 70, 180), (255, 255, 255), (255, 210, 40))]
for i, b in enumerate(boards):
    cv = billboard(*b)
    add_art(f'BOARD{i}L', cv.crop(0, 0, 64, 64))
    add_art(f'BOARD{i}R', cv.crop(64, 0, 64, 64))
add_art('CHEVRON', chevron())
add_art('TREE', tree())
g = gantry()
for k in range(4):
    add_art(f'GANTRY{k}', g.crop(k * 64, 0, 64, 64))

# Raster tables are placed after the art. Each has 400 rows of two slots.
SKY_TOP, SKY_LOW = (36, 84, 190), (176, 214, 250)
HAZE = (150, 186, 170)


def raster(road_bank):
    t = bytearray()
    for line in range(400):
        y = line // 2
        dy = y - HORIZON
        if line < 2 * HORIZON + 2:
            k = line / (2 * HORIZON + 1)
            c = tuple(int(a + (b - a) * k ** 1.4) for a, b in zip(SKY_TOP, SKY_LOW))
            slot0 = (0x0101, rgb565(*c))
        elif dy < DY_MIN:
            k = min(1, (dy - 1) / (DY_MIN - 2))
            c = tuple(int(a + (b - a) * k) for a, b in zip(HAZE, (62, 118, 54)))
            slot0 = (0x0102, rgb565(*c))
        else:
            slot0 = (0, 0)
        if dy < DY_MIN:
            m = road_bank + DY_MAX * 24           # the blank matrix after line 128
        else:
            m = road_bank + (DY_MAX - dy) * 24
        slot1 = (0x0200 | (m >> 16), m & 0xFFFF)
        for w in slot0 + slot1:
            t += w.to_bytes(2, 'little')
    return bytes(t)


ROADMAT = (0x04000, 0x05000)       # road matrix banks, written at runtime
place('RASTER_A', raster(ROADMAT[0]))
place('RASTER_B', raster(ROADMAT[1]))
assert equ['RASTER_A'] >> 16 == (equ['RASTER_B'] + 3199) >> 16, 'raster tables must share a high word'
equ['ART_BYTES'] = len(blob)
while len(blob) % 512:
    blob.append(0)
equ['ART_SECTORS'] = len(blob) // 512
assert ART_BASE + len(blob) <= 0x100000
(out / 'art.bin').write_bytes(blob)

# ---------------------------------------------------------------- tables
lines = ['; Generated by demos/apex/assets.py. Do not edit.']
for k, v in equ.items():
    lines.append(f'.equ {k},{v}')
consts = dict(ART_BASE=ART_BASE, HORIZON=HORIZON, DY_MIN=DY_MIN, DY_MAX=DY_MAX, U_CENTER=U_CENTER,
              ROAD_HALF=ROAD_HALF, LAP=LAP, ROADMAT_A=ROADMAT[0], ROADMAT_B=ROADMAT[1],
              NLINES=DY_MAX - DY_MIN + 1)
for k, v in consts.items():
    lines.append(f'.equ {k},{v}')


def words(label, data):
    lines.append(f'{label}:')
    for i in range(0, len(data), 16):
        lines.append('.word ' + ','.join(str(w & 0xFFFF) for w in data[i:i + 16]))


(out / 'consts.inc').write_text('\n'.join(lines) + '\n')
lines = ['; Generated by demos/apex/assets.py. Do not edit.', '.section PRAM']
words('PALETTE', palette)
lines.append('.section DRAM')

# Per line tables indexed by dy*2 (entries below DY_MIN are unused).
ztab, dztab, alo, ahi, clo, chi = [0] * 129, [0] * 129, [0] * 129, [0] * 129, [0] * 129, [0] * 129
prev = 0
for dy in range(DY_MAX, DY_MIN - 1, -1):
    z = ZK // dy
    ztab[dy] = z
    dztab[dy] = z - prev
    prev = z
    step = round(H * 65536 / dy)
    alo[dy], ahi[dy] = step & 0xFFFF, step >> 16
    c = (U_CENTER << 16) - 160 * step
    c &= 0xFFFFFFFF
    clo[dy], chi[dy] = c & 0xFFFF, c >> 16
words('ZTAB', ztab)
# VBASE: the first texture row of each line's fade level.
vbase = [0] * 129
for dy in range(DY_MIN, DY_MAX + 1):
    k = (DZ_FLAT - dztab[dy]) / (DZ_FLAT - DZ_FULL)
    vbase[dy] = 64 * round((1 - max(0, min(1, k))) * (len(FADE_LEVELS) - 1))
words('VBASE', vbase)
words('DZTAB', dztab)
words('ALO', alo)
words('AHI', ahi)
words('C0LO', clo)
words('C0HI', chi)

# Track. Each segment: (length in texels, curvature in 1/65536 per texel).
segments = [
    (3072, 0), (2560, 18), (1536, 0), (2048, -34), (1024, 0), (3584, 12),
    (1280, -24), (1280, 24), (2048, 0), (2048, 42), (1536, 0), (2560, -20),
    (1536, 0), (1792, 30), (1024, -16),
]
total = sum(s for s, _ in segments)
segments.append((LAP - total, 0))
assert LAP - total >= 1024, total
curv = []
for length, c in segments:
    curv += [c] * (length >> CURV_SHIFT)
assert len(curv) == LAP >> CURV_SHIFT
# Ease curves in and out so the road bends smoothly.
smooth = []
n = len(curv)
for i in range(n):
    smooth.append(round(sum(curv[(i + k) % n] for k in range(-6, 7)) / 13))
words('CURVTAB', smooth)

# Roadside objects: (z, lateral, kind). Kinds index the parts table below.
KINDS = ['TREE', 'CHEV', 'BOARD0', 'BOARD1', 'BOARD2', 'BOARD3', 'GANTRY']
objects = [(0, 0, 'GANTRY')]
z = 0
for length, c in segments:
    if c:
        side = -1 if c > 0 else 1          # chevrons on the outside of a bend
        for k in range(3):
            zz = z - 768 + k * 256
            objects.append((zz % LAP, side * 196, 'CHEV'))
    z += length
board_at = [2304, 7680, 12544, 18432, 24576, 29440]
for i, zb in enumerate(board_at):
    objects.append((zb, (-1 if i % 2 else 1) * 236, f'BOARD{i % 4}'))
for zt in range(384, LAP - 256, 448):
    side = 1 if (zt // 448) % 2 else -1
    if any(abs((zt - o[0] + LAP // 2) % LAP - LAP // 2) < 320 and o[1] * side > 0 for o in objects):
        continue
    objects.append((zt, side * (232 + (zt * 37) % 90), 'TREE'))
objects.sort()
lines.append(f'.equ NOBJ,{len(objects)}')
data = []
for zo, lat, kind in objects:
    data += [zo, lat, KINDS.index(kind)]
words('OBJECTS', data)

# Parts: per kind, a list of (art offset, lateral offset, flags). Flags bit 0
# mirrors the art on the left side of the road, bit 1 marks a solid part.
parts = {
    'TREE': [('TREE', 0, 2)],
    'CHEV': [('CHEVRON', 0, 3)],
    'GANTRY': [(f'GANTRY{k}', -96 + 64 * k, 0) for k in range(4)],
}
for i in range(4):
    parts[f'BOARD{i}'] = [(f'BOARD{i}L', -32, 2), (f'BOARD{i}R', 32, 2)]
index, flat = [], []
for kind in KINDS:
    index += [len(flat) // 4, len(parts[kind])]
    for art, off, flags in parts[kind]:
        flat += [roadside[art] & 0xFFFF, roadside[art] >> 16, off, flags]
words('KINDTAB', index)
words('PARTTAB', flat)

lines.append(f'.equ NOBJ_WORDS,{len(data)}')
(out / 'tables.inc').write_text('\n'.join(lines) + '\n')
top = 2000
(out / 'scores.bin').write_bytes((top.to_bytes(2, 'little') + (top ^ 0x5A5A).to_bytes(2, 'little')).ljust(512, b'\0'))
print(f'art.bin {len(blob)} bytes, {equ["ART_SECTORS"]} sectors; palette {next_free[0]} colors; '
      f'{len(objects)} objects')
