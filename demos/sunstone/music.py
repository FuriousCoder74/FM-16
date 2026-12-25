"""Sunstone's music: original tunes for two Clover voices, and short jingles.

A tune is written as notes with lengths in eighths, such as "D5:2 A4:1".
"R" is a rest. Each channel loops on its own; keep both the same length.
Frequencies are hertz times 16, as Clover expects.
"""
import re

NOTE = {'C': -9, 'D': -7, 'E': -5, 'F': -4, 'G': -2, 'A': 0, 'B': 2}


def freq(name):
    m = re.fullmatch(r'([A-G])([#b]?)(\d)', name)
    semis = NOTE[m[1]] + {'#': 1, 'b': -1, '': 0}[m[2]] + (int(m[3]) - 4) * 12
    return round(440 * 2 ** (semis / 12) * 16)


def parse(text, eighth):
    out = []
    for tok in text.split():
        name, length = tok.split(':')
        frames = int(float(length) * eighth)
        out += [0 if name == 'R' else freq(name), frames]
    return out


def length(seq):
    return sum(seq[1::2])


TUNES = {
    # Aldmere's overworld theme, D major
    'overworld': (8, """
        D5:2 A4:1 D5:1 F#5:2 E5:1 D5:1   E5:2 A4:2 A4:4
        B4:2 C#5:1 D5:1 E5:2 F#5:1 G5:1  F#5:6 R:2
        G5:2 F#5:1 E5:1 D5:2 B4:2        C#5:2 D5:1 E5:1 A4:4
        B4:1 C#5:1 D5:1 E5:1 F#5:2 E5:1 C#5:1  D5:6 R:2
        F#5:2 G5:1 A5:1 B5:2 A5:2        G5:2 F#5:1 E5:1 F#5:4
        E5:2 F#5:1 G5:1 A5:2 G5:1 F#5:1  E5:6 R:2
        D5:2 E5:1 F#5:1 G5:2 F#5:1 E5:1  D5:2 C#5:2 B4:4
        A4:1 B4:1 C#5:1 D5:1 E5:2 C#5:2  D5:6 R:2
    """, """
        D3:4 A2:4   A2:4 A2:4   G2:4 A2:4   D3:4 D3:4
        G2:4 G2:4   A2:4 A2:4   G2:4 A2:4   D3:4 D3:4
        D3:4 G2:4   D3:4 D3:4   A2:4 A2:4   A2:4 A2:4
        G2:4 G2:4   G2:4 E2:4   A2:4 A2:4   D3:4 D3:4
    """),
    # a creeping theme for the dungeons, A minor
    'dungeon': (9, """
        A4:1 C5:1 E5:1 A5:1 G#5:2 E5:2   F5:1 E5:1 D5:1 C5:1 B4:4
        A4:1 C5:1 E5:1 A5:1 B5:2 G#5:2   A5:4 R:4
        D5:1 F5:1 A5:1 D6:1 C6:2 A5:2    B5:1 A5:1 G#5:1 F5:1 E5:4
        F5:2 E5:2 D5:2 C5:2              B4:4 R:4
    """, """
        A2:4 A2:4   F2:4 E2:4   A2:4 E2:4   A2:4 A2:4
        D2:4 D2:4   E2:4 E2:4   F2:4 D2:4   E2:4 E2:4
    """),
    # a quiet hum inside the caves
    'cave': (12, """
        E4:4 G4:4 A4:4 B4:4   A4:4 G4:4 E4:8
    """, """
        E3:8 C3:8   D3:8 E3:8
    """),
    # boss fights: a driving figure in E minor
    'boss': (6, """
        E4:1 E4:1 G4:1 E4:1 A#4:1 A4:1 G4:1 E4:1   E4:1 E4:1 G4:1 E4:1 B4:1 A#4:1 A4:1 G4:1
        E4:1 E4:1 G4:1 E4:1 A#4:1 A4:1 G4:1 E4:1   F#4:1 G4:1 A4:1 B4:1 C5:1 B4:1 A4:1 F#4:1
    """, """
        E2:2 E2:2 E2:2 E2:2   E2:2 E2:2 E2:2 E2:2
        E2:2 E2:2 E2:2 E2:2   D2:2 D2:2 D2:2 D2:2
    """),
    # Vorrak's spire: the dungeon theme's darker cousin
    'spire': (8, """
        B4:1 D5:1 F5:1 B5:1 A5:2 F5:2   G5:1 F5:1 E5:1 D5:1 C#5:4
        B4:1 D5:1 F5:1 B5:1 C6:2 A5:2   B5:4 R:4
    """, """
        B2:4 B2:4   G2:4 F#2:4   B2:4 F#2:4   B2:4 B2:4
    """),
    # the title, broad and hopeful
    'title': (9, """
        A4:2 D5:3 E5:1 F#5:2   G5:4 F#5:2 E5:2   D5:2 E5:2 F#5:2 A5:2   B5:6 R:2
        A5:2 G5:2 F#5:2 E5:2   D5:2 B4:2 E5:4    D5:8
    """, """
        D3:4 D3:4   G2:4 A2:4   B2:4 F#2:4   G2:4 G2:4
        F#2:4 A2:4  B2:4 A2:4   D3:8
    """),
    # the ending
    'ending': (12, """
        A4:2 D5:3 E5:1 F#5:2   G5:4 F#5:2 E5:2   D5:2 E5:2 F#5:2 A5:2   B5:6 R:2
        A5:2 G5:2 F#5:2 E5:2   D5:2 B4:2 E5:4    D5:8
    """, """
        D3:4 D3:4   G2:4 A2:4   B2:4 F#2:4   G2:4 G2:4
        F#2:4 A2:4  B2:4 A2:4   D3:8
    """),
}
ORDER = ['silence', 'overworld', 'dungeon', 'cave', 'boss', 'spire', 'title', 'ending']

JINGLES = {
    'item': (6, "G4:1 A4:1 B4:1 C5:1 D5:1 E5:1 F#5:1 G5:3 D5:1 G5:4"),
    'secret': (5, "G5:1 F#5:1 D#5:1 A4:1 G#4:1 E5:1 G#5:1 C6:3"),
    'shard': (8, "D5:1 F#5:1 A5:1 D6:2 C#6:1 A5:1 B5:1 D6:5"),
    'death': (8, "E5:1 D#5:1 D5:1 C#5:1 C5:2 B4:2 A#4:4"),
    'fanfare': (8, "A4:2 D5:3 E5:1 F#5:2 G5:4 A5:8"),
}


def emit(lines, words):
    table = []
    for name in ORDER:
        if name == 'silence':
            lines.append('MUS_SILENCE:')
            lines.append('.word 0,0')
            table += ['MUS_SILENCE', 'MUS_SILENCE']
            continue
        eighth, a, b = TUNES[name]
        ca, cb = parse(a, eighth), parse(b, eighth)
        assert length(ca) == length(cb), (name, length(ca), length(cb))
        words(f'MUS_{name.upper()}_A', ca + [0, 0])
        words(f'MUS_{name.upper()}_B', cb + [0, 0])
        table += [f'MUS_{name.upper()}_A', f'MUS_{name.upper()}_B']
    words('MUSIC', table)
    for name, (eighth, a) in JINGLES.items():
        words(f'JG_{name.upper()}', parse(a, eighth) + [0, 0])
    for i, name in enumerate(ORDER):
        lines.append(f'.equ MU_{name.upper()},{i}')
