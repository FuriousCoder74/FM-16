"""Sunstone's world: the overworld of Aldmere, five dungeons and the caves.

Every area is a grid of screens, each 20 by 11 tiles of 16 pixels. The
overworld is 8 by 6 screens. Screens are generated from a region style and
a few hand-placed landmarks, then checked: every opening and every entrance
must be reachable on foot. Dungeons are drawn room by room from templates.
"""
import random

from art import OW, DG

SW, SH = 20, 11              # screen size in tiles

# --------------------------------------------------------------- enemies and things
# Entity types shared with the game. Keep in step with ENTITY table in assets.py.
E = dict(
    slime=1, slimeb=2, beetle=3, plant=4, bat=5, skel=6, gob=7, ghost=8, wisp=9,
    gloomgel=20, warden=21, clawmaw=22, barrow=23, vorrak=24)

# Items a room or cave can hold.
ITEM = dict(none=0, sword=1, bombs=2, bow=3, lantern=4, silver=5, heart=6, potion=7, key=8,
            shard=9, container=6)

# Room special kinds.
SP = dict(none=0, key_clear=1, item_clear=2, boss=3, hermit=4, shop=5, gift=6, torches=7,
          push=8, item=9)

NAMES = ['MEADOW', 'GREENWOOD', 'HIGHCRAGS', 'MIRRORLAKE', 'GRAVEMOOR', 'SPIRE GATE',
         'MOSSY CRYPT', 'STONE KEEP', 'TIDE SHRINE', 'ASH BARROW', 'VORRAK SPIRE', 'CAVE']

# --------------------------------------------------------------- overworld
REGION = [
    "MMMSSMLL",
    "FMMMMMLL",
    "FFMMMLLL",
    "FFPPPGGG",
    "FFPPPGGG",
    "FFPPPGGG",
]
NAME_OF = {'P': 0, 'F': 1, 'M': 2, 'L': 3, 'G': 4, 'S': 5}

STYLE = {
    'P': dict(ground='grass', alt=['flowers', 'grass_b'], border='tree', solid=['tree', 'bush', 'rock'],
              crack='crack', cave='cave', density=.09, thick=1, enemies=[('slime', 3), ('beetle', 2)]),
    'F': dict(ground='forest', alt=['forest'], border='forest_tree', solid=['forest_tree', 'pine', 'forest_bush'],
              crack='crack', cave='cave', density=.15, thick=2, enemies=[('beetle', 2), ('plant', 2), ('gob', 1)]),
    'M': dict(ground='stone', alt=['stone'], border='cliff', solid=['stone_rock', 'stone_rock', 'cliff'],
              crack='stone_crack', cave='stonecave', density=.10, thick=2, enemies=[('gob', 3), ('bat', 2)]),
    'L': dict(ground='grass', alt=['reeds', 'grass_b', 'sand'], border='water', solid=['sand_tree', 'bush', 'water'],
              crack='crack', cave='cave', density=.08, thick=1, enemies=[('slimeb', 3), ('plant', 1), ('beetle', 1)]),
    'G': dict(ground='ash', alt=['ash'], border='deadtree', solid=['grave', 'grave', 'ash_rock', 'deadtree'],
              crack='ash_crack', cave='ashcave', density=.11, thick=1, enemies=[('ghost', 2), ('skel', 2), ('bat', 1)]),
    'S': dict(ground='ash', alt=['ash'], border='swall', solid=['swall'],
              crack='ash_crack', cave='ashcave', density=0, thick=2, enemies=[]),
}


def pair(a, b):
    return tuple(sorted((a, b)))


LINKS = {}       # (screenA, screenB) -> kind: open, bomb, burn, bridge


def link(a, b, kind='open'):
    LINKS[pair(a, b)] = kind


for y in range(3, 6):                       # the meadow: every neighbor connects
    for x in range(2, 5):
        if x < 4:
            link((x, y), (x + 1, y))
        if y < 5:
            link((x, y), (x, y + 1))
