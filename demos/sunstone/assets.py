#!/usr/bin/env python3
"""Generate Sunstone's art, palette, world and tables.

    python3 demos/sunstone/assets.py OUT_DIR

Outputs:
  art.bin     streamed from disk to VRAM offset ART_BASE
  world.bin   streamed to DRAM 0x120000: every area's tile map, one byte a tile
  consts.inc  FuryASM constants (include first)
  tables.inc  palette, areas, rooms, entrances, secrets, entity types, text, music
  save.bin    an empty SAVE.DAT
"""
import sys
from pathlib import Path

import art
import music
import world
from art import OW, DG, OW_TILES, DG_TILES

out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)

# --------------------------------------------------------------- VRAM layout
ART_BASE = 0x20000
OW_TILESET = 0x20000
DG_TILESET = [0x24000 + 0x4000 * d for d in range(5)]
SPR_BASE = 0x40000             # 16x16 frames, 256 bytes each
BOSS_BASE = 0x50000            # 32x32 frames, 1024 bytes each
UI_BASE = 0x58000              # 8x8 interface tiles, 64 bytes each
ART_END = 0x68000

# --------------------------------------------------------------- palette
palette = [0] * 256
index_of = {}
fixed = [(0, 0, 0), (0, 0, 0)]     # 0 transparent, 1 opaque black


def rgb565(rgb):
    r, g, b = rgb
    return (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)


def color(rgb):
    if rgb is None:
        return 0
    rgb = tuple(int(v) for v in rgb)
    i = index_of.get(rgb)
    if i is None:
        i = len(index_of) + 2
        if i > 255:
            raise SystemExit('palette full')
        index_of[rgb] = i
        palette[i] = rgb565(rgb)
    return i


palette[1] = 0
UI_COLORS = dict(white=(248, 248, 248), gray=(150, 150, 160), red=(232, 52, 60), yellow=(252, 216, 60),
                 blue=(80, 160, 250), green=(120, 220, 100), dim=(70, 70, 84), gold=(240, 196, 60),
                 brown=(150, 98, 54))


def pixels(cv):
    return bytes(color(v) for v in cv.p)


blob = bytearray(ART_END - ART_BASE)


def put(addr, data):
    off = addr - ART_BASE
    assert 0 <= off and off + len(data) <= len(blob), hex(addr)
    blob[off:off + len(data)] = data


# --------------------------------------------------------------- map tiles
ow_tiles = art.overworld_tiles()
put(OW_TILESET, b''.join(pixels(t) for t in ow_tiles))
assert len(ow_tiles) * 256 <= 0x4000
for d, sc in enumerate(art.DUNGEON_SCHEMES):
    tl = art.dungeon_tiles(sc)
    assert len(tl) * 256 <= 0x4000
    put(DG_TILESET[d], b''.join(pixels(t) for t in tl))

# --------------------------------------------------------------- sprites
frames = {}            # name -> index
spr = bytearray()


def add_frame(name, cv):
    assert cv.w == 16 and cv.h == 16, name
    frames[name] = len(frames)
    spr.extend(pixels(cv))


def recolor(cv, mapping):
    c = art.Canvas(cv.w, cv.h)
    c.p = [mapping.get(v, v) for v in cv.p]
    return c


for k, rows in art.WREN.items():
    add_frame('wren_' + k, art.grid(rows, art.HERO))
for k, rows in art.SWORD.items():
    v = art.grid(rows, art.HERO)
    add_frame(k, v)
    add_frame(k.replace('_v', '_h'), art.rotate_right(v))
silver = art.grid(art.ITEMS['silver'], art.ITEM)
add_frame('silver_v', silver)
add_frame('silver_h', art.rotate_right(silver))
for k, rows in art.MONSTERS.items():
    add_frame(k, art.grid(rows, art.MON))
M = art.MON
blue = {M['g']: M['a'], M['G']: M['A'], M['l']: M['q']}
add_frame('slimeb0', recolor(art.grid(art.MONSTERS['slime0'], art.MON), blue))
add_frame('slimeb1', recolor(art.grid(art.MONSTERS['slime1'], art.MON), blue))
for k, rows in art.EFFECTS.items():
    cv = art.grid(rows, art.FX)
    add_frame(k, cv)
    if k in ('arrow_v', 'spear_v'):
        add_frame(k.replace('_v', '_h'), art.rotate_right(cv))
for k, rows in art.ITEMS.items():
    add_frame(k, art.grid(rows, art.ITEM))
