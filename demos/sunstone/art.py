"""Sunstone's original pixel art.

Small sprites are drawn as character grids with a legend per group. Tiles,
bosses and the title are drawn from shapes in code. Nothing here is taken
from another game: the hero, monsters, items and places are Sunstone's own.
"""
import math
import random

# --------------------------------------------------------------- canvas


class Canvas:
    def __init__(self, w, h, fill=None):
        self.w, self.h = w, h
        self.p = [fill] * (w * h)          # RGB tuples or None (transparent)

    def put(self, x, y, c):
        x, y = int(x), int(y)
        if 0 <= x < self.w and 0 <= y < self.h:
            self.p[y * self.w + x] = c

    def get(self, x, y):
        if 0 <= x < self.w and 0 <= y < self.h:
            return self.p[y * self.w + x]
        return None

    def rect(self, x0, y0, x1, y1, c):
        for y in range(max(0, int(y0)), min(self.h, int(y1))):
            for x in range(max(0, int(x0)), min(self.w, int(x1))):
                self.p[y * self.w + x] = c

    def ellipse(self, cx, cy, rx, ry, c):
        for y in range(int(cy - ry) - 1, int(cy + ry) + 2):
            for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
                if rx > 0 and ry > 0 and ((x + .5 - cx) / rx) ** 2 + ((y + .5 - cy) / ry) ** 2 <= 1:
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

    def line(self, x0, y0, x1, y1, c):
        n = int(max(abs(x1 - x0), abs(y1 - y0))) + 1
        for i in range(n + 1):
            t = i / n
            self.put(round(x0 + (x1 - x0) * t), round(y0 + (y1 - y0) * t), c)

    def blit(self, other, ox, oy):
        for y in range(other.h):
            for x in range(other.w):
                v = other.get(x, y)
                if v is not None:
                    self.put(ox + x, oy + y, v)

    def crop(self, x0, y0, w, h):
        c = Canvas(w, h)
        for y in range(h):
            for x in range(w):
                c.p[y * w + x] = self.get(x0 + x, y0 + y)
        return c

    def outlined(self, color):
        """Add a one-pixel outline around every opaque pixel."""
        c = Canvas(self.w, self.h)
        c.p = list(self.p)
        for y in range(self.h):
            for x in range(self.w):
                if self.get(x, y) is None and any(
                        self.get(x + dx, y + dy) is not None
                        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                    c.p[y * self.w + x] = color
        return c

    def flipped_x(self):
        c = Canvas(self.w, self.h)
        for y in range(self.h):
            for x in range(self.w):
                c.p[y * self.w + x] = self.get(self.w - 1 - x, y)
        return c


def grid(rows, legend):
    h, w = len(rows), len(rows[0])
    c = Canvas(w, h)
    for y, row in enumerate(rows):
        assert len(row) == w, (row, len(row), w)
        for x, ch in enumerate(row):
            if ch != '.':
                c.p[y * w + x] = legend[ch]
    return c


def shade(rgb, k):
    return tuple(min(255, max(0, int(v * k))) for v in rgb)


def mix(a, b, k=.5):
    return tuple(int(x + (y - x) * k) for x, y in zip(a, b))


# --------------------------------------------------------------- colors
INK = (26, 22, 34)
WHITE = (248, 248, 248)

HERO = dict(
    k=INK, h=(128, 76, 40), H=(170, 112, 62), s=(248, 204, 156), S=(214, 160, 118),
    b=(62, 104, 210), B=(38, 66, 150), r=(226, 66, 52), R=(160, 38, 34),
    d=(124, 84, 42), o=(92, 56, 32), w=WHITE, m=(206, 214, 228), M=(128, 138, 160),
    g=(236, 188, 52), n=(140, 92, 48),
    # old-console look: a rust tunic and hood, dark-brown shading, a round buckler
    c=(184, 64, 32), C=(224, 112, 56), L=(96, 70, 48))

# --------------------------------------------------------------- the hero, Wren
WREN = {
    'down0': [
        "................",
        ".....oooooo.....",
        "....occCCcco....",
        "...occcccccco...",
        "...occsssscco...",
        "...ocsossosco...",
        "...ocssssssco...",
        "....oossssoo....",
        ".ooooccccccco...",
        ".onnnocccccccso.",
        ".onngocccccccso.",
        ".onnnoooogoooo..",
        "..oooccccccco...",
        "....occo.occo...",
        "....oooo.oooo...",
        "................",
    ],
    'down1': [
        "................",
        ".....oooooo.....",
        "....occCCcco....",
        "...occcccccco...",
        "...occsssscco...",
        "...ocsossosco...",
        "...ocssssssco...",
        "....oossssoo....",
        ".ooooccccccco...",
        ".onnnocccccccso.",
        ".onngocccccccso.",
        ".onnnoooogoooo..",
        "..oooccccccco...",
        "....occo.occo...",
        "....oooo.occo...",
        ".........oooo...",
    ],
    'up0': [
        "................",
        ".....oooooo.....",
        "....occcccco....",
        "...occCCCCcco...",
        "...occcccccco...",
        "...occcccccco...",
        "...occcccccco...",
        "....oocccccoo...",
        "...occccccooo...",
        "..sccccccconnno.",
        "..sccccccconnno.",
        "...ooogooooongo.",
        "...occcccccoooo.",
        "....occo.occo...",
        "....oooo.oooo...",
        "................",
    ],
    'up1': [
        "................",
        ".....oooooo.....",
        "....occcccco....",
        "...occCCCCcco...",
        "...occcccccco...",
        "...occcccccco...",
        "...occcccccco...",
        "....oocccccoo...",
        "...occccccooo...",
        "..sccccccconnno.",
        "..sccccccconnno.",
        "...ooogooooongo.",
        "...occcccccoooo.",
        "....occo.occo...",
        "....occo.oooo...",
        "....oooo........",
    ],
    'side0': [
        "................",
        "....ooooo.......",
        "...occCCcoo.....",
        "..occccccco.....",
        "..occccsssso....",
        "..ocscsosso.....",
        "..occcsssso.....",
        "...ooccsso......",
        "...occccco......",
        "...occcccoono...",
        "...occccongno...",
        "...ooooogonno...",
        "...occccccoo....",
        "...occo.occo....",
        "...oooo.oooo....",
        "................",
    ],
    'side1': [
        "................",
        "....ooooo.......",
        "...occCCcoo.....",
        "..occccccco.....",
        "..occccsssso....",
        "..ocscsosso.....",
        "..occcsssso.....",
        "...ooccsso......",
        "...occccco......",
        "...occcccoono...",
        "...occccongno...",
        "...ooooogonno...",
        "...occccccoo....",
        "....occco.......",
        "....ooooo.......",
        "................",
    ],
    'atk_down': [
        "................",
        ".....oooooo.....",
        "....occCCcco....",
        "...occcccccco...",
        "...occsssscco...",
        "...ocsossosco...",
        "...ocssssssco...",
        "....oossssoo....",
        ".ooooccccccco...",
        ".onnnocccccccso.",
        ".onngocccccccso.",
        ".onnnooossoooo..",
        "..ooocsscccco...",
        "....occo.occo...",
        "....oooo.oooo...",
        "................",
    ],
    'atk_up': [
        "......osso......",
        ".....oossoo.....",
        "....occcccco....",
        "...occCCCCcco...",
        "...occcccccco...",
        "...occcccccco...",
        "...occcccccco...",
        "....oocccccoo...",
        "...occccccooo...",
        "..sccccccconnno.",
        "..sccccccconnno.",
        "...ooogooooongo.",
        "...occcccccoooo.",
        "....occo.occo...",
        "....oooo.oooo...",
        "................",
    ],
    'atk_side': [
        "................",
        "....ooooo.......",
        "...occCCcoo.....",
        "..occccccco.....",
        "..occccsssso....",
        "..ocscsosso.....",
        "..occcsssso.....",
        "...ooccsso......",
        "..ooccccco......",
        ".onoccccoossso..",
        ".ongoccccoooo...",
        ".onnooogoo......",
        "..ooccccco......",
        "..occo..occo....",
        "..oooo..oooo....",
        "................",
    ],
    'hold': [
        "..oo........oo..",
        ".osso......osso.",
        ".osso.oooo.osso.",
        "..oscccCCcccso..",
        "...occsssscco...",
        "...ocsossosco...",
        "...ocssssssco...",
        "....oossssoo....",
        "...occcccccco...",
        "...occcccccco...",
        "...occcccccco...",
        "...ooooogoooo...",
        "...occcccccco...",
        "....occo.occo...",
        "....oooo.oooo...",
        "................",
    ],
}

SWORD = {
    # pointing up; the hilt is at the bottom
    'wood_v': [
        "......kk........",
        ".....knnk.......",
        ".....knnk.......",
        ".....knnk.......",
        ".....knnk.......",
        ".....knnk.......",
        ".....knnk.......",
        ".....knnk.......",
        "...kkkkkkkk.....",
        "...kddddddk.....",
        "....kkookk......",
        ".....kook.......",
        ".....kook.......",
        "......kk........",
        "................",
        "................",
    ],
    'steel_v': [
        "......kk........",
        ".....kwmk.......",
        ".....kwmk.......",
        ".....kwmk.......",
        ".....kwMk.......",
        ".....kwMk.......",
        ".....kwMk.......",
        ".....kwMk.......",
        "...kkkkkkkk.....",
        "...kggggggk.....",
        "....kkookk......",
        ".....kook.......",
        ".....kook.......",
        "......kk........",
        "................",
        "................",
    ],
}


def rotate_right(c):
    """Rotate a canvas 90 degrees clockwise: an up-pointing blade points right."""
    r = Canvas(c.h, c.w)
    for y in range(c.h):
        for x in range(c.w):
            r.put(c.h - 1 - y, x, c.get(x, y))
    return r


# --------------------------------------------------------------- monsters
MON = dict(
    k=INK, w=WHITE, g=(104, 204, 84), G=(62, 150, 56), l=(176, 236, 140),
    a=(84, 150, 236), A=(46, 92, 190), q=(170, 210, 250),
    r=(214, 62, 48), R=(140, 34, 30), o=(246, 150, 44), O=(196, 92, 26), y=(252, 224, 80),
    p=(150, 84, 196), P=(96, 50, 140), b=(236, 230, 210), B=(178, 170, 150),
    n=(150, 98, 54), N=(98, 62, 36), t=(190, 132, 76), c=(156, 226, 236), C=(96, 168, 190),
    e=(250, 250, 250), m=(120, 128, 148), s=(80, 160, 64), S=(44, 104, 40), f=(250, 120, 150))

MONSTERS = {
    'slime0': [
        "................",
        "................",
        "................",
        "................",
        "................",
        "......kkkk......",
        "....kkllggkk....",
        "...klgggggggk...",
        "..klgggggggggk..",
        "..kggkkggkkggk..",
        ".kgggkekgkekggk.",
        ".kgggkkggkkgggk.",
        ".kGggggggggggGk.",
        ".kGGgggggggggGk.",
        "..kGGGGGGGGGGk..",
        "...kkkkkkkkkk...",
    ],
    'slime1': [
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
        ".....kkkkkk.....",
        "...kkllgggkkk...",
        "..klgggggggggk..",
        ".kggkkgggkkgggk.",
        "kgggkekggkekgggk",
        "kgggkkgggkkggggk",
        "kGggggggggggggGk",
        ".kGGGGGGGGGGGGk.",
        "..kkkkkkkkkkkk..",
    ],
    'beetle0': [
        "................",
        "...k........k...",
        "....k.kkkk.k....",
        ".....kRRRRk.....",
        "..k.kRrrrrRk.k..",
        "...kRrrkkrrRk...",
        "..kRrrrkkrrrrk..",
        "kkkrrrrkkrrrrkkk",
        "..krryrkkryrrk..",
        "..krrrrkkrrrrk..",
        "kkkrrrrkkrrrrkkk",
        "..kRrrrkkrrrRk..",
        "...kRrrkkrrRk...",
        "..k.kRRkkRRk.k..",
        "....k.kkkk.k....",
        "................",
    ],
    'beetle1': [
        "................",
        "....k......k....",
        ".....k.kk.k.....",
        ".....kRRRRk.....",
        "....kRrrrrRk....",
        ".k.kRrrkkrrRk.k.",
        "..kRrrrkkrrrrk..",
        "..krrrrkkrrrrk..",
        "kkkrryrkkryrrkkk",
        "..krrrrkkrrrrk..",
        "..krrrrkkrrrrk..",
        "kkkRrrrkkrrrRkkk",
        "...kRrrkkrrRk...",
        "....kRRkkRRk....",
        ".k...kkkkkk...k.",
        "................",
    ],
    'plant0': [
        "................",
        ".....kkkkkk.....",
        "...kkffffffkk...",
        "..kffkkkkkkffk..",
        "..kfkRRRRRRkfk..",
        ".kffkRrrrrRkffk.",
        ".kffkkRRRRkkffk.",
        "..kfffkkkkfffk..",
        "...kkffffffkk...",
        ".....kkSSkk.....",
        "..kkk.kssk.kkk..",
        ".ksssk.kssk.ssk.",
        ".kSsssksskssSk..",
        "..kSSsssssSSk...",
        "...kkkSSSSkk....",
        "......kkkk......",
    ],
    'plant1': [
        "................",
        "................",
        "......kkkk......",
        "....kkffffkk....",
        "...kffffffffk...",
        "..kffkkkkkkffk..",
        "..kffkRRRRkffk..",
        "...kffkkkkffk...",
        "....kkffffkk....",
        ".....kkSSkk.....",
        "..kkk.kssk.kkk..",
        ".ksssk.kssk.ssk.",
        ".kSsssksskssSk..",
        "..kSSsssssSSk...",
        "...kkkSSSSkk....",
        "......kkkk......",
    ],
    'bat0': [
        "................",
        "................",
        ".k............k.",
        ".kk..........kk.",
        ".kpk...kk...kpk.",
        ".kppk.kppk.kppk.",
        ".kpppkppppkpppk.",
        "..kpppkrrkpppk..",
        "..kpppppppppk...",
        "...kPpppppPk....",
        "....kPkkkPk.....",
        ".....k...k......",
        "................",
        "................",
        "................",
        "................",
    ],
    'bat1': [
        "................",
        "................",
        "................",
        "................",
        "................",
        ".......kk.......",
        "......kppk......",
        "..kkkkprrpkkkk..",
        ".kpppppppppppk..",
        "kpppkPpppPkpppk.",
        "kppk.kPppk.kppk.",
        "kpk...kkk...kpk.",
        "kk...........kk.",
        "................",
        "................",
        "................",
    ],
    'skel0': [
        "......kkkk......",
        ".....kbbbbk.....",
        "....kbbbbbbk....",
        "....kbkkbkkk....",
        "....kbkrbkrk....",
        "....kbbbbbbk....",
        ".....kbkbkk.....",
        "...kk.kkkk.kk...",
        "..kbbkbbbbkbbk..",
        "..kbkkkbbkkkbk..",
        "..kbkbbbbbbkbk..",
        "..kk.kkbbkk.kk..",
        ".....kbkkbk.....",
        ".....kbk.kbk....",
        "....kbbk.kbbk...",
        "....kkk...kkk...",
    ],
    'skel1': [
        "......kkkk......",
        ".....kbbbbk.....",
        "....kbbbbbbk....",
        "....kbkkbkkk....",
        "....kbkrbkrk....",
        "....kbbbbbbk....",
        ".....kbkbkk.....",
        "...kk.kkkk.kk...",
        "..kbbkbbbbkbbk..",
        "..kbkkkbbkkkbk..",
        "..kbkbbbbbbkbk..",
        "..kk.kkbbkk.kk..",
        ".....kbkkbk.....",
        "....kbk..kbk....",
        "...kbbk..kbbk...",
        "...kkk....kkk...",
    ],
    'gob_down0': [
        ".....kkkkkk.....",
        "....kNNNNNNk....",
        "...kNttttttNk...",
        "..ktkttttttktk..",
        "..ktkykttkykkk..",
        "...kttttttttk...",
        "...ktwkkkkwtk...",
        "..kkkttttttkkk..",
        ".kOOkkkkkkkkOOk.",
        ".kOoOOOOOOOOoOk.",
        ".ktkOooooooOktk.",
        ".ktkOooooooOktk.",
        "..kkNNNNNNNNkk..",
        "...kOOk..kOOk...",
        "...kNNk...kNNk..",
        "....kk.....kk...",
    ],
    'gob_down1': [
        ".....kkkkkk.....",
        "....kNNNNNNk....",
        "...kNttttttNk...",
        "..ktkttttttktk..",
        "..ktkykttkykkk..",
        "...kttttttttk...",
        "...ktwkkkkwtk...",
        "..kkkttttttkkk..",
        ".kOOkkkkkkkkOOk.",
        ".kOoOOOOOOOOoOk.",
        ".ktkOooooooOktk.",
        ".ktkOooooooOktk.",
        "..kkNNNNNNNNkk..",
        "...kOOk..kOOk...",
        "..kNNk...kNNk...",
        "...kk.....kk....",
    ],
    'gob_up0': [
        ".....kkkkkk.....",
        "....kNNNNNNk....",
        "...kNNNNNNNNk...",
        "..ktkNNNNNNktk..",
        "..ktkNNNNNNktk..",
        "...kNNNNNNNNk...",
        "...ktttttttkk...",
        "..kkkttttttkkk..",
        ".kOOkkkkkkkkOOk.",
        ".kOoOOOOOOOOoOk.",
        ".ktkOOOOOOOOktk.",
        ".ktkOOOOOOOOktk.",
        "..kkNNNNNNNNkk..",
        "...kOOk..kOOk...",
        "...kNNk...kNNk..",
        "....kk.....kk...",
    ],
    'gob_up1': [
        ".....kkkkkk.....",
        "....kNNNNNNk....",
        "...kNNNNNNNNk...",
        "..ktkNNNNNNktk..",
        "..ktkNNNNNNktk..",
        "...kNNNNNNNNk...",
        "...ktttttttkk...",
        "..kkkttttttkkk..",
        ".kOOkkkkkkkkOOk.",
        ".kOoOOOOOOOOoOk.",
        ".ktkOOOOOOOOktk.",
        ".ktkOOOOOOOOktk.",
        "..kkNNNNNNNNkk..",
        "...kOOk..kOOk...",
        "..kNNk...kNNk...",
        "...kk.....kk....",
    ],
    'gob_side0': [
        "....kkkkkk......",
        "...kNNNNNNk.....",
        "..kNNNtttttk....",
        "..kNNttttkykk...",
        ".ktkNttttttwk...",
        ".ktkNtttttkkk...",
        "..kkNtttttk.....",
        "...kkttttkk.....",
        "..kOOkkkkOOk....",
        "..kOoOOOOOoOk...",
        "..kOOooooOktk...",
        "..kOOooooOktk...",
        "...kNNNNNNkk....",
        "...kOOkkOOk.....",
        "..kNNk.kNNk.....",
        "...kk...kk......",
    ],
    'gob_side1': [
        "....kkkkkk......",
        "...kNNNNNNk.....",
        "..kNNNtttttk....",
        "..kNNttttkykk...",
        ".ktkNttttttwk...",
        ".ktkNtttttkkk...",
        "..kkNtttttk.....",
        "...kkttttkk.....",
        "..kOOkkkkOOk....",
        "..kOoOOOOOoOk...",
        "..kOOooooOktk...",
        "..kOOooooOktk...",
        "...kNNNNNNkk....",
        "....kOOOOk......",
        "....kNNNNk......",
        ".....kkkk.......",
    ],
    'ghost0': [
        "................",
        "......kkkk......",
        "....kkcccckk....",
        "...kcccccccck...",
        "..kcccccccccck..",
        "..kcckkcckkcck..",
        "..kcckkcckkcck..",
        ".kccccccccccccck",
        ".kcccckkkkccccck",
        ".kcccckwwkccccck",
        ".kCcccckkcccccCk",
        ".kCccccccccccCk.",
        ".kCCcccccccccCk.",
        ".kCCCcCCCcCCCCk.",
        ".kCkCCkkCCkCCk..",
        "..k.kk..kk.kk...",
    ],
    'ghost1': [
        "................",
        "......kkkk......",
        "....kkcccckk....",
        "...kcccccccck...",
        "..kcccccccccck..",
        "..kcckkcckkcck..",
        "..kcckkcckkcck..",
        ".kccccccccccccck",
        ".kcccckkkkccccck",
        ".kcccckwwkccccck",
        ".kCcccckkcccccCk",
        ".kCccccccccccCk.",
        ".kCCcccccccccCk.",
        ".kCCCCcCCCcCCCk.",
        "..kCCkkCCkkCCkk.",
        "...kk..kk..kk...",
    ],
    'wisp0': [
        "................",
        ".......k........",
        "......kyk.......",
        ".....kyyk..k....",
        "....kyyyykkyk...",
        "...kyoyyyyyyk...",
        "..kyoooyyyyyk...",
        "..kyoooooyyyk...",
        ".kyoOOOoooyyyk..",
        ".kyoOkOOkoooyk..",
        ".kyoOkOOkOooyk..",
        ".kyoOOOOOOooyk..",
        "..kyoOOOOOoyk...",
        "...kyooooyyk....",
        "....kkyyyykk....",
        "......kkkk......",
    ],
    'wisp1': [
        "................",
        "........k.......",
        ".......kyk......",
        "....k..kyyk.....",
        "...kykkyyyyk....",
        "...kyyyyyyoyk...",
        "...kyyyyyoooyk..",
        "...kyyyoooooyk..",
        "..kyyyoooOOOoyk.",
        "..kyoookOOkOoyk.",
        "..kyooOkOOkOoyk.",
        "..kyooOOOOOOoyk.",
        "...kyoOOOOOoyk..",
        "....kyyooooyk...",
        "....kkyyyykk....",
        "......kkkk......",
    ],
}

# --------------------------------------------------------------- shots and effects
FX = dict(MON, i=(236, 236, 236), x=(255, 255, 200), z=(255, 196, 60), Z=(232, 96, 30),
          u=(90, 90, 100), U=(50, 50, 60), d=(124, 84, 42), h=(200, 208, 224), j=(120, 220, 255))

EFFECTS = {
    'seed': [
        "................",
        "................",
        "................",
        "................",
        "................",
        "......kkkk......",
        ".....kNnnNk.....",
        ".....knnnnk.....",
        ".....knnNnk.....",
        ".....kNnnNk.....",
        "......kkkk......",
        "................",
        "................",
        "................",
        "................",
        "................",
    ],
    'arrow_v': [
        ".......kk.......",
        "......khhk......",
        ".....khhhhk.....",
        "......kddk......",
        "......kddk......",
        "......kddk......",
        "......kddk......",
        "......kddk......",
        "......kddk......",
        "......kddk......",
        ".....krddrk.....",
        "....krrddrrk....",
        "....kr.kk.rk....",
        "....k......k....",
        "................",
        "................",
    ],
    'spear_v': [
        ".......kk.......",
        "......kbbk......",
        "......kBBk......",
        ".......kk.......",
        ".......nk.......",
        ".......nk.......",
        ".......nk.......",
        ".......nk.......",
        ".......nk.......",
        ".......nk.......",
        ".......nk.......",
        ".......nk.......",
        ".......nk.......",
        "................",
        "................",
        "................",
    ],
    'fireball': [
        "................",
        "................",
        "................",
        "......kkkk......",
        ".....kZZZZk.....",
        "....kZzzzzZk....",
        "...kZzxxxzzZk...",
        "...kZzxxxxzZk...",
        "...kZzxxxxzZk...",
        "...kZzzxxzzZk...",
        "....kZzzzzZk....",
        ".....kZZZZk.....",
        "......kkkk......",
        "................",
        "................",
        "................",
    ],
    'bomb': [
        "................",
        "...........y....",
        "..........kyk...",
        ".........k.k....",
        "........kk......",
        "......kkuukk....",
        ".....kUUUUUUk...",
        "....kUiUUUUUUk..",
        "....kUiUUUUUUk..",
        "....kUUUUUUUUk..",
        "....kUUUUUUUUk..",
        "....kUUUUUUUUk..",
        ".....kUUUUUUk...",
        "......kkkkkk....",
        "................",
        "................",
    ],
    'boom0': [
        "................",
        "....kk....kk....",
        "...kzzk..kzzk...",
        "..kzxxzkkzxxzk..",
        "..kzxxxzzxxxzk..",
        "...kzxxxxxxzk...",
        "..kzzxxxxxxzzk..",
        ".kzxxxxxxxxxxzk.",
        ".kzxxxxxxxxxxzk.",
        "..kzzxxxxxxzzk..",
        "...kzxxxxxxzk...",
        "..kzxxxzzxxxzk..",
        "..kzxxzkkzxxzk..",
        "...kzzk..kzzk...",
        "....kk....kk....",
        "................",
    ],
    'boom1': [
        "..kk...kk...kk..",
        ".kuuk.kZZk.kuuk.",
        ".kuUkkZzzZkkUuk.",
        "..kkuZzzzzZukk..",
        "..kuZzzZZzzZuk..",
        ".kuZzZZkkZZzZuk.",
        "kuZzZk....kZzZuk",
        "kuZzk......kzZuk",
        "kuZzk......kzZuk",
        "kuZzZk....kZzZuk",
        ".kuZzZZkkZZzZuk.",
        "..kuZzzZZzzZuk..",
        "..kkuZzzzzZukk..",
        ".kuUkkZzzZkkUuk.",
        ".kuuk.kZZk.kuuk.",
        "..kk...kk...kk..",
    ],
    'flame0': [
        "................",
        ".......k........",
        "......kzk.......",
        "......kzzk......",
        ".....kzzzk..k...",
        "....kzzxzzkkzk..",
        "...kzzxxxzzzzk..",
        "...kzxxxxxzzk...",
        "..kzzxxxxxxzzk..",
        "..kzxxxxxxxxzk..",
        "..kZzxxxxxxzZk..",
        "..kZzzxxxxzzZk..",
        "...kZzzzzzzZk...",
        "....kZZZZZZk....",
        ".....kkkkkk.....",
        "................",
    ],
    'flame1': [
        "................",
        "........k.......",
        ".......kzk......",
        "......kzzk......",
        "..k...kzzzk.....",
        ".kzkkzzxzzk.....",
        "..kzzzzxxxzzk...",
        "...kzzxxxxxzk...",
        "..kzzxxxxxxzzk..",
        "..kzxxxxxxxxzk..",
        "..kZzxxxxxxzZk..",
        "..kZzzxxxxzzZk..",
        "...kZzzzzzzZk...",
        "....kZZZZZZk....",
        ".....kkkkkk.....",
        "................",
    ],
    'puff0': [
        "................",
        "................",
        "................",
        "................",
        ".......ii.......",
        ".....i.ii.i.....",
        "......iiii......",
        "....iiixxiii....",
        "....iiixxiii....",
        "......iiii......",
        ".....i.ii.i.....",
        ".......ii.......",
        "................",
        "................",
        "................",
        "................",
    ],
    'puff1': [
        "................",
        "......i..i......",
        "...i...ii...i...",
        "....i......i....",
        "................",
        "..i..........i..",
        ".i.....ii.....i.",
        "......i..i......",
        "......i..i......",
        ".i.....ii.....i.",
        "..i..........i..",
        "................",
        "....i......i....",
        "...i...ii...i...",
        "......i..i......",
        "................",
    ],
    'spark': [
        "................",
        "................",
        "................",
        ".......j........",
        ".......j........",
        ".......j........",
        "......jxj.......",
        "...jjjxxxjjj....",
        "......jxj.......",
        ".......j........",
        ".......j........",
        ".......j........",
        "................",
        "................",
        "................",
        "................",
    ],
}

# --------------------------------------------------------------- items and people
ITEM = dict(
    k=INK, w=WHITE, r=(230, 48, 64), R=(150, 24, 40), p=(255, 150, 160),
    a=(70, 170, 250), A=(30, 90, 200), q=(190, 236, 255), e=(250, 70, 90), E=(160, 30, 50),
    y=(252, 216, 60), Y=(206, 150, 30), o=(250, 160, 40), O=(196, 96, 20), g=(236, 188, 52),
    n=(150, 98, 54), N=(98, 62, 36), u=(90, 90, 100), U=(50, 50, 60), m=(200, 208, 224), M=(128, 138, 160),
    s=(180, 240, 255), S=(110, 200, 255), v=(140, 230, 120), V=(60, 160, 70), c=(200, 120, 255), C=(130, 60, 200),
    h=(222, 222, 222), H=(150, 150, 160), t=(206, 160, 118), b=(98, 70, 150), B=(66, 44, 106),
    l=(120, 110, 100), d=(176, 120, 64), x=(255, 255, 210))

ITEMS = {
    'heart': [
        "................",
        "................",
        "................",
        "................",
        "....kkk..kkk....",
        "...kprrkkrrrk...",
        "...kprrrrrrrk...",
        "...krrrrrrrRk...",
        "....krrrrrRk....",
        ".....krrrRk.....",
        "......krRk......",
        ".......kk.......",
        "................",
        "................",
        "................",
        "................",
    ],
    'gem': [
        "................",
        "................",
        ".......kk.......",
        "......kqak......",
        ".....kqaaAk.....",
        "....kqaaaaAk....",
        "....kqaaaaAk....",
        "....kqaaaaAk....",
        "....kaaaaaAk....",
        "....kaaaaAAk....",
        ".....kaaAAk.....",
        "......kAAk......",
        ".......kk.......",
        "................",
        "................",
        "................",
    ],
    'gem5': [
        "................",
        "................",
        ".......kk.......",
        "......kpek......",
        ".....kpeeEk.....",
        "....kpeeeeEk....",
        "....kpeeeeEk....",
        "....kpeeeeEk....",
        "....keeeeeEk....",
        "....keeeeEEk....",
        ".....keeEEk.....",
        "......kEEk......",
        ".......kk.......",
        "................",
        "................",
        "................",
    ],
    'key': [
        "................",
        "................",
        "......kkkk......",
        ".....kyyyyk.....",
        "....kyykkyyk....",
        "....kyk..kyk....",
        "....kyykkyyk....",
        ".....kyyyyk.....",
        "......kyyk......",
        "......kyyk......",
        "......kyykk.....",
        "......kyyyyk....",
        "......kyykk.....",
        "......kyyyyk....",
        "......kkkkk.....",
        "................",
    ],
    'bombs': [
        "................",
        "...........y....",
        "..........kyk...",
        ".........k.k....",
        "........kk......",
        "......kkuukk....",
        ".....kUUUUUUk...",
        "....kUhUUUUUUk..",
        "....kUhUUUUUUk..",
        "....kUUUUUUUUk..",
        "....kUUUUUUUUk..",
        "....kUUUUUUUUk..",
        ".....kUUUUUUk...",
        "......kkkkkk....",
        "................",
        "................",
    ],
    'bow': [
        "................",
        "..kkk...........",
        "..kdnkk.........",
        "...kkdnk........",
        ".....kkdnk......",
        "....k..kkdnk....",
        "....hk...kdnk...",
        ".....hk...kdk...",
        "......hk..kdnk..",
        ".......hk..kdk..",
        "........hk.kdk..",
        ".........hkkdk..",
        "..........hkdk..",
        "...........kdnk.",
        "............kkk.",
        "................",
    ],
    'lantern': [
        "................",
        "......kkkk......",
        ".....kk..kk.....",
        "......kkkk......",
        ".....kMMMMk.....",
        "....kMmmmmMk....",
        "....kkyyyykk....",
        "....kyyxxyyk....",
        "....kyxxxxyk....",
        "....kyxxxxyk....",
        "....kyyxxyyk....",
        "....kkyyyykk....",
        "....kMmmmmMk....",
        ".....kMMMMk.....",
        "......kkkk......",
        "................",
    ],
    'silver': [
        "......kk........",
        ".....kssk.......",
        ".....kssk.......",
        ".....kwSk.......",
        ".....kwSk.......",
        ".....kwSk.......",
        ".....kwSk.......",
        ".....kwSk.......",
        "...kkkkkkkk.....",
        "...kccccccc.....",
        "....kkCCkk......",
        ".....kCCk.......",
        ".....kCCk.......",
        "......kk........",
        "................",
        "................",
    ],
    'potion': [
        "................",
        "......kkkk......",
        "......kddk......",
        "......kkkk......",
        ".......kk.......",
        "......khhk......",
        ".....khhhhk.....",
        "....khvvvvhk....",
        "...khvvvvvvhk...",
        "...khvwvvvvhk...",
        "...khvwvvvvhk...",
        "...khvvvvvVhk...",
        "....khvvVVhk....",
        ".....khhhhk.....",
        "......kkkk......",
        "................",
    ],
    'container': [
        "................",
        "..kkkkk..kkkkk..",
        ".kpprrrkkrrrrrk.",
        "kpwprrrrrrrrrrRk",
        "kpwrrrrrrrrrrrRk",
        "kprrrrrrrrrrrrRk",
        "krrrrrrrrrrrrRRk",
        "krrrrrrrrrrrrRRk",
        ".krrrrrrrrrrRRk.",
        "..krrrrrrrrRRk..",
        "...krrrrrrRRk...",
        "....krrrrRRk....",
        ".....krrRRk.....",
        "......kRRk......",
        ".......kk.......",
        "................",
    ],
    'shard': [
        "................",
        ".......k........",
        "......kxk.......",
        "......kxk.......",
        ".....kxyyk......",
        ".....kxyyk......",
        "....kxyyyYk.....",
        "....kxyyyYk.....",
        "...kxyyyyyYk....",
        "...kxyyoyyYk....",
        "...kyyoooyYk....",
        "....kyyoyYk.....",
        ".....kyyYk......",
        "......kYk.......",
        ".......k........",
        "................",
    ],
    'wood': [
        "......kk........",
        ".....knnk.......",
        ".....knnk.......",
        ".....knnk.......",
        ".....knnk.......",
        ".....knnk.......",
        ".....knnk.......",
        ".....knnk.......",
        "...kkkkkkkk.....",
        "...kddddddk.....",
        "....kkNNkk......",
        ".....kNNk.......",
        ".....kNNk.......",
        "......kk........",
        "................",
        "................",
    ],
    'hermit': [
        "......kkkk......",
        "....kkhhhhkk....",
        "...khhhhhhhhk...",
        "...khkttttkhk...",
        "...kktkttktkk...",
        "...kktttttttk...",
        "...khhhhhhhhk...",
        "..kbhhhhhhhhbk..",
        "..kbbhhhhhhbbk..",
        ".kbbbkhhhhkbbbk.",
        ".ktbbbkhhkbbbtk.",
        ".ktbbbbkkbbbbtk.",
        "..kBbbbbbbbbBk..",
        "..kBBbbbbbbBBk..",
        "..kBBBBBBBBBBk..",
        "...kkkkkkkkkk...",
    ],
    'merchant': [
        "......kkkk......",
        "....kkVVVVkk....",
        "...kVVvvvvVVk...",
        "..kVVkttttkVVk..",
        "..kVktkttktkVk..",
        "..kVkttttttkVk..",
        "..kVkktwwtkkVk..",
        "..kVVkkttkkVVk..",
        ".kVvVVVkkVVVvVk.",
        ".kVvvVVVVVVvvVk.",
        ".ktkvvVVVVvvktk.",
        ".ktkvvvVVvvvktk.",
        "..kkvvvvvvvvkk..",
        "...kVVVVVVVVk...",
        "...kVVVVVVVVk...",
        "....kkkkkkkk....",
    ],
    'fire0': [
        "................",
        ".......k........",
        "......kyk.......",
        "......kyyk......",
        ".....kyyyk..k...",
        "....kyyxyykkyk..",
        "...kyyxxxyyyyk..",
        "...kyxxxxxyyk...",
        "..kyyxxxxxxyyk..",
        "..koyxxxxxxyok..",
        "..kOoyxxxxyoOk..",
        "..kOooyyyyooOk..",
        "...kOOooooOOk...",
        "...kkdkkkkdkk...",
        "..kddddddddddk..",
        "...kkkkkkkkkk...",
    ],
    'fire1': [
        "................",
        "........k.......",
        ".......kyk......",
        "......kyyk......",
        "..k...kyyyk.....",
        ".kykkyyxyyk.....",
        "..kyyyyxxxyyk...",
        "...kyyxxxxxyk...",
        "..kyyxxxxxxyyk..",
        "..koyxxxxxxyok..",
        "..kOoyxxxxyoOk..",
        "..kOooyyyyooOk..",
        "...kOOooooOOk...",
        "...kkdkkkkdkk...",
        "..kddddddddddk..",
        "...kkkkkkkkkk...",
    ],
}

# --------------------------------------------------------------- bosses (32x32, drawn)


def boss_slime(frame):
    """Gloomgel, a great murky slime."""
    c = Canvas(32, 32)
    body, dark, light = (86, 150, 120), (52, 98, 84), (150, 206, 170)
    squash = 2 if frame else 0
    c.ellipse(16, 20 + squash / 2, 15 + squash, 11 - squash / 2, body)
    c.ellipse(16, 24 + squash / 2, 14 + squash, 7 - squash / 2, dark)
    c.ellipse(16, 21, 13 + squash, 8 - squash / 2, body)
    c.ellipse(10, 14 + squash, 4, 2, light)
    for ex in (10, 22):
        c.ellipse(ex, 18 + squash, 3, 3.5, WHITE)
        c.ellipse(ex + (1 if frame else 0), 19 + squash, 1.5, 2, INK)
    c.rect(12, 25 + squash, 21, 26 + squash, INK)
    return c.outlined(INK)


def boss_golem(frame):
    """The Stone Warden: a block of animated masonry with a single eye."""
    c = Canvas(32, 32)
    s1, s2, s3 = (150, 144, 136), (110, 104, 100), (196, 190, 180)
    c.rect(5, 6, 27, 27, s1)
    c.rect(5, 23, 27, 27, s2)
    c.rect(6, 6, 26, 8, s3)
    for (x, y) in ((8, 11), (19, 13), (11, 19), (22, 20)):
        c.rect(x, y, x + 4, y + 1, s2)
    arm = 2 if frame else 0
    c.rect(0, 12 + arm, 5, 22 + arm, s2)
    c.rect(27, 12 - arm + 2, 32, 22 - arm + 2, s2)
    c.rect(8, 27, 13, 31, s2)
    c.rect(19, 27, 24, 31, s2)
    c.ellipse(16, 14, 5, 4, (250, 230, 120))
    c.ellipse(16, 14, 2.5, 3, (220, 40, 40) if frame else (170, 30, 30))
    c.put(15, 13, WHITE)
    return c.outlined(INK)


def boss_crab(frame):
    """Clawmaw, a giant reef crab."""
    c = Canvas(32, 32)
    sh, dk, li = (222, 92, 60), (160, 52, 40), (250, 160, 120)
    c.ellipse(16, 18, 12, 8, sh)
    c.ellipse(16, 21, 11, 5, dk)
    c.ellipse(16, 17, 10, 6, sh)
    c.ellipse(12, 15, 3, 1.5, li)
    for i, x in enumerate((6, 10, 22, 26)):
        dy = (2 if (i + frame) % 2 else 0)
        c.line(x, 22, x + (-3 if x < 16 else 3), 28 + dy, dk)
        c.line(x + 1, 22, x + (-2 if x < 16 else 4), 28 + dy, dk)
    open_ = 3 if frame else 1
    for side in (-1, 1):
        cx = 16 + side * 12
        c.ellipse(cx, 8, 4, 4, sh)
        c.rect(cx - 1, 4 - open_, cx + 1, 8, (250, 250, 250) if False else sh)
        c.rect(cx - 4, 7, cx + 4, 7 + 1, dk)
        c.line(16 + side * 6, 14, cx, 10, dk)
        c.ellipse(cx, 4, 4, 2.5 + open_ / 2, sh)
        c.rect(cx - 3, 4, cx + 3, 4 + open_, None)
    for ex in (12, 20):
        c.rect(ex, 9, ex + 1, 13, dk)
        c.ellipse(ex + .5, 9, 2, 2, WHITE)
        c.put(ex, 9, INK)
    return c.outlined(INK)


def boss_wraith(frame):
    """The Barrow King, a crowned shade."""
    c = Canvas(32, 32)
    robe, dk, face = (90, 76, 130), (56, 46, 90), (200, 230, 236)
    sway = 1 if frame else -1
    c.poly([(8, 12), (24, 12), (28 + sway, 30), (4 + sway, 30)], robe)
    c.poly([(10, 20), (22, 20), (25 + sway, 30), (7 + sway, 30)], dk)
    for i in range(5):
        x = 5 + sway + i * 5
        c.rect(x, 29, x + 3, 32, robe if i % 2 else None)
    c.ellipse(16, 10, 7, 7, robe)
    c.ellipse(16, 11, 5, 5, (30, 24, 44))
    c.ellipse(13.5, 11, 1.5, 1.5, (120, 250, 200))
    c.ellipse(18.5, 11, 1.5, 1.5, (120, 250, 200))
    gold = (240, 196, 60)
    c.rect(10, 2, 22, 5, gold)
    for x in (10, 15, 20):
        c.rect(x, 0, x + 2, 3, gold)
    c.rect(3, 14 - sway, 8, 18 - sway, face)
    c.rect(24, 14 + sway, 29, 18 + sway, face)
    return c.outlined(INK)


def boss_sorcerer(frame):
    """Vorrak the Ashen, the sorcerer who broke the Sunstone."""
    c = Canvas(32, 32)
    robe, dk, trim = (150, 36, 46), (96, 20, 32), (240, 196, 60)
    c.poly([(10, 12), (22, 12), (27, 31), (5, 31)], robe)
    c.poly([(14, 12), (18, 12), (20, 31), (12, 31)], dk)
    c.rect(5, 29, 27, 31, trim)
    c.ellipse(16, 9, 6, 6, (210, 196, 180))
    c.ellipse(16, 10, 4, 4, (120, 110, 104))
    c.ellipse(14, 9, 1, 1, (255, 90, 40))
    c.ellipse(18, 9, 1, 1, (255, 90, 40))
    c.poly([(9, 7), (16, -1), (23, 7)], dk)
    c.rect(9, 6, 23, 8, trim)
    staff = 4 if frame else 6
    c.rect(26, staff, 28, 31, (110, 72, 40))
    c.ellipse(27, staff, 3, 3, (255, 120, 60) if frame else (255, 220, 80))
    c.rect(4, 15, 9, 19, robe)
    c.rect(23, 15, 27, 19, robe)
    return c.outlined(INK)


BOSSES = {'gloomgel': boss_slime, 'warden': boss_golem, 'clawmaw': boss_crab,
          'barrow': boss_wraith, 'vorrak': boss_sorcerer}

# --------------------------------------------------------------- tiles


def noise(c, x0, y0, w, h, colors, density, seed):
    rnd = random.Random(seed)
    for _ in range(int(w * h * density)):
        c.put(x0 + rnd.randrange(w), y0 + rnd.randrange(h), rnd.choice(colors))


def tile(fill):
    return Canvas(16, 16, fill)


class Scheme:
    """Colors for one set of tiles."""

    def __init__(self, **kw):
        self.__dict__.update(kw)


OVER = Scheme(
    grass=(88, 178, 70), grass2=(72, 156, 58), grass3=(112, 196, 88),
    forest=(52, 128, 52), forest2=(40, 108, 44), forest3=(70, 148, 64),
    sand=(222, 198, 130), sand2=(200, 172, 104), sand3=(236, 218, 160),
    stone=(170, 156, 132), stone2=(146, 132, 110), stone3=(190, 178, 156),
    ash=(118, 110, 104), ash2=(98, 92, 86), ash3=(138, 130, 122),
    canopy=(36, 112, 50), canopy2=(56, 148, 62), canopy3=(100, 186, 84), trunk=(112, 72, 40),
    bush=(44, 136, 60), bush2=(28, 100, 44), bush3=(90, 180, 80),
    rock=(150, 142, 134), rock2=(108, 100, 96), rock3=(194, 188, 178),
    water=(52, 102, 210), water2=(84, 140, 232), water3=(170, 208, 250),
    cliff=(152, 106, 66), cliff2=(116, 78, 48), cliff3=(184, 140, 92),
    wood=(150, 100, 56), wood2=(110, 70, 40),
    grave=(172, 172, 182), grave2=(120, 120, 132), dead=(86, 66, 56),
    spire=(78, 60, 104), spire2=(54, 40, 76), spire3=(118, 96, 150),
    cave=(26, 20, 30), cave2=(40, 32, 44), cavewall=(104, 78, 58), cavewall2=(72, 52, 40),
    flower1=(244, 96, 124), flower2=(250, 236, 100), flower3=(250, 250, 250))


def ground(base, b2, b3, seed, density=.12):
    c = tile(base)
    noise(c, 0, 0, 16, 16, [b2, b2, b3], density, seed)
    return c


def tree_tile(s, ground_rgb, seed):
    c = tile(ground_rgb)
    c.rect(7, 11, 9, 16, s.trunk)
    c.ellipse(8, 7, 7.5, 7, INK)
    c.ellipse(8, 7, 6.5, 6, s.canopy)
    c.ellipse(7, 6, 5, 4.5, s.canopy2)
    rnd = random.Random(seed)
    for _ in range(9):
        c.put(3 + rnd.randrange(9), 2 + rnd.randrange(7), s.canopy3)
    c.ellipse(5, 4, 1.5, 1, s.canopy3)
    c.rect(6, 13, 10, 14, INK)
    return c


def bush_tile(s, ground_rgb):
    c = tile(ground_rgb)
    c.ellipse(8, 9, 7, 6, INK)
    c.ellipse(8, 9, 6, 5, s.bush2)
    c.ellipse(7, 8, 5, 4, s.bush)
    for (x, y) in ((4, 7), (9, 6), (6, 10), (11, 9), (8, 8)):
        c.put(x, y, s.bush3)
    return c


def rock_tile(s, ground_rgb, cracked=False):
    c = tile(ground_rgb)
    c.ellipse(8, 9, 7.5, 6.5, INK)
    c.ellipse(8, 9, 6.5, 5.5, s.rock2)
    c.ellipse(7, 8, 5.5, 4.5, s.rock)
    c.ellipse(5, 6, 2, 1.2, s.rock3)
    if cracked:
        for p in ((8, 4), (8, 5), (9, 6), (8, 7), (7, 8), (8, 9), (10, 10), (9, 11), (6, 10), (11, 7)):
            c.put(*p, INK)
    return c


def water_tile(s, frame=0):
    c = tile(s.water)
    for y in range(16):
        for x in range(16):
            if (x + 2 * y + frame * 3) % 11 == 0 and y % 4 == 1:
                c.put(x, y, s.water2)
                c.put(x + 1, y, s.water3 if (x // 5) % 2 else s.water2)
    return c


def bridge_tile(s, vertical):
    c = tile(s.water)
    for i in range(16):
        for j in range(2, 14):
            col = s.wood if (i % 4) else s.wood2
            if vertical:
                c.put(j, i, col)
            else:
                c.put(i, j, col)
    for i in range(16):
        if vertical:
            c.put(1, i, INK); c.put(14, i, INK)
        else:
            c.put(i, 1, INK); c.put(i, 14, INK)
    return c


def cliff_tile(s, seed):
    c = tile(s.cliff)
    rnd = random.Random(seed)
    for row in range(0, 16, 4):
        off = rnd.randrange(8)
        c.rect(0, row + 3, 16, row + 4, s.cliff2)
        for x in range(off, 16, 8):
            c.rect(x, row, x + 1, row + 3, s.cliff2)
        c.rect(0, row, 16, row + 1, s.cliff3)
    return c


def cave_door_tile(s):
    c = cliff_tile(s, 7)
    c.ellipse(8, 12, 6, 9, INK)
    c.rect(2, 12, 14, 16, INK)
    return c


def temple_wall(base, dark, light):
    c = tile(base)
    for row in range(0, 16, 8):
        c.rect(0, row + 7, 16, row + 8, dark)
        off = 0 if row % 16 == 0 else 4
        for x in range(off, 16, 8):
            c.rect(x, row, x + 1, row + 7, dark)
        c.rect(0, row, 16, row + 1, light)
    return c


def temple_door(base, dark, light):
    c = temple_wall(base, dark, light)
    c.rect(2, 3, 14, 16, INK)
    c.ellipse(8, 4, 6, 3, INK)
    c.rect(1, 3, 2, 16, light)
    c.rect(14, 3, 15, 16, dark)
    return c


def grave_tile(s, ground_rgb):
    c = tile(ground_rgb)
    c.rect(3, 4, 13, 15, INK)
    c.ellipse(8, 5, 5, 4, INK)
    c.rect(4, 5, 12, 14, s.grave)
    c.ellipse(8, 5, 4, 3, s.grave)
    c.rect(7, 6, 9, 12, s.grave2)
    c.rect(5, 8, 11, 9, s.grave2)
    c.rect(2, 14, 14, 16, s.ash2)
    return c


def dead_tree(s, ground_rgb):
    c = tile(ground_rgb)
    d = s.dead
    c.rect(7, 4, 9, 16, d)
    c.line(8, 8, 3, 3, d); c.line(8, 9, 2, 6, d)
    c.line(8, 7, 13, 2, d); c.line(8, 10, 14, 7, d)
    c.line(8, 5, 8, 1, d)
    return c.outlined(INK) if False else c


def flowers(s, seed):
    c = ground(s.grass, s.grass2, s.grass3, seed)
    rnd = random.Random(seed + 9)
    for _ in range(4):
        x, y = 2 + rnd.randrange(12), 2 + rnd.randrange(12)
        col = rnd.choice((s.flower1, s.flower2, s.flower3))
        for dx, dy in ((0, -1), (-1, 0), (1, 0), (0, 1)):
            c.put(x + dx, y + dy, col)
        c.put(x, y, s.flower2)
    return c


def stairs_tile(dark, light):
    c = tile(dark)
    for i in range(4):
        c.rect(1 + i, 2 + i * 3, 15 - i, 4 + i * 3, light)
        c.rect(1 + i, 4 + i * 3, 15 - i, 5 + i * 3, INK)
    return c


def statue_tile(s, ground_rgb, eye):
    c = tile(ground_rgb)
    c.rect(3, 2, 13, 15, INK)
    c.rect(4, 3, 12, 14, s.rock)
    c.rect(4, 11, 12, 14, s.rock2)
    c.ellipse(8, 7, 3, 2.5, WHITE if eye else s.rock2)
    if eye:
        c.ellipse(8, 7, 1.5, 1.5, (210, 40, 40))
    return c


def spire_gate(s, open_):
    c = temple_wall(s.spire, s.spire2, s.spire3)
    c.rect(1, 2, 15, 16, INK)
    if not open_:
        for x in range(2, 15, 3):
            c.rect(x, 2, x + 2, 16, (150, 150, 160))
        c.rect(1, 8, 15, 9, (110, 110, 120))
    return c


# Overworld tile ids. Attribute bits: 1 solid, 2 water (solid, arrows fly over),
# 4 bombable, 8 burnable, 16 door (walk in to go inside), 32 slows?, 64 shootable eye.
OW_TILES = [
    ('grass', 0), ('grass_b', 0), ('flowers', 0), ('path', 0), ('forest', 0),
    ('stone', 0), ('ash', 0), ('tree', 1), ('pine', 1), ('bush', 1 | 8), ('rock', 1),
    ('crack', 1 | 4), ('water', 1 | 2), ('bridge_h', 0), ('bridge_v', 0), ('cliff', 1),
    ('cave', 16), ('twall', 1), ('tdoor', 16), ('grave', 1), ('deadtree', 1), ('stairs', 16),
    ('statue', 1 | 64), ('statue_done', 1), ('swall', 1), ('sgate', 1), ('sgate_open', 16),
    ('cfloor', 0), ('cwall', 1), ('ash_rock', 1), ('stone_rock', 1), ('forest_tree', 1),
    ('sand', 0), ('sand_rock', 1), ('ash_bush', 1 | 8), ('sand_tree', 1), ('ash_crack', 1 | 4),
    ('stone_crack', 1 | 4), ('forest_bush', 1 | 8), ('dock', 0),
    ('twall2', 1), ('tdoor2', 16), ('twall3', 1), ('tdoor3', 16), ('twall4', 1), ('tdoor4', 16),
    ('ashcave', 16), ('stonecave', 16), ('reeds', 0), ('cgem', 0),
]
OW = {name: i for i, (name, _) in enumerate(OW_TILES)}


def overworld_tiles():
    s = OVER
    t = {}
    t['grass'] = ground(s.grass, s.grass2, s.grass3, 1)
    t['grass_b'] = ground(s.grass, s.grass2, s.grass3, 2, .2)
    t['flowers'] = flowers(s, 3)
    t['path'] = ground(s.sand, s.sand2, s.sand3, 4)
    t['sand'] = ground(s.sand, s.sand2, s.sand3, 41, .08)
    t['forest'] = ground(s.forest, s.forest2, s.forest3, 5, .18)
    t['stone'] = ground(s.stone, s.stone2, s.stone3, 6)
    t['ash'] = ground(s.ash, s.ash2, s.ash3, 7)
    t['tree'] = tree_tile(s, s.grass, 8)
    t['forest_tree'] = tree_tile(s, s.forest, 9)
    t['sand_tree'] = tree_tile(s, s.sand, 10)
    pine = Scheme(**{**s.__dict__, 'canopy': (24, 84, 56), 'canopy2': (34, 112, 70), 'canopy3': (70, 150, 96)})
    t['pine'] = tree_tile(pine, s.forest, 11)
    t['bush'] = bush_tile(s, s.grass)
    t['forest_bush'] = bush_tile(s, s.forest)
    ashb = Scheme(**{**s.__dict__, 'bush': (96, 104, 70), 'bush2': (64, 70, 48), 'bush3': (140, 146, 100)})
    t['ash_bush'] = bush_tile(ashb, s.ash)
    t['rock'] = rock_tile(s, s.grass)
    t['crack'] = rock_tile(s, s.grass, True)
    t['stone_rock'] = rock_tile(s, s.stone)
    t['stone_crack'] = rock_tile(s, s.stone, True)
    t['ash_rock'] = rock_tile(s, s.ash)
    t['ash_crack'] = rock_tile(s, s.ash, True)
    t['sand_rock'] = rock_tile(s, s.sand)
    t['water'] = water_tile(s)
    t['bridge_h'] = bridge_tile(s, False)
    t['bridge_v'] = bridge_tile(s, True)
    t['dock'] = bridge_tile(s, True)
    t['cliff'] = cliff_tile(s, 12)
    t['cave'] = cave_door_tile(s)
    st = Scheme(**{**s.__dict__, 'cliff': s.stone2, 'cliff2': (110, 98, 82), 'cliff3': s.stone3})
    t['stonecave'] = cave_door_tile(st)
    ac = Scheme(**{**s.__dict__, 'cliff': s.ash2, 'cliff2': (70, 64, 60), 'cliff3': s.ash3})
    t['ashcave'] = cave_door_tile(ac)
    schemes = [((96, 128, 84), (64, 92, 58), (132, 164, 112)),     # mossy crypt
               ((150, 140, 128), (104, 96, 90), (190, 182, 170)),  # stone keep
               ((76, 130, 170), (48, 88, 124), (120, 176, 210)),   # tide shrine
               ((132, 100, 80), (90, 66, 52), (170, 136, 108))]    # ash barrow
    for i, sc in enumerate(schemes):
        sfx = '' if i == 0 else str(i + 1)
        t['twall' + sfx] = temple_wall(*sc)
        t['tdoor' + sfx] = temple_door(*sc)
    t['grave'] = grave_tile(s, s.ash)
    t['deadtree'] = dead_tree(s, s.ash)
    t['stairs'] = stairs_tile(s.cave, s.stone3)
    t['statue'] = statue_tile(s, s.sand, True)
    t['statue_done'] = statue_tile(s, s.sand, False)
    t['swall'] = temple_wall(s.spire, s.spire2, s.spire3)
    t['sgate'] = spire_gate(s, False)
    t['sgate_open'] = spire_gate(s, True)
    t['cfloor'] = ground(s.cave, s.cave2, s.cave2, 13, .06)
    t['cwall'] = temple_wall(s.cavewall, s.cavewall2, (130, 100, 76))
    reeds = ground(s.grass, s.grass2, s.grass3, 14)
    for x in (2, 5, 9, 12):
        reeds.line(x, 15, x + 1, 6 + x % 3, (60, 120, 50))
    t['reeds'] = reeds
    cg = ground(s.cave, s.cave2, s.cave2, 15, .06)
    t['cgem'] = cg
    return [t[name] for name, _ in OW_TILES]


# Dungeon tile ids, the same in every dungeon. Doors: N and S doors are two
# tiles wide (left and right halves), E and W doors one tile.
DG_TILES = [
    ('floor', 0), ('floor2', 0), ('wall_n', 1), ('wall_s', 1), ('wall_w', 1), ('wall_e', 1),
    ('corner_nw', 1), ('corner_ne', 1), ('corner_sw', 1), ('corner_se', 1),
    ('block', 1), ('push', 1), ('pit', 1 | 2), ('stairs', 16), ('torch', 1), ('torch_lit', 1),
    ('statue', 1),
    # door tiles: open (walk through), locked (key), shut (shutter), crack (bombable wall)
    ('n_open_l', 0), ('n_open_r', 0), ('s_open_l', 0), ('s_open_r', 0), ('w_open', 0), ('e_open', 0),
    ('n_lock_l', 1), ('n_lock_r', 1), ('s_lock_l', 1), ('s_lock_r', 1), ('w_lock', 1), ('e_lock', 1),
    ('n_shut_l', 1), ('n_shut_r', 1), ('s_shut_l', 1), ('s_shut_r', 1), ('w_shut', 1), ('e_shut', 1),
    ('n_crack_l', 1 | 4), ('n_crack_r', 1 | 4), ('s_crack_l', 1 | 4), ('s_crack_r', 1 | 4),
    ('w_crack', 1 | 4), ('e_crack', 1 | 4),
    ('n_hole_l', 0), ('n_hole_r', 0), ('s_hole_l', 0), ('s_hole_r', 0), ('w_hole', 0), ('e_hole', 0),
    ('exit_l', 0), ('exit_r', 0), ('pedestal', 1), ('carpet', 0),
    # shutter doors while open: they look like open doors but can close
    ('n_sopen_l', 0), ('n_sopen_r', 0), ('s_sopen_l', 0), ('s_sopen_r', 0), ('w_sopen', 0), ('e_sopen', 0),
]
DG = {name: i for i, (name, _) in enumerate(DG_TILES)}

DUNGEON_SCHEMES = [
    # floor, floor2, wall, wall dark, wall light, accent
    dict(floor=(70, 92, 66), floor2=(60, 80, 56), wall=(96, 128, 84), wd=(56, 80, 50), wl=(136, 170, 112),
         accent=(150, 200, 110)),
    dict(floor=(104, 98, 92), floor2=(90, 84, 80), wall=(150, 140, 128), wd=(96, 88, 82), wl=(196, 186, 172),
         accent=(220, 200, 150)),
    dict(floor=(54, 86, 116), floor2=(44, 74, 102), wall=(76, 130, 170), wd=(40, 76, 110), wl=(124, 180, 214),
         accent=(130, 230, 230)),
    dict(floor=(96, 72, 60), floor2=(84, 62, 52), wall=(132, 100, 80), wd=(82, 60, 48), wl=(176, 140, 110),
         accent=(230, 140, 80)),
    dict(floor=(60, 46, 80), floor2=(50, 38, 68), wall=(98, 74, 130), wd=(56, 40, 80), wl=(144, 116, 180),
         accent=(250, 90, 90)),
]


def dungeon_tiles(sc):
    t = {}
    fl, fl2, wa, wd, wl, ac = sc['floor'], sc['floor2'], sc['wall'], sc['wd'], sc['wl'], sc['accent']
    f = tile(fl)
    f.rect(0, 0, 16, 1, fl2); f.rect(0, 0, 1, 16, fl2)
    f.rect(8, 8, 9, 9, fl2)
    t['floor'] = f
    f2 = tile(fl)
    f2.rect(0, 0, 16, 1, fl2); f2.rect(0, 0, 1, 16, fl2)
    f2.rect(4, 4, 12, 12, fl2); f2.rect(6, 6, 10, 10, fl)
    t['floor2'] = f2

    def wall(side):
        c = tile(wa)
        # bricks running along the wall, lit from the room side
        for i in range(0, 16, 4):
            for j in range(16):
                if side in 'ns':
                    if (j + (i // 4) * 4) % 8 == 0:
                        c.put(j, i, wd); c.put(j, i + 1, wd); c.put(j, i + 2, wd)
                    c.put(j, i + 3, wd)
                else:
                    if (j + (i // 4) * 4) % 8 == 0:
                        c.put(i, j, wd); c.put(i + 1, j, wd); c.put(i + 2, j, wd)
                    c.put(i + 3, j, wd)
        edge = {'n': (0, 14, 16, 16), 's': (0, 0, 16, 2), 'w': (14, 0, 16, 16), 'e': (0, 0, 2, 16)}[side]
        c.rect(*edge, wl)
        return c
    for sd in 'nswe':
        t['wall_' + sd] = wall(sd)
    for name, (a, b) in {'corner_nw': ('n', 'w'), 'corner_ne': ('n', 'e'),
                         'corner_sw': ('s', 'w'), 'corner_se': ('s', 'e')}.items():
        c = tile(wd)
        c.rect(3, 3, 13, 13, wa)
        t[name] = c
    b = tile(fl)
    b.rect(1, 1, 15, 15, INK); b.rect(2, 2, 14, 14, wa); b.rect(2, 2, 14, 4, wl); b.rect(2, 12, 14, 14, wd)
    b.rect(5, 6, 11, 10, wd)
    t['block'] = b
    p = tile(fl)
    p.rect(1, 1, 15, 15, INK); p.rect(2, 2, 14, 14, wa); p.rect(2, 2, 14, 4, wl); p.rect(2, 12, 14, 14, wd)
    p.rect(5, 6, 11, 10, wd)
    t['push'] = p
    pit = tile(INK)
    pit.rect(0, 0, 16, 3, wd)
    t['pit'] = pit
    t['stairs'] = stairs_tile(INK, wl)
    for lit in (0, 1):
        c = tile(fl)
        c.rect(4, 7, 12, 15, INK); c.rect(5, 8, 11, 14, wd); c.rect(5, 8, 11, 9, wl)
        if lit:
            c.ellipse(8, 5, 3, 4.5, (250, 150, 40)); c.ellipse(8, 6, 1.5, 2.5, (255, 240, 140))
        else:
            c.rect(6, 6, 10, 8, INK)
        t['torch_lit' if lit else 'torch'] = c
    st = tile(fl)
    st.rect(3, 1, 13, 15, INK); st.rect(4, 2, 12, 14, wl); st.rect(4, 9, 12, 14, wa)
    st.ellipse(8, 5, 2.5, 2.5, wd); st.put(7, 5, ac); st.put(9, 5, ac)
    t['statue'] = st

    def door(side, kind):
        c = wall(side)
        horiz = side in 'ns'
        if kind == 'crack':
            for k in range(6):
                x, y = 4 + k * 2 % 9, 3 + (k * 5) % 10
                c.put(x, y, INK); c.put(x + 1, y + 1, INK)
            return c
        dark = (16, 12, 20)
        if horiz:
            c.rect(0, 0, 16, 16, dark if kind in ('open', 'hole') else wd)
        else:
            c.rect(0, 0, 16, 16, dark if kind in ('open', 'hole') else wd)
        if kind == 'lock':
            c.rect(3, 3, 13, 13, (180, 130, 60)); c.rect(4, 4, 12, 12, (210, 160, 70))
            c.ellipse(8, 7, 2, 2, INK); c.rect(7, 8, 9, 11, INK)
        elif kind == 'shut':
            for k in range(1, 16, 3):
                if horiz:
                    c.rect(k, 0, k + 2, 16, (130, 130, 140))
                else:
                    c.rect(0, k, 16, k + 2, (130, 130, 140))
        elif kind == 'hole':
            for (x, y) in ((1, 1), (14, 2), (2, 13), (13, 14), (7, 0), (0, 8)):
                c.rect(x, y, x + 2, y + 2, wa)
        return c

    for kind in ('open', 'lock', 'shut', 'crack', 'hole'):
        for sd in 'ns':
            full = door(sd, kind)
            t[f'{sd}_{kind}_l'] = full
            t[f'{sd}_{kind}_r'] = full
        t[f'w_{kind}'] = door('w', kind)
        t[f'e_{kind}'] = door('e', kind)
    for sd in ('n_', 's_'):
        t[sd + 'sopen_l'] = t[sd + 'open_l']
        t[sd + 'sopen_r'] = t[sd + 'open_r']
    t['w_sopen'] = t['w_open']
    t['e_sopen'] = t['e_open']
    ex = tile((16, 12, 20))
    t['exit_l'] = ex
    t['exit_r'] = ex
    pe = tile(fl)
    pe.rect(2, 4, 14, 15, INK); pe.rect(3, 5, 13, 14, wl); pe.rect(3, 11, 13, 14, wa)
    t['pedestal'] = pe
    cp = tile((150, 40, 50))
    cp.rect(0, 0, 16, 1, (220, 180, 60)); cp.rect(0, 15, 16, 16, (220, 180, 60))
    t['carpet'] = cp
    return [t[name] for name, _ in DG_TILES]


# --------------------------------------------------------------- font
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
    ',': '00000000000408', 'x': '0000110a040a11', '(': '02040808080402', ')': '08040202020408',
}