for a, b in [((0, 1), (0, 2)), ((0, 2), (1, 2)), ((1, 2), (1, 3)), ((0, 2), (0, 3)), ((0, 3), (0, 4)),
             ((0, 4), (1, 4)), ((1, 4), (1, 5)), ((0, 4), (0, 5)), ((0, 5), (1, 5)), ((0, 3), (1, 3)),
             ((1, 3), (2, 3)), ((1, 5), (2, 5))]:
    link(a, b)                              # Greenwood and its two paths to the meadow
for a, b in [((2, 2), (3, 2)), ((3, 2), (4, 2)), ((2, 2), (2, 1)), ((4, 2), (4, 1)), ((1, 1), (2, 1)),
             ((2, 1), (3, 1)), ((3, 1), (4, 1)), ((4, 1), (5, 1)), ((1, 1), (1, 0)), ((0, 0), (1, 0)),
             ((1, 0), (2, 0)), ((5, 1), (5, 0)), ((3, 1), (3, 0)), ((3, 0), (4, 0))]:
    link(a, b)                              # the Highcrags and the spire courtyard
link((3, 3), (3, 2), 'bomb')                # boulders block the pass until the bombs
for a, b in [((5, 1), (6, 1)), ((6, 0), (7, 0)), ((6, 0), (6, 1)), ((6, 1), (7, 1)), ((7, 0), (7, 1)),
             ((6, 1), (6, 2)), ((5, 2), (6, 2))]:
    link(a, b)                              # Mirrorlake, reached over the crags
link((6, 2), (7, 2), 'bridge')              # the island bridge rises when the statue is shot
for a, b in [((5, 3), (6, 3)), ((6, 3), (7, 3)), ((5, 4), (6, 4)), ((6, 4), (7, 4)), ((5, 5), (6, 5)),
             ((6, 5), (7, 5)), ((5, 3), (5, 4)), ((5, 4), (5, 5)), ((6, 4), (6, 5)), ((7, 3), (7, 4)),
             ((7, 4), (7, 5))]:
    link(a, b)                              # Gravemoor
link((4, 4), (5, 4), 'burn')                # thornbushes until the lantern


# Openings fixed by hand where a landmark needs the room.
OPENING = {pair((6, 1), (6, 2)): 4, pair((6, 2), (7, 2)): 4, pair((3, 1), (3, 0)): 8,
           pair((3, 0), (4, 0)): 7}


def opening(a, b):
    """Opening position along the shared edge: same on both sides."""
    if pair(a, b) in OPENING:
        return OPENING[pair(a, b)]
    (x0, y0), (x1, y1) = pair(a, b)
    h = (x0 * 31 + y0 * 17 + x1 * 7 + y1 * 13) % 97
    if y0 == y1:                            # east-west edge: rows
        return 2 + h % 5                    # rows r..r+2
    return 4 + h % 9                        # north-south: columns c..c+3


# Landmarks stamped onto screens. Coordinates are tile x, y within the screen.
STAMPS = {
    (3, 5): [('cave', 3, 3, 'hermit')],
    (2, 4): [('cave', 13, 3, 'shop')],
    (0, 1): [('temple', 7, 2, 1)],
    (0, 0): [('temple', 9, 3, 2)],
    (7, 5): [('temple', 9, 3, 4)],
    (3, 0): [('spire',)],
    (4, 0): [('spirewall',)],
    (6, 2): [('shore',)],
    (7, 2): [('island',)],
    (5, 0): [('secretcave', 14, 3, 'heart1', 'bomb')],
    (1, 4): [('secretstairs', 5, 6, 'heart2', 'burn')],
    (7, 0): [('secretcave', 6, 4, 'heart3', 'bomb')],
}
START = ((3, 5), 9, 7)          # screen, tile x, tile y


class Screen:
    def __init__(self, sx, sy):
        self.sx, self.sy = sx, sy
        self.region = REGION[sy][sx]
        self.t = [[None] * SW for _ in range(SH)]
        self.reserved = [[False] * SW for _ in range(SH)]
        self.must_reach = []          # (x, y) tiles that must be walkable-reachable or adjacent