assert len(frames) <= 256
put(SPR_BASE, bytes(spr))

boss_frames = {}
bspr = bytearray()
for name, fn in art.BOSSES.items():
    for f in (0, 1):
        boss_frames[f'{name}{f}'] = len(boss_frames)
        bspr.extend(pixels(fn(f)))
put(BOSS_BASE, bytes(bspr))

# --------------------------------------------------------------- interface tiles (8x8)
ui = []          # list of 64-byte tiles; index = tile number


def ui_tile(index, cv):
    while len(ui) <= index:
        ui.append(bytes(64))
    ui[index] = pixels(cv)


BLACK = (0, 0, 0)


def glyph_tile(ch, fg, bg=BLACK):
    cv = art.Canvas(8, 8, bg)
    rows = bytes.fromhex(art.GLYPHS.get(ch, '00' * 7))
    for gy, row in enumerate(rows):
        for gx in range(5):
            if row >> (4 - gx) & 1:
                cv.put(1 + gx, gy, fg)
    return cv


ui_tile(0, art.Canvas(8, 8))                       # transparent
blk = art.Canvas(8, 8, BLACK)
ui.append(None)
ui_tile(1, blk)
for code in range(32, 128):
    ch = chr(code)
    ui_tile(code, glyph_tile(ch, UI_COLORS['white']))
# yellow digits and letters for highlights: 160 + (code - 32) for 32..95
HILITE = 160
for code in range(32, 96):
    ui_tile(HILITE + code - 32, glyph_tile(chr(code), UI_COLORS['yellow']))
T = dict(heart=128, half=129, empty=130, gem=131, key=132, bomb=133, shard0=134, shard1=135,
         box_tl=136, box_t=137, box_tr=138, box_l=139, box_r=140, box_bl=141, box_b=142, box_br=143,
         room0=144, room1=145, room_here=146, room_none=147, cursor_l=148, cursor_r=149, potion=150,
         sun=151)
c = UI_COLORS


def heart8(full, half=False):
    cv = art.Canvas(8, 8, BLACK)
    rows = ["........", ".rr.rr..", "rrrrrrr.", "rrrrrrr.", ".rrrrr..", "..rrr...", "...r....", "........"]
    for y, row in enumerate(rows):
        for x, ch in enumerate(row):
            if ch == 'r':
                on = full or (half and x < 4)
                cv.put(x, y, c['red'] if on else c['dim'])
    return cv


ui_tile(T['heart'], heart8(True))
ui_tile(T['half'], heart8(False, True))
ui_tile(T['empty'], heart8(False))


def icon8(rows, legend):
    cv = art.Canvas(8, 8, BLACK)
    for y, row in enumerate(rows):
        for x, ch in enumerate(row):
            if ch != '.':
                cv.put(x, y, legend[ch])
    return cv


ui_tile(T['gem'], icon8(["...b....", "..bbb...", ".bbwbb..", ".bbbbb..", ".bbbbb..", "..bbb...",
                         "...b....", "........"], dict(b=c['blue'], w=c['white'])))
ui_tile(T['key'], icon8(["..yyy...", ".y...y..", "..yyy...", "...y....", "...yy...", "...y....",
                         "...yy...", "........"], dict(y=c['yellow'])))
ui_tile(T['bomb'], icon8(["......y.", ".....y..", "..ggg...", ".gwggg..", ".ggggg..", ".ggggg..",
                          "..ggg...", "........"], dict(g=c['gray'], w=c['white'], y=c['yellow'])))
for k, on in (('shard0', False), ('shard1', True)):
    ui_tile(T[k], icon8(["...y....", "...y....", "..yyy...", "..yyy...", ".yyyyy..", "..yyy...",
                         "...y....", "........"], dict(y=c['gold'] if on else c['dim'])))
ui_tile(T['sun'], icon8(["y..y..y.", ".y.y.y..", "..yyy...", "yyyyyyy.", "..yyy...", ".y.y.y..",
                         "y..y..y.", "........"], dict(y=c['gold'])))
ui_tile(T['potion'], icon8(["...ww...", "...ww...", "..wggw..", ".wggggw.", ".wggggw.", ".wggggw.",
                            "..wwww..", "........"], dict(w=c['white'], g=c['green'])))
