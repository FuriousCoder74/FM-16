"""Build the true-color sprite panel and its mouse targets together."""
from pathlib import Path
from math import sin, tau
import random
from struct import pack

HERE = Path(__file__).resolve().parent


def build(root, palette):
    # Reuse the ROM's 8 by 8 console glyphs without relying on firmware addresses.
    data = (HERE.parents[1] / 'firmware/assets.inc').read_text()
    font = data.split('\nfont:\n')[1].split('\nmachine_title:')[0]
    glyphs = b''.join(pack('<H', int(w)) for line in font.splitlines()
                      for w in line.removeprefix('.word ').split(','))
    stride = 64
    panel = [0x10e6] * (stride * 176)
    targets = []

    def rect(x, y, w, h, color):
        for j in range(y, y+h):
            panel[j*stride+x:j*stride+x+w] = [color]*w

    def label(x, y, text, color):
        for c in text:
            start = (ord(c)-32)*64
            for i, bit in enumerate(glyphs[start:start+64]):
                if bit:
                    panel[(y+i//8)*stride+x+i%8-1] = color
            x += 6

    rect(1, 1, 62, 14, 0x230e)
    label(4, 5, 'PRISM', 0x87fb)
    # Each entry is a keyboard command. Use the same bounds for drawing and hit testing.
    rows = [
        [('PEN', 'D'), ('ERASE', 'E')], [('FILL', 'F'), ('PICK', 'K')],
        [('COPY', 'X'), ('PASTE', 'V')], [('ZOOM', 'Z'), ('1X', '0')],
        [(s, s) for s in '123459'], [('INK', ' '), ('RGB', 'M'), ('SETS', 'A')],
        [('UNDO', 'U'), ('ALL', 'C')], [('NEW', 'N'), ('OPEN', 'O')],
        [('SAVE', 'S'), ('HELP', 'H')], [('SIDE', 'T'), ('HIDE', 'J')],
    ]
    for i, row in enumerate(rows):
        y = 16 + i*14 + (20 if i >= 6 else 0)
        edges = {2: (0,32,64), 3: (0,20,40,64), 6: (2,12,22,32,42,52,62)}[len(row)]
        hits = [0]*64
        for col, (text, key) in enumerate(row):
            x = edges[col]
            w = edges[col+1]-x
            rect(x+1, y, w-2, 13, 0x29eb if i < 6 else 0x21a9)
            rect(x+1, y, w-2, 1, 0x430f)
            label(x+(w-len(text)*6+1)//2, y+3, text,
                  0xff2c if i == 4 else 0x87fb if i in (5, 9) else 0xffff)
            hits[x:x+w] = [ord(key)]*w
        targets.extend(hits)
    (root/'tools.rgb').write_bytes(pack('<11264H', *panel))

    # The modal mixer uses its own indexed screen. Repeated scanlines
    # share storage so the entire application still fits in BOOT.EXE.
    stride = 320
    panel = [0]*(320*200)
    rect(0, 0, 320, 22, 2)
    label(14, 8, 'PRISM  /  EDIT INK', 3)
    label(258, 8, 'RGB565', 1)
    label(32, 35, 'INDEX', 3)
    label(121, 29, 'OLD', 1)
    label(211, 29, 'NEW', 1)
    rect(93, 39, 94, 14, 8)
    rect(190, 39, 98, 14, 9)
    start = 16
    for channel, (name, levels) in enumerate([('RED',32), ('GREEN',64), ('BLUE',32)]):
        y = 72+channel*32
        label(32, y-10, name, 4+channel)
        label(262, y-10, '/ '+str(levels-1), 7)
        for value in range(levels):
            step = 256//levels
            rect(32+value*step, y, step, 13, start+value)
        start += levels
    rect(32, 166, 120, 22, 2)
    rect(168, 166, 120, 22, 3)
    label(54, 174, 'CANCEL / ESC', 1)
    label(190, 174, 'APPLY / ENTER', 0)
    # Ten 8x8 digits, a blank row, a white slider tick and the row dictionary.
    mixer = bytearray(glyphs[16*64:26*64]) + bytes(320) + bytes([1])*8
    lines = {}
    offsets = []
    for y in range(200):
        row = bytes(panel[y*320:y*320+320])
        if row not in lines:
            lines[row] = len(mixer)
            mixer.extend(row)
        offsets.append(lines[row])
    (root/'mixer.bin').write_bytes(mixer)

    # In high resolution split each sprite into four magnified quadrants.
    def descriptors(scale, left):
        out = bytearray()
        for y, h in [(0, 64), (64, 64), (128, 32), (160, 16)]:
            for j in range(scale):
                for i in range(scale):
                    matrix = 0xff800 + 256 + 24*(2*((j*h)//16)+i)
                    flags = 0x6f19 | ((h.bit_length()-4) << 5)
                    if scale == 2:
                        flags |= 128
                    out.extend(pack('<HHHIHI', flags, (0 if left else 256*scale)+64*i,
                                    (12+y)*scale+h*j, 1024000+y*128, 0, matrix))
        return out.ljust(256, b'\0')

    sprites = b''.join(descriptors(scale, left) for scale in (1, 2) for left in (False, True))
    matrices = b''.join(pack('<6i', 32768, 0, (x<<16)-32768,
                             0, 32768, (y<<16)-32768)
                        for y in (0, 8, 16, 24, 32) for x in (0, 32))
    (root/'tools.spr').write_bytes(sprites + matrices)
    gray = [((i>>3)<<11) | ((i>>2)<<5) | (i>>3) for i in range(256)]
    cube = [round((i>>5)*31/7)*2048 + ((i>>2)&7)*9*32 + round((i&3)*31/3)
            for i in range(256)]
    (root/'sets.pal').write_bytes(palette + pack('<512H', *gray, *cube))
    # Canvas-anchored masks. Each 256-square texture wraps at both edges.
    rng = random.Random(16)
    grain, wood, weave = bytearray(), bytearray(), bytearray()
    for y in range(256):
        for x in range(256):
            grain.append(rng.randrange(8) < 3)
            wave = 3*sin(tau*x/128) + 2*sin(tau*(x+2*y)/64)
            wood.append((y + wave) % 8 < 3)
            weave.append((x if (x//8 + y//8) % 2 else y) % 4 < 2)
    (root/'brushes.bin').write_bytes(grain + wood + weave)
    (root/'paint.asm').write_text(
        f'.include "{(HERE / "main.asm").as_posix()}"\n'
        '.section PRAM\n'
        'hit_keys: .byte ' + ','.join(map(str, targets)) + '\n'
        'brushes:\n.incbin "brushes.bin"\n'
        '.section ARAM\n'
        'tool_art:\n.incbin "tools.rgb"\n'
        'tool_tables:\n.incbin "tools.spr"\n'
        'sets:\n.incbin "sets.pal"\n'
        'mix_rows: .word ' + ','.join(map(str, offsets)) + '\n'
        'mixer:\n.incbin "mixer.bin"\n')