def solid_ow(name):
    from art import OW_TILES
    return dict(OW_TILES)[name] & 1


def build_overworld(entrances, secrets):
    style = STYLE
    screens = {}
    for sy in range(6):
        for sx in range(8):
            screens[sx, sy] = make_screen(sx, sy, style[REGION[sy][sx]], entrances, secrets)
    data = bytearray(160 * 66)
    for (sx, sy), s in screens.items():
        for y in range(SH):
            for x in range(SW):
                data[(sy * SH + y) * 160 + sx * SW + x] = OW[s.t[y][x]]
    return data, screens


def make_screen(sx, sy, st, entrances, secrets):
    rnd = random.Random(sx * 101 + sy * 7 + 3)
    for attempt in range(200):
        s = Screen(sx, sy)
        g = st['ground']
        for y in range(SH):
            for x in range(SW):
                s.t[y][x] = g
                if st['alt'] and rnd.random() < .12:
                    s.t[y][x] = rnd.choice(st['alt'])
                    if s.t[y][x] == 'sand' and s.region != 'L':
                        s.t[y][x] = g
        border(s, st, rnd)
        stamp(s, st, entrances, secrets)
        interior(s, st, rnd, attempt)
        if reachable(s):
            return s
    raise SystemExit(f'screen {sx},{sy}: could not make a connected layout')


def border(s, st, rnd):
    th = st['thick']
    bt = st['border']
    for y in range(SH):
        for x in range(SW):
            if x < th or x >= SW - th or y < th or y >= SH - th:
                s.t[y][x] = bt if bt != 'water' or rnd.random() < .8 else 'sand_tree'
    sx, sy = s.sx, s.sy
    for (dx, dy) in ((0, -1), (0, 1), (-1, 0), (1, 0)):
        n = (sx + dx, sy + dy)
        kind = LINKS.get(pair((sx, sy), n))
        if not kind:
            continue
        pos = opening((sx, sy), n)
        if dy:
            cells = [(c, y) for c in range(pos, pos + 4) for y in (range(0, th) if dy < 0 else range(SH - th, SH))]
            edge = [(c, 0 if dy < 0 else SH - 1) for c in range(pos, pos + 4)]
        else:
            cells = [(x, r) for r in range(pos, pos + 3) for x in (range(0, th) if dx < 0 else range(SW - th, SW))]
            edge = [(0 if dx < 0 else SW - 1, r) for r in range(pos, pos + 3)]
        if kind == 'bridge':
            # a single bridge row across water, raised by the statue
            r = pos + 1
            cells = [(x, r) for x in (range(0, th) if dx < 0 else range(SW - th, SW))]
            edge = [(0 if dx < 0 else SW - 1, r)]
        for (x, y) in cells:
            s.t[y][x] = st['ground']
            s.reserved[y][x] = True
        gate = None
        if kind == 'bomb' and (sx, sy) == (3, 3):
            gate = st['crack']
        if kind == 'burn' and (sx, sy) == (4, 4):
            gate = 'bush'
        if gate:
            for (x, y) in cells:
                if (dy and ((dy < 0 and y == th - 1) or (dy > 0 and y == SH - th))) or \
                        (dx and ((dx < 0 and x == th - 1) or (dx > 0 and x == SW - th))):
                    s.t[y][x] = gate
        if kind == 'bridge':
            s.bridge_row = pos + 1
            continue
        if not gate:
            s.must_reach += edge
        # a clear lane inward from the opening
        for (x, y) in edge:
            for k in range(1, 5):
                xx, yy = x - dx * k, y - dy * k
                if 0 <= xx < SW and 0 <= yy < SH:
                    s.reserved[yy][xx] = True


def place_door(s, x, y, name):
    s.t[y][x] = name
    s.reserved[y][x] = True
    for k in (1, 2):
        if y + k < SH:
            s.reserved[y + k][x] = True
    s.must_reach.append((x, y + 1))


