"""LV1 sector compiler. Coordinates east, north from SW corner."""

from collections import deque

maps = [
    (
        "THE FLATS",
        [(9, 9, "OUTBOUND 01", 1), (16, 16, "RELAY 02", 2)],
        [(9, 9, 1), (16, 16, 2), (19, 9, 3)],
        [(14, 11)],
        {
            0: [(4, 6), (7, 13), (12, 7), (14, 8), (18, 15), (8, 18), (19, 6)],
            1: [(6, 15), (7, 15), (13, 16)],
            7: [(6, 10), (18, 18)],
        },
    )
]


def pack(sec, i):
    name, goals, radios, enemies, art = sec
    assert (
        len(name) < 24
        and 1 <= len(goals) <= 12
        and len(radios) <= 8
        and len(enemies) <= 6
    )
    assert all(0 < x < 23 and 0 < y < 23 and 1 <= r <= 24 for x, y, r in radios)
    assert all(0 < x < 23 and 0 < y < 23 for x, y in enemies)
    grid = bytearray(576)
    objects = []

    def place(x, y, k):
        assert 0 <= k <= 18 and 0 < x < 23 and 0 < y < 23 and not grid[y * 24 + x], (
            i,
            x,
            y,
        )
        grid[y * 24 + x] = k + 1
        objects.extend([x, y, k])

    for k, coords in art.items():
        for x, y in coords:
            place(x, y, k)
    place(11, 2, 3)
    place(12, 21, 4)
    info = bytearray(512)

    def put(off, s):
        info[off : off + len(s)] = s.encode()

    put(0, "LV1")
    put(8, name)
    for j, (x, y, label, log) in enumerate(goals):
        assert 0 < log <= 20 and len(label) < 21
        place(x, y, 13 if log == 16 else 2)
        off = 32 + j * 24
        info[off : off + 3] = bytes([x, y, log])
        put(off + 3, label)
    for off, items in [(320, radios), (352, enemies)]:
        for j, row in enumerate(items):
            info[off + 4 * j : off + 4 * j + len(row)] = bytes(row)
    info[3:8] = bytes([len(goals), len(radios), len(enemies), len(objects) // 3, i])
    assert len(objects) <= 270 and not grid[60]
    # Network prerequisites are an ordered prefix. Recompute the reachable
    # region on both sides of the power barrier, including the optional bypass.
    for opened in [False, True]:
        q = deque([(12, 2)])
        seen = set()
        while q:
            x, y = q.popleft()
            if not (0 < x < 23 and 0 < y < 23) or (x, y) in seen:
                continue
            if grid[y * 24 + x] not in ([0, 12, 18, 17, 5] if opened else [0, 12, 18]):
                continue
            seen.add((x, y))
            q.extend([(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)])
        for j, (x, y, _, action) in enumerate(goals):
            if not opened and i in (3, 5) and j == len(goals) - 1:
                continue
            assert any(abs(a - x) + abs(b - y) == 1 for a, b in seen), (i, j)
        assert not opened or (12, 21) in seen
    assert sum(g[3] == 16 for g in goals) <= 24
    return bytes(info + grid + bytearray(objects)).ljust(2048, b"\0")


# Actions 16 fire, 17 restore, 18/19 authorize, 20 disconnect.
# Scenery 9 ridge, 10 shallows, 11 mines, 12 fort, 13 feed, 14 grove,
# 15 wreck, 16 network barrier, 17 cache, 18 radar.
maps += [
    (
        "DEAD INDUSTRY",
        [(16, 8, "SECURITY", 3), (8, 15, "ADMINISTRATION", 4)],
        [(17, 7, 8), (7, 15, 9), (13, 19, 10), (4, 6, 11)],
        [(10, 11), (17, 14)],
        {
            1: [(x, 9) for x in range(4, 12)]
            + [(16, y) for y in range(12, 18)]
            + [(6, 14), (6, 15), (7, 18)],
            12: [(18, 14)],
            15: [(9, 5), (11, 16), (5, 8), (19, 10)],
            7: [(15, 18)],
        },
    ),
    (
        "THE GRAVEYARD",
        [(6, 10, "STATION 19", 5), (17, 14, "EVAC WAYPOINT", 6)],
        [(6, 10, 5), (18, 15, 6), (12, 18, 7), (5, 5, 18)],
        [(11, 10), (17, 17)],
        {
            9: [(12, 8), (13, 8), (7, 16), (9, 17), (18, 10)],
            14: [(4, 9), (5, 11), (8, 14), (16, 8), (19, 12), (14, 17)],
            15: [(6, 8), (8, 10), (14, 10), (14, 14), (9, 15)],
            17: [(5, 7)],
            7: [(6, 12)],
        },
    ),
    (
        "BLACKWATER",
        [
            (8, 7, "PUMPS", 7),
            (5, 12, "FIRE / P01", 16),
            (12, 11, "FIRE / P02", 16),
            (18, 12, "FIRE / P03", 16),
            (13, 18, "GATE CONTROL", 8),
        ],
        [(8, 7, 12), (13, 10, 14), (14, 18, 15)],
        [(15, 9), (9, 13)],
        {
            10: [(x, 15) for x in range(1, 23) if x != 15],
            16: [(15, 15)],
            17: [(10, 8)],
            1: [(5, 9), (9, 11), (4, 18), (20, 18)],
            18: [(19, 13)],
        },
    ),
    (
        "THE LISTENING POST",
        [
            (15, 7, "LISTENING POST", 9),
            (7, 12, "FIRE / JAMMER", 16),
            (16, 17, "NAV RELAY", 10),
        ],
        [(15, 7, 13), (7, 12, 15), (16, 17, 16), (6, 18, 17)],
        [(10, 9), (17, 14), (13, 18)],
        {
            18: [(7, 13)],
            7: [(12, 6), (17, 17), (18, 17), (8, 18)],
            9: [(10, 14), (11, 14), (5, 9), (16, 11)],
            0: [(6, 14), (14, 13), (14, 14)],
            17: [(9, 10)],
        },
    ),
    (
        "WHITEOUT",
        [
            (7, 7, "SURVEY", 11),
            (5, 14, "GUIDANCE", 17),
            (18, 10, "FIRE / EAST FEED", 16),
            (17, 17, "COMMAND LINK", 12),
        ],
        [(7, 7, 18), (5, 14, 19), (17, 17, 20)],
        [(13, 11), (16, 14)],
        {
            11: [(x, 8) for x in range(9, 17)]
            + [(x, 14) for x in range(8, 16)]
            + [(19, 12), (7, 11)],
            16: [(17, 15)],
            1: [(x, 15) for x in range(1, 23) if x != 17],
            7: [(6, 16)],
            17: [(13, 9)],
        },
    ),
    (
        "THE CITADEL",
        [(10, 7, "OUTER ARCHIVE", 13), (12, 17, "WAR RECORDS", 14)],
        [(10, 7, 20), (12, 17, 21), (18, 13, 22), (5, 13, 24), (4, 9, 4)],
        [(10, 12), (14, 12), (12, 15), (17, 16)],
        {
            1: [(x, 11) for x in range(1, 23) if x not in (4, 12)]
            + [(6, y) for y in range(12, 16)]
            + [(17, 14)],
            12: [(9, 12), (16, 12)],
            13: [(14, 8)],
            16: [(12, 11)],
            7: [(3, 12)],
            17: [(5, 16)],
        },
    ),
    (
        "THE LAST SIGNAL",
        [
            (12, 7, "FIELD RELAY", 15),
            (6, 10, "CENTRAL COMMAND", 18),
            (18, 10, "SEVERANCE", 19),
            (5, 15, "WEST CONTROL", 17),
            (10, 18, "NORTH CONTROL", 17),
            (20, 14, "FIRE / LINK ONE", 16),
            (15, 17, "FIRE / LINK TWO", 16),
            (12, 19, "DISCONNECT", 20),
        ],
        [(6, 10, 23), (18, 10, 21), (12, 7, 24), (9, 19, 5)],
        [(7, 14), (10, 15), (16, 13), (14, 18), (12, 16)],
        {
            7: [(4, 11), (17, 11), (9, 17)],
            1: [(8, 9), (16, 9), (9, 13), (15, 13), (11, 13), (13, 13)],
            9: [(3, 13), (21, 10)],
            17: [(18, 12)],
            15: [(8, 15)],
        },
    ),
]