G = c['gold']
for name, rows in dict(
        box_tl=["........", "........", "........", "...ggggg", "...g....", "...g....", "...g....", "...g...."],
        box_t=["........", "........", "........", "gggggggg", "........", "........", "........", "........"],
        box_tr=["........", "........", "........", "ggggg...", "....g...", "....g...", "....g...", "....g..."],
        box_l=["...g...."] * 8, box_r=["....g..."] * 8,
        box_bl=["...g....", "...g....", "...g....", "...ggggg", "........", "........", "........", "........"],
        box_b=["........", "........", "........", "gggggggg", "........", "........", "........", "........"],
        box_br=["....g...", "....g...", "....g...", "ggggg...", "........", "........", "........", "........"],
        cursor_l=["gg......", "g.......", "g.......", "g.......", "g.......", "g.......", "g.......", "gg......"],
        cursor_r=["......gg", ".......g", ".......g", ".......g", ".......g", ".......g", ".......g", "......gg"],
).items():
    ui_tile(T[name], icon8(rows, dict(g=G)))
for k, col in (('room0', c['dim']), ('room1', c['blue']), ('room_here', c['yellow'])):
    cv = art.Canvas(8, 8, BLACK)
    cv.rect(1, 1, 7, 7, col)
    ui_tile(T[k], cv)
ui_tile(T['room_none'], blk)

# item icons: each 16x16 sprite becomes 2x2 interface tiles
ICONS = ['wood', 'steel_v', 'silver', 'bombs', 'bow', 'lantern', 'potion', 'shard', 'container', 'key']
ICON_BASE = 256
icon_index = {}
sprite_canvas = {}
for k, rows in art.ITEMS.items():
    sprite_canvas[k] = art.grid(rows, art.ITEM)
sprite_canvas['steel_v'] = art.grid(art.SWORD['steel_v'], art.HERO)
for n, name in enumerate(ICONS):
    cv = sprite_canvas[name]
    base = ICON_BASE + n * 4
    icon_index[name] = base
    for q, (qx, qy) in enumerate(((0, 0), (8, 0), (0, 8), (8, 8))):
        t = art.Canvas(8, 8, BLACK)
        t.blit(cv.crop(qx, qy, 8, 8), 0, 0)
        ui_tile(base + q, t)

# title logo: big letters drawn and cut into 8x8 tiles
TITLE_BASE = ICON_BASE + len(ICONS) * 4


def title_logo():
    text = 'SUNSTONE'
    sc = 4
    w = len(text) * 6 * sc + 8
    cv = art.Canvas(w, 7 * sc + 8, BLACK)
    for i, ch in enumerate(text):
        rows = bytes.fromhex(art.GLYPHS[ch])
        for gy, row in enumerate(rows):
            for gx in range(5):
                if row >> (4 - gx) & 1:
                    x, y = 4 + (i * 6 + gx) * sc, 4 + gy * sc
                    cv.rect(x + 2, y + 2, x + sc + 2, y + sc + 2, (120, 40, 20))
        for gy, row in enumerate(rows):
            for gx in range(5):
                if row >> (4 - gx) & 1:
                    x, y = 4 + (i * 6 + gx) * sc, 4 + gy * sc
                    k = gy / 6
                    col = (252, int(230 - 110 * k), int(90 - 60 * k))
                    cv.rect(x, y, x + sc, y + sc, col)
    return cv


logo = title_logo()
lw, lh = (logo.w + 7) // 8, (logo.h + 7) // 8
title_tiles = []
seen = {}
for ty in range(lh):
    row = []
    for tx in range(lw):
        t = art.Canvas(8, 8, BLACK)
        t.blit(logo.crop(tx * 8, ty * 8, 8, 8), 0, 0)
        key = pixels(t)
        if key not in seen:
            seen[key] = TITLE_BASE + len(seen)
            ui_tile(seen[key], t)
        row.append(seen[key])
    title_tiles.append(row)
# a sun emblem under the title
sun = art.Canvas(32, 32, BLACK)
sun.ellipse(16, 16, 9, 9, (250, 200, 60))
sun.ellipse(16, 16, 6, 6, (255, 240, 150))
for k in range(8):
    import math
    a = k * math.pi / 4
    sun.line(16 + 11 * math.cos(a), 16 + 11 * math.sin(a), 16 + 15 * math.cos(a), 16 + 15 * math.sin(a),
             (250, 160, 40))
sun_tiles = []
for ty in range(4):
    row = []
    for tx in range(4):
        t = sun.crop(tx * 8, ty * 8, 8, 8)
        key = pixels(t)
        if key not in seen:
            seen[key] = TITLE_BASE + len(seen)
            ui_tile(seen[key], t)
        row.append(seen[key])
    sun_tiles.append(row)