def stamp(s, st, entrances, secrets):
    key = (s.sx, s.sy)
    for item in STAMPS.get(key, []):
        kind = item[0]
        if kind == 'cave':
            _, x, y, what = item
            for dx in (-1, 0, 1):
                for dy in (-1, 0):
                    s.t[y + dy][x + dx] = 'cliff' if s.region != 'M' else 'cliff'
                    s.reserved[y + dy][x + dx] = True
            place_door(s, x, y, st['cave'])
            entrances.append((0, key, x, y, what))
        elif kind == 'temple':
            _, x, y, d = item
            sfx = '' if d == 1 else str(d)
            for dy in range(3):
                for dx in range(5):
                    s.t[y + dy][x + dx] = 'twall' + sfx
                    s.reserved[y + dy][x + dx] = True
            place_door(s, x + 2, y + 2, 'tdoor' + sfx)
            entrances.append((0, key, x + 2, y + 2, f'dungeon{d}'))
        elif kind == 'spire':
            for y in range(0, 5):
                for x in range(SW):
                    s.t[y][x] = 'swall'
                    s.reserved[y][x] = True
            place_door(s, 10, 4, 'sgate')
            s.must_reach.remove((10, 5))
            s.must_reach.append((10, 5))
            entrances.append((0, key, 10, 4, 'dungeon5'))
            for y in range(5, SH):
                for x in range(SW):
                    s.reserved[y][x] = True
        elif kind == 'spirewall':
            for y in range(0, 6):
                for x in range(SW):
                    s.t[y][x] = 'swall'
                    s.reserved[y][x] = True
            for y in range(6, SH):
                for x in range(SW):
                    s.reserved[y][x] = True
        elif kind == 'shore':
            # land on the west, water to the east crossed by the hidden bridge
            r = s.bridge_row
            for y in range(SH):
                for x in range(12, SW):
                    if not s.reserved[y][x] or x >= 12:
                        s.t[y][x] = 'water'
                        s.reserved[y][x] = True
            for x in range(10, 12):
                for y in range(SH):
                    if s.t[y][x] not in ('tree',) and y not in (0, SH - 1):
                        s.t[y][x] = 'sand'
                    s.reserved[y][x] = True
            s.t[r - 2][11] = 'statue'
            bridge = [((s.sx, s.sy), x, r) for x in range(12, SW)]
            secrets.append(dict(area=0, screen=key, x=11, y=r - 2, become='statue_done',
                                extra=[(sc, x, y, 'bridge_h') for sc, x, y in bridge]
                                + [((7, 2), x, r, 'bridge_h') for x in range(0, 6)]))
            s.must_reach.append((10, r - 2))
        elif kind == 'island':
            r = s.bridge_row
            for y in range(SH):
                for x in range(SW):
                    s.t[y][x] = 'water'
                    s.reserved[y][x] = True
            for y in range(2, 9):
                for x in range(6, 17):
                    if ((x - 11) / 5.6) ** 2 + ((y - 5.5) / 3.6) ** 2 <= 1:
                        s.t[y][x] = 'sand' if (x + y) % 3 else 'grass'
            for x in range(0, 7):
                s.t[r][x] = 'water'
            for dy in range(3):
                for dx in range(5):
                    s.t[2 + dy][9 + dx] = 'twall3'
            s.t[4][11] = 'tdoor3'
            entrances.append((0, key, 11, 4, 'dungeon3'))
            s.island = True
        elif kind in ('secretcave', 'secretstairs'):
            _, x, y, what, how = item
            hidden = st['cave'] if kind == 'secretcave' else 'stairs'
            if kind == 'secretcave':
                for dx in (-1, 0, 1):
                    s.t[y - 1][x + dx] = 'cliff'
                    s.reserved[y - 1][x + dx] = True
                s.t[y][x - 1] = 'cliff'
                s.t[y][x + 1] = 'cliff'
                s.reserved[y][x - 1] = s.reserved[y][x + 1] = True
            cover = st['crack'] if how == 'bomb' else (
                'forest_bush' if s.region == 'F' else 'bush')
            s.t[y][x] = cover
            s.reserved[y][x] = True
            for k in (1, 2):
                s.reserved[y + k][x] = True
            s.must_reach.append((x, y + 1))
            secrets.append(dict(area=0, screen=key, x=x, y=y, become=hidden, extra=[]))
            entrances.append((0, key, x, y, what))


