"""Sector anchors. Coordinates denote the top of each one-way deck."""

names = ["AIRLOCK", "FOUNDRY", "GRID CONTROL", "ARCHIVE", "TURBINES", "EXTRACTION"]
# Deck ends are exclusive. Last field is driven belt.
decks = [
    [
        (0, 144, 144, 0),
        (144, 272, 112, 0),
        (304, 416, 144, 0),
        (448, 544, 104, 0),
        (544, 640, 144, 0),
    ],
    [
        (0, 112, 144, 0),
        (112, 240, 104, 1),
        (304, 432, 128, 0),
        (464, 544, 88, 0),
        (544, 640, 144, 0),
    ],
    [
        (0, 112, 144, 0),
        (176, 304, 144, 1),
        (336, 464, 104, 0),
        (192, 304, 64, 0),
        (496, 640, 144, 0),
    ],
    [
        (0, 128, 144, 0),
        (160, 288, 112, 0),
        (320, 432, 144, 0),
        (384, 512, 64, 0),
        (544, 640, 144, 0),
    ],
    [
        (0, 128, 144, 1),
        (160, 272, 96, 0),
        (336, 432, 136, 1),
        (464, 560, 96, 0),
        (560, 640, 144, 0),
    ],
    [
        (0, 144, 144, 0),
        (192, 304, 104, 1),
        (352, 448, 144, 0),
        (464, 544, 104, 0),
        (544, 640, 144, 0),
    ],
]
# Actors: sentry, watcher, turret. Deck index sets patrol limits.
guards = [
    [(1, 1), (1, 3)],
    [(1, 1), (2, 2), (3, 3), (1, 2)],
    [(1, 1), (3, 2), (2, 3)],
    [(1, 1), (2, 2), (3, 3), (1, 4)],
    [(1, 1), (2, 2), (3, 3), (2, 4)],
    [(1, 1), (2, 2), (1, 3), (3, 4)],
]
# Ladder, lift, arc deck, fan, console.
props = [
    (204, 284, 3, 360, 0),
    (160, 270, 2, 392, 0),
    (400, 144, 1, 96, 224),
    (408, 526, 2, 360, 424),
    (226, 304, 3, 124, 0),
    (240, 328, 2, 408, 592),
]


# Ladder in archive links catch floor to upper deck. Others are shortcuts.
def layout(seed, level=0):
    # Fixed demo seed 0. Each step selects an alternate room overlay.
    state = 0x1621F00D ^ seed ^ (level << 10)
    for _ in decks:
        state ^= (state << 13) & 0xFFFFFFFF
        state ^= state >> 17
        state ^= (state << 5) & 0xFFFFFFFF
        yield 2 - ((state >> 18) & 1) if seed else 0


def anchors(room, variant):
    ladder, lift, arc, fan, console = props[room]
    top = min(y for l, r, y, b in decks[room] if l <= ladder < r)
    l, r, y, _ = decks[room][arc]
    items = [
        ladder,
        top,
        lift,
        l + 24 + 16 * variant,
        y,
        fan,
        console,
        144 if room == 5 else 80 if room in (6, 12, 14) else 64,
    ]
    for kind, p in guards[room]:
        a, b, h, _ = decks[room][p]
        x = (a + b) // 2 + (0, -12, 12)[variant]
        items.extend([kind, x, h, a + 12, b - 12])
    return items + [0] * (28 - len(items))