for i, tl in enumerate(ui):
    if tl is None:
        ui[i] = bytes(64)
put(UI_BASE, b''.join(ui))
assert UI_BASE + len(ui) * 64 <= ART_END

# --------------------------------------------------------------- the world
entrances, secrets = [], []
ow_data, screens = world.build_overworld(entrances, secrets)
areas = []          # dicts
world_bin = bytearray()


def add_area(**kw):
    kw['offset'] = len(world_bin)
    world_bin.extend(kw.pop('data'))
    areas.append(kw)
    return len(areas) - 1


add_area(data=ow_data, w=160, h=66, sw=8, sh=6, tileset=OW_TILESET, kind=0, music=1, name=0,
         num=0, start=world.START[0])
dungeon_rooms = []
for d, dd in enumerate(world.DUNGEONS):
    data, rooms = world.build_dungeon(dd)
    gw, gh = dd['size']
    add_area(data=data, w=gw * 20, h=gh * 11, sw=gw, sh=gh, tileset=DG_TILESET[d], kind=1,
             music=5 if d == 4 else 2, name=6 + d, num=d + 1, start=dd['start'])
    dungeon_rooms.append(dd)
cave = world.build_cave()
for i, name in enumerate(world.CAVES):
    add_area(data=cave, w=20, h=11, sw=1, sh=1, tileset=OW_TILESET, kind=2, music=3, name=11,
             num=i, start=(0, 0))
assert len(world_bin) <= 0xE000, len(world_bin)
(out / 'world.bin').write_bytes(bytes(world_bin) + bytes(-len(world_bin) % 512))