def interior(s, st, rnd, attempt):
    dens = st['density'] * max(.2, 1 - attempt * .03)
    if getattr(s, 'island', False) or s.region == 'S':
        return
    th = st['thick']
    solids = st['solid']
    n = int((SW - 2 * th) * (SH - 2 * th) * dens)
    for _ in range(n):
        cx, cy = rnd.randrange(th + 1, SW - th - 1), rnd.randrange(th + 1, SH - th - 1)
        kind = rnd.choice(solids)
        shape = rnd.choice([[(0, 0)], [(0, 0), (1, 0)], [(0, 0), (0, 1)], [(0, 0), (1, 0), (0, 1), (1, 1)],
                            [(0, 0), (1, 0), (2, 0)]])
        if kind == 'water':
            shape = [(dx, dy) for dx in range(3) for dy in range(2)]
        for dx, dy in shape:
            x, y = cx + dx, cy + dy
            if th <= x < SW - th and th <= y < SH - th and not s.reserved[y][x]:
                s.t[y][x] = kind


def walkable(name):
    return not solid_ow(name)


def reachable(s):
    if not s.must_reach:
        return True
    start = s.must_reach[0]
    seen = {start}
    todo = [start]
    while todo:
        x, y = todo.pop()
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            xx, yy = x + dx, y + dy
            if 0 <= xx < SW and 0 <= yy < SH and (xx, yy) not in seen and walkable(s.t[yy][xx]):
                seen.add((xx, yy))
                todo.append((xx, yy))
    return all(p in seen for p in s.must_reach)


# --------------------------------------------------------------- dungeons
TEMPLATES = {
    'empty': [".................."] * 9,
    'entry': [
        "..................",
        "..................",
        "..S............S..",
        "..................",
        "..................",
        "..................",
        "..S............S..",
        "..................",
        "..................",
    ],
    'quad': [
        "..................",
        "..BB..........BB..",
        "..BB..........BB..",
        "..................",
        "..................",
        "..................",
        "..BB..........BB..",
        "..BB..........BB..",
        "..................",
    ],
    'ring': [
        "..................",
        "..................",
        "......BBBBBB......",
        "......B....B......",
        "..................",
        "......B....B......",
        "......BBBBBB......",
        "..................",
        "..................",
    ],
    'moat': [
        "..................",
        ".PPPPPPP..PPPPPPP.",
        ".P..............P.",
        ".P..............P.",
        "..................",
        ".P..............P.",
        ".P..............P.",
        ".PPPPPPP..PPPPPPP.",
        "..................",
    ],
    'rows': [
        "..................",
        "..B.B.B.B..B.B.B..",
        "..................",
        "..................",
        "..................",
        "..................",
        "..................",
        "..B.B.B.B..B.B.B..",
        "..................",
    ],
    'maze': [
        "..................",
        ".BBBBBB....BBBBBB.",
        "......B....B......",
        "..BB..B....B..BB..",
        "..................",
        "..BB..B....B..BB..",
        "......B....B......",
        ".BBBBBB....BBBBBB.",
        "..................",
    ],
    'pits': [
        "..................",
        "..PPPP......PPPP..",
        "..PPPP......PPPP..",
        "..................",
        "..................",
        "..................",
        "..PPPP......PPPP..",
        "..PPPP......PPPP..",
        "..................",
    ],
    'pools': [
        "..................",
        "..PPPP......PPPP..",
        "..P..P......P..P..",
        "..PPPP......PPPP..",
        "..................",
        "..PPPP......PPPP..",
        "..P..P......P..P..",
        "..PPPP......PPPP..",
        "..................",
    ],
    'boss': [
        "..................",
        ".S..............S.",
        "..................",
        "..................",
        "..................",
        "..................",
        "..................",
        ".S..............S.",
        "..................",
    ],
    'torches': [
        "..................",
        "..T............T..",
        "..................",
        "..................",
        "..................",
        "..................",
        "..................",
        "..T............T..",
        "..................",
    ],
    'push': [
        "..................",
        "..................",
        "....BBBB..BBBB....",
        "..................",
        "........#.........",
        "..................",
        "....BBBB..BBBB....",
        "..................",
        "..................",
    ],
    'treasure': [
        "..................",
        "..................",
        "..S....cccc....S..",
        ".......cccc.......",
        ".......cccc.......",
        ".......cccc.......",
        "..S....cccc....S..",
        "..................",
        "..................",
    ],
    'cross': [
        "..................",
        "..................",
        "..BBBBB....BBBBB..",
        "..................",
        "..................",
        "..................",
        "..BBBBB....BBBBB..",
        "..................",
        "..................",
    ],
}
TCHARS = {'.': 'floor', ',': 'floor2', 'B': 'block', 'P': 'pit', 'S': 'statue', 'T': 'torch', '#': 'push',
          'c': 'carpet'}