# A route is indexed by room, not template, so two copies of a hall never
# share kills, switches or salvage. Only optional corridors can be bypassed.
sectors = ["BLACKOUT", "GLASSHOUSE", "IRONWORKS", "UPLINK", "MELTDOWN"]
routes = [
    [0, 1, 2, 3, 4, 5],
    [7, 6, 8, 2, 11, 12, 4, 5],
    [1, 10, 13, 6, 9, 3, 14, 8, 5],
    [8, 2, 7, 6, 13, 10, 11, 14, 8, 5],
    [7, 6, 13, 10, 2, 9, 11, 12, 8, 4, 5],
]
nodes = {2, 6, 10}
archives = {3, 11}
# LNK offers a shortcut past one dangerous room at the price of its salvage.
links = {12, 14}
shutters = [288, 324, 152, 316, 306, 454, 328, 308, 232, 280, 310, 396, 346, 290, 260]
names += [
    "COOLANT",
    "INTAKE",
    "WEIR",
    "WARDEN",
    "BREAKER",
    "VAULT",
    "BYPASS",
    "PRESS",
    "TRANSIT",
]
decks += [
    [
        (0, 112, 144, 0),
        (144, 240, 112, 0),
        (272, 400, 144, 1),
        (400, 528, 80, 0),
        (528, 640, 144, 0),
    ],
    [
        (0, 128, 144, 0),
        (128, 256, 96, 0),
        (288, 400, 128, 1),
        (432, 528, 88, 0),
        (544, 640, 144, 0),
    ],
    [
        (0, 96, 144, 0),
        (128, 224, 104, 1),
        (272, 368, 72, 0),
        (384, 512, 120, 1),
        (544, 640, 144, 0),
    ],
    [
        (0, 128, 144, 0),
        (144, 256, 104, 0),
        (256, 384, 144, 0),
        (384, 512, 144, 0),
        (512, 640, 144, 0),
    ],
    [
        (0, 144, 144, 0),
        (144, 272, 112, 0),
        (304, 432, 144, 1),
        (192, 304, 64, 0),
        (496, 640, 144, 0),
    ],
    [
        (0, 112, 144, 0),
        (144, 272, 120, 1),
        (288, 400, 144, 0),
        (240, 368, 64, 0),
        (448, 640, 144, 0),
    ],
    [
        (0, 128, 144, 0),
        (160, 304, 80, 0),
        (320, 416, 128, 0),
        (448, 528, 96, 1),
        (544, 640, 144, 0),
    ],
    [
        (0, 112, 144, 1),
        (144, 256, 104, 0),
        (304, 448, 144, 1),
        (416, 544, 96, 0),
        (544, 640, 144, 0),
    ],
    [
        (0, 112, 144, 0),
        (144, 240, 104, 1),
        (288, 416, 80, 0),
        (400, 512, 128, 0),
        (528, 640, 144, 0),
    ],
]
guards += [
    [(1, 1), (2, 2), (3, 3), (1, 2)],
    [(1, 1), (2, 2), (1, 3)],
    [(1, 1), (2, 2), (3, 3), (1, 3)],
    [(1, 1), (2, 2), (4, 3)],
    [(1, 1), (3, 2), (2, 3), (1, 4)],
    [(1, 1), (2, 2), (3, 3), (1, 4)],
    [(1, 1), (2, 2), (1, 3), (3, 4)],
    [(2, 1), (1, 1), (1, 2), (3, 3)],
    [(1, 1), (2, 2), (3, 3), (1, 4)],
]
props += [
    (448, 256, 1, 368, 464),
    (192, 416, 2, 328, 0),
    (320, 248, 3, 104, 0),
    (192, 120, 2, 544, 0),
    (224, 456, 2, 392, 240),
    (304, 416, 1, 472, 320),
    (208, 144, 3, 408, 224),
    (464, 280, 2, 184, 0),
    (336, 264, 3, 144, 352),
]


def action(t):
    if t in nodes:
        return 1
    if t in archives:
        return 2
    if t == 5:
        return 3
    if t == 9:
        return 4
    if t in links:
        return 5
    return 0


def check_campaign():
    from functools import lru_cache

    @lru_cache(None)
    def spans(t):
        # Walk, conservative jumps and climbing the installed ladder.
        reachable = {0}
        for _ in range(5):
            for p in list(reachable):
                l, r, y, _ = decks[t][p]
                for j, (a, b, h, _) in enumerate(decks[t]):
                    if (y - h <= 48 and max(a - r, l - b) + 16 <= 80) or a <= props[t][
                        0
                    ] < b:
                        reachable.add(j)
        assert 4 in reachable, t
        for variant in range(3):
            data = anchors(t, variant)
            if data[6]:
                assert any(
                    l <= data[6] < r and h == data[7] and j in reachable
                    for j, (l, r, h, _) in enumerate(decks[t])
                ), t
            assert data[3] < decks[t][props[t][2]][1]
            for i in range(8, 28, 5):
                kind, x, _, lo, hi = data[i : i + 5]
                assert not kind or 48 < x < 615 and lo <= x <= hi
        return True

    for level, route in enumerate(routes):
        assert len(route) <= 12 and route[-1] == 5
        assert sum(t in archives for t in route) == 1
        for i, t in enumerate(route):
            assert spans(t)
            if t in links:
                assert i + 2 < len(route)
                assert not action(route[i + 1])
        for seed in range(1000):
            choices = list(layout(seed, level))
            # The guest can swap a passage for another passage only.
            steps = [
                alternate[t] if choices[i] == 2 and level else t
                for i, t in enumerate(route)
            ]
            todo = [(0, 0, False)]
            while todo:
                i, n, taken = todo.pop()
                t = steps[i]
                assert spans(t)
                if t in nodes:
                    assert not taken
                    n += 1
                if t in archives:
                    assert n == sum(k in nodes for k in route)
                    taken = True
                if t == 5:
                    assert taken
                    continue
                todo.append((i + 1, n, taken))
                if t in links and i + 2 < len(steps):
                    todo.append((i + 2, n, taken))


alternate = [7, 13, 2, 3, 8, 5, 6, 1, 4, 9, 10, 11, 12, 7, 14]

if __name__ == "__main__":
    check_campaign()
    print("5 sectors x 1000 seeds reachable")