# Per-screen info: 4 words per screen. Overworld: 48, dungeons: their grid, caves: 1.
ETYPE = dict(world.E)
SPECIAL = world.SP
scrinfo = []
scr_base = []
for a, ar in enumerate(areas):
    scr_base.append(len(scrinfo) // 4)
    for sy in range(ar['sh']):
        for sx in range(ar['sw']):
            ea = na = eb = nb = sp = par = 0
            exists = 1
            name = ar['name']
            if ar['kind'] == 0:
                reg = world.REGION[sy][sx]
                name = world.NAME_OF[reg]
                en = world.STYLE[reg]['enemies']
                if (sx, sy) in ((3, 5), (3, 0), (4, 0), (7, 2)):
                    en = []
                if en:
                    ea, na = ETYPE[en[0][0]], en[0][1]
                    if len(en) > 1:
                        eb, nb = ETYPE[en[1][0]], en[1][1]
                    # quieter screens near the start
                    if (sx, sy) in ((2, 5), (4, 5), (3, 4)):
                        na, nb = min(na, 2), 0
            elif ar['kind'] == 1:
                dd = dungeon_rooms[ar['num'] - 1]
                room = dd['rooms'].get((sx, sy))
                if room is None:
                    exists = 0
                else:
                    tpl, en, spn, param = room
                    if en:
                        ea, na = ETYPE[en[0][0]], en[0][1]
                        if len(en) > 1:
                            eb, nb = ETYPE[en[1][0]], en[1][1]
                    sp = SPECIAL[spn]
                    par = world.ITEM.get(param, 0) if isinstance(param, str) else param
            else:
                cv = world.CAVES[ar['num']]
                sp = {'hermit': SPECIAL['hermit'], 'shop': SPECIAL['shop']}.get(cv, SPECIAL['gift'])
                par = ar['num']
            scrinfo += [ea | na << 8, eb | nb << 8, sp | par << 8, name | exists << 8]

# Entrances: (area, screen index, tile x, tile y) -> target area. Exits return.
target = {'hermit': 6, 'shop': 7, 'heart1': 8, 'heart2': 9, 'heart3': 10,
          'dungeon1': 1, 'dungeon2': 2, 'dungeon3': 3, 'dungeon4': 4, 'dungeon5': 5}
ent_words = []
for area, (sx, sy), tx, ty, what in entrances:
    ent_words += [area, sy * 8 + sx, tx, ty, target[what], 0]
ent_words += [0xFFFF] * 6

# Secrets: (area, offset in area map) -> new tile, plus extra changes.
sec_words = []
for s in secrets:
    (sx, sy) = s['screen']
    off = (sy * 11 + s['y']) * 160 + sx * 20 + s['x']
    sec_words += [s['area'], off, OW[s['become']], len(s['extra'])]
    for (ex, ey), x, y, tname in [(e[0], e[1], e[2], e[3]) for e in s['extra']]:
        sec_words += [(ey * 11 + y) * 160 + ex * 20 + x, OW[tname]]
sec_words += [0xFFFF, 0, 0, 0]

ground_of = []
for sy in range(6):
    for sx in range(8):
        ground_of.append(OW[world.STYLE[world.REGION[sy][sx]]['ground']])

# --------------------------------------------------------------- constants
equ = dict(ART_BASE=ART_BASE, ART_SECTORS=len(blob) // 512, WORLD_SECTORS=(len(world_bin) + 511) // 512,
           WORLD_BYTES=len(world_bin), OW_TILESET=OW_TILESET, SPR_HI=SPR_BASE >> 16, BOSS_HI=BOSS_BASE >> 16,
           UI_LO=UI_BASE & 0xFFFF, UI_HI=UI_BASE >> 16, NAREA=len(areas), HILITE=HILITE,
           ICON_BASE=ICON_BASE)
for k, v in T.items():
    equ['T_' + k.upper()] = v
for k, v in icon_index.items():
    equ['IC_' + k.upper()] = v
for k, v in frames.items():
    equ['FR_' + k.upper()] = v
for k, v in boss_frames.items():
    equ['BF_' + k.upper()] = v
for name, i in OW.items():
    equ['OW_' + name.upper()] = i
for name, i in DG.items():
    equ['DG_' + name.upper()] = i
for name, i in world.E.items():
    equ['ET_' + name.upper()] = i
for name, i in world.SP.items():
    equ['SP_' + name.upper()] = i
for name, i in world.ITEM.items():
    equ['IT_' + name.upper()] = i
equ['START_SCREEN'] = world.START[0][1] * 8 + world.START[0][0]
equ['START_TX'], equ['START_TY'] = world.START[1], world.START[2]

lines = ['; Generated by demos/sunstone/assets.py. Do not edit.']
lines += [f'.equ {k},{v}' for k, v in equ.items()]
(out / 'consts.inc').write_text('\n'.join(lines) + '\n')

# --------------------------------------------------------------- tables
lines = ['; Generated by demos/sunstone/assets.py. Do not edit.', '.section PRAM']


def words(label, data):
    lines.append(f'{label}:')
    for i in range(0, len(data), 16):
        lines.append('.word ' + ','.join(str(w & 0xFFFF) if isinstance(w, int) else w for w in data[i:i + 16]))


def bytes_(label, data):
    lines.append(f'{label}:')
    for i in range(0, len(data), 32):
        lines.append('.byte ' + ','.join(str(b & 255) for b in data[i:i + 32]))
    if len(data) % 2:
        lines.append('.byte 0')


words('PALETTE', palette)
music.emit(lines, words)

lines.append('.section DRAM')
area_words = []
for a, ar in enumerate(areas):
    area_words += [ar['offset'], ar['w'], ar['h'], ar['sw'], ar['sh'], ar['tileset'] & 0xFFFF,
                   ar['tileset'] >> 16, ar['kind'], ar['music'], ar['name'], ar['start'][0], ar['start'][1],
                   ar['num'], scr_base[a], 0, 0]
words('AREAS', area_words)
words('SCRINFO', scrinfo)
words('ENTRANCES', ent_words)
words('SECRETS', sec_words)
bytes_('ATTR_OW', [a for _, a in OW_TILES] + [1] * (64 - len(OW_TILES)))
bytes_('ATTR_DG', [a for _, a in DG_TILES] + [1] * (64 - len(DG_TILES)))
bytes_('OVGROUND', ground_of)

# area names, 16 characters each, space padded
name_bytes = []
for n in world.NAMES:
    name_bytes += list(n.ljust(16).encode()[:16])
bytes_('NAMES', name_bytes)
equ_lines = []

# title screen map rows: logo tiles and the emblem
tl = []
for row in title_tiles:
    tl += row
words('TITLE_LOGO', tl)
lines.append(f'.equ TITLE_LW,{lw}')
lines.append(f'.equ TITLE_LH,{lh}')
st = []
for row in sun_tiles:
    st += row
words('TITLE_SUN', st)

(out / 'tables.inc').write_text('\n'.join(lines) + '\n')
(out / 'art.bin').write_bytes(bytes(blob))
(out / 'save.bin').write_bytes(bytes(57344))
print(f'art.bin {len(blob)} bytes; world.bin {len(world_bin)} bytes; palette {len(index_of) + 2} colors; '
      f'{len(frames)} sprite frames; {len(ui)} interface tiles; {len(areas)} areas')