# Each dungeon: grid size, start room, rooms and the doors between them.
# Rooms: (x, y): (template, [(enemy, count), ...], special, param)
# Doors: ((x, y), side, kind) with kind open, lock, shut or crack.
DUNGEONS = [
    dict(name='MOSSY CRYPT', size=(3, 4), start=(1, 3), boss='gloomgel', item='bombs', rooms={
        (1, 3): ('entry', [], 'none', 0),
        (1, 2): ('quad', [('slime', 3)], 'none', 0),
        (0, 2): ('rows', [('bat', 3)], 'key_clear', 0),
        (2, 2): ('ring', [('skel', 2)], 'none', 0),
        (1, 1): ('cross', [('skel', 2), ('slime', 2)], 'none', 0),
        (0, 1): ('pits', [('bat', 2), ('slime', 2)], 'key_clear', 0),
        (2, 1): ('treasure', [('slime', 4)], 'item_clear', 'bombs'),
        (1, 0): ('boss', [('gloomgel', 1)], 'boss', 0),
    }, doors=[((1, 3), 'n', 'open'), ((1, 2), 'w', 'open'), ((1, 2), 'e', 'open'), ((1, 2), 'n', 'lock'),
              ((2, 2), 'n', 'crack'), ((1, 1), 'e', 'shut'), ((1, 1), 'w', 'open'), ((1, 1), 'n', 'lock'),
              ((1, 0), 's', 'shut')]),
    dict(name='STONE KEEP', size=(3, 4), start=(1, 3), boss='warden', item='bow', rooms={
        (1, 3): ('entry', [], 'none', 0),
        (1, 2): ('maze', [('skel', 3)], 'none', 0),
        (2, 2): ('quad', [('gob', 2), ('bat', 1)], 'key_clear', 0),
        (2, 1): ('push', [], 'push', 0),
        (2, 0): ('treasure', [('skel', 2)], 'item_clear', 'bow'),
        (0, 2): ('rows', [('gob', 3)], 'key_clear', 0),
        (1, 1): ('ring', [('skel', 2), ('bat', 2)], 'none', 0),
        (1, 0): ('boss', [('warden', 1)], 'boss', 0),
    }, doors=[((1, 3), 'n', 'open'), ((1, 2), 'w', 'crack'), ((1, 2), 'e', 'open'), ((1, 2), 'n', 'lock'),
              ((2, 2), 'n', 'open'), ((2, 1), 'n', 'shut'), ((1, 1), 'n', 'lock'), ((1, 0), 's', 'shut')]),
    dict(name='TIDE SHRINE', size=(3, 4), start=(1, 3), boss='clawmaw', item='lantern', rooms={
        (1, 3): ('entry', [], 'none', 0),
        (1, 2): ('pools', [('plant', 2), ('slimeb', 2)], 'none', 0),
        (0, 2): ('moat', [('wisp', 2)], 'key_clear', 0),
        (0, 1): ('pits', [('bat', 3)], 'none', 0),
        (0, 0): ('treasure', [('slimeb', 4)], 'item_clear', 'lantern'),
        (2, 2): ('quad', [('plant', 3)], 'key_clear', 0),
        (2, 1): ('ring', [('wisp', 3)], 'none', 0),
        (1, 1): ('cross', [('skel', 3)], 'none', 0),
        (1, 0): ('boss', [('clawmaw', 1)], 'boss', 0),
    }, doors=[((1, 3), 'n', 'open'), ((1, 2), 'w', 'open'), ((1, 2), 'e', 'lock'), ((0, 2), 'n', 'open'),
              ((0, 1), 'n', 'crack'), ((2, 2), 'n', 'open'), ((2, 1), 'w', 'lock'), ((1, 1), 'n', 'shut'),
              ((0, 0), 's', 'shut')]),
    dict(name='ASH BARROW', size=(3, 4), start=(1, 3), boss='barrow', item='silver', rooms={
        (1, 3): ('entry', [], 'none', 0),
        (1, 2): ('rows', [('ghost', 2)], 'none', 0),
        (0, 2): ('torches', [], 'torches', 0),
        (0, 1): ('maze', [('skel', 3)], 'key_clear', 0),
        (0, 0): ('treasure', [('wisp', 2)], 'item_clear', 'silver'),
        (2, 2): ('pits', [('bat', 3), ('skel', 1)], 'key_clear', 0),
        (1, 1): ('quad', [('wisp', 3)], 'none', 0),
        (1, 0): ('boss', [('barrow', 1)], 'boss', 0),
    }, doors=[((1, 3), 'n', 'open'), ((1, 2), 'w', 'open'), ((1, 2), 'e', 'open'), ((1, 2), 'n', 'lock'),
              ((0, 2), 'n', 'shut'), ((0, 1), 'n', 'open'), ((1, 1), 'n', 'lock'),
              ((1, 0), 's', 'shut')]),
    dict(name='VORRAK SPIRE', size=(3, 5), start=(1, 4), boss='vorrak', item=None, rooms={
        (1, 4): ('entry', [], 'none', 0),
        (1, 3): ('maze', [('skel', 2), ('gob', 2)], 'none', 0),
        (0, 3): ('moat', [('wisp', 3)], 'key_clear', 0),
        (2, 3): ('torches', [], 'torches', 0),
        (2, 2): ('ring', [('ghost', 3)], 'key_clear', 0),
        (1, 2): ('pits', [('bat', 4), ('skel', 1)], 'none', 0),
        (1, 1): ('cross', [('ghost', 2), ('wisp', 2)], 'none', 0),
        (1, 0): ('boss', [('vorrak', 1)], 'boss', 0),
    }, doors=[((1, 4), 'n', 'open'), ((1, 3), 'w', 'open'), ((1, 3), 'e', 'open'), ((1, 3), 'n', 'lock'),
              ((2, 3), 'n', 'shut'), ((1, 2), 'n', 'lock'), ((1, 1), 'n', 'shut'),
              ((1, 0), 's', 'shut')]),
]

OPP = {'n': 's', 's': 'n', 'w': 'e', 'e': 'w'}
STEP = {'n': (0, -1), 's': (0, 1), 'w': (-1, 0), 'e': (1, 0)}


def door_tiles(side, kind):
    """Tile names and positions (within the room) for a door."""
    k = {'open': 'open', 'lock': 'lock', 'shut': 'sopen', 'crack': 'crack', 'exit': 'exit'}[kind]
    if side == 'n':
        return [((9, 0), f'n_{k}_l'), ((10, 0), f'n_{k}_r')]
    if side == 's':
        if k == 'exit':
            return [((9, 10), 'exit_l'), ((10, 10), 'exit_r')]
        return [((9, 10), f's_{k}_l'), ((10, 10), f's_{k}_r')]
    if side == 'w':
        return [((0, 5), f'w_{k}')]
    return [((19, 5), f'e_{k}')]


def build_dungeon(d):
    gw, gh = d['size']
    W = gw * SW
    data = bytearray([DG['wall_n']] * (W * gh * SH))
    rooms = {}
    # walls and floors
    for (rx, ry), (tpl, enemies, special, param) in d['rooms'].items():
        room = [[None] * SW for _ in range(SH)]
        for y in range(SH):
            for x in range(SW):
                if y == 0 and x == 0:
                    n = 'corner_nw'
                elif y == 0 and x == SW - 1:
                    n = 'corner_ne'
                elif y == SH - 1 and x == 0:
                    n = 'corner_sw'
                elif y == SH - 1 and x == SW - 1:
                    n = 'corner_se'
                elif y == 0:
                    n = 'wall_n'
                elif y == SH - 1:
                    n = 'wall_s'
                elif x == 0:
                    n = 'wall_w'
                elif x == SW - 1:
                    n = 'wall_e'
                else:
                    n = TCHARS[TEMPLATES[tpl][y - 1][x - 1]]
                room[y][x] = n
        rooms[rx, ry] = room
    doors = list(d['doors']) + [(d['start'], 's', 'exit')]
    connected = {}
    for (rx, ry), side, kind in doors:
        assert (rx, ry) in rooms, (d['name'], rx, ry)
        for (x, y), n in door_tiles(side, kind):
            rooms[rx, ry][y][x] = n
        connected.setdefault((rx, ry), []).append(side)
        if kind == 'exit':
            continue
        dx, dy = STEP[side]
        other = (rx + dx, ry + dy)
        assert other in rooms, (d['name'], other)
        for (x, y), n in door_tiles(OPP[side], kind):
            rooms[other][y][x] = n
        connected.setdefault(other, []).append(OPP[side])
    for (rx, ry), room in rooms.items():
        for y in range(SH):
            for x in range(SW):
                data[(ry * SH + y) * W + rx * SW + x] = DG[room[y][x]]
    check_dungeon(d, rooms)
    return data, rooms


def check_dungeon(d, rooms):
    """Every room must be reachable through its doors, and each room's doors
    reachable from each other across its floor."""
    locks = sum(1 for _, _, k in d['doors'] if k == 'lock')
    keys = sum(1 for r in d['rooms'].values() if r[2] == 'key_clear')
    assert keys >= locks, f"{d['name']}: {locks} locks but {keys} keys"
    from art import DG_TILES
    solid = {name for name, a in DG_TILES if a & 1}
    for pos, room in rooms.items():
        doors = []
        for y in range(SH):
            for x in range(SW):
                n = room[y][x]
                if ('_' in n and n.split('_')[0] in 'nswe' and n.split('_')[1] in
                        ('open', 'lock', 'sopen', 'crack')) or n.startswith('exit'):
                    ix, iy = min(max(x, 1), SW - 2), min(max(y, 1), SH - 2)
                    doors.append((ix, iy))
        if not doors:
            continue
        seen = {doors[0]}
        todo = [doors[0]]
        while todo:
            x, y = todo.pop()
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                xx, yy = x + dx, y + dy
                if 1 <= xx < SW - 1 and 1 <= yy < SH - 1 and (xx, yy) not in seen and \
                        room[yy][xx] not in solid:
                    seen.add((xx, yy))
                    todo.append((xx, yy))
        for p in doors:
            assert p in seen, f"{d['name']} room {pos}: door at {p} cut off"


# --------------------------------------------------------------- caves
CAVES = ['hermit', 'shop', 'heart1', 'heart2', 'heart3']


def build_cave():
    room = [['cfloor'] * SW for _ in range(SH)]
    for y in range(SH):
        for x in range(SW):
            if x == 0 or x == SW - 1 or y == 0 or y == SH - 1:
                room[y][x] = 'cwall'
    room[SH - 1][9] = room[SH - 1][10] = 'cfloor'
    data = bytearray(SW * SH)
    for y in range(SH):
        for x in range(SW):
            data[y * SW + x] = OW[room[y][x]]
    return data
