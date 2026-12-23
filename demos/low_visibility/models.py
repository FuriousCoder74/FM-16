"""Low relief scenery. Camera-facing fronts with receding flanks and roofs."""


def source():
    shapes = []

    def start():
        shapes.append([])

    def tri(c, a, b, d):
        shapes[-1].append((c, *a, *b, *d))

    def slab(c, x, y, w, h, z=0, t=0):
        a, b, d, e = (x, y, z), (x + w, y, z), (x + w - t, y + h, z), (x + t, y + h, z)
        tri(c, a, b, d)
        tri(c, a, d, e)

    # Stone, wall, archive, service, locked/open gate, tank, tower, flare
    start()
    tri(3, (-9, -4, 0), (-3, 4, 0), (6, -4, 0))
    tri(6, (-3, 4, 0), (5, 2, 1), (9, -4, 0))
    tri(5, (-3, 4, 0), (9, -4, 0), (6, -4, 0))
    start()
    slab(4, -11, -4, 22, 13)
    slab(7, -11, 7, 22, 2)
    slab(2, -8, -4, 1, 11)
    for station in (False, True):
        start()
        slab(2, 4, -4, 10, 12, 6, 2)
        slab(6, -10, -4, 20, 12, 0, 3)
        slab(8, -7, 7, 14, 1)
        slab(2, -5, -4, 10, 8, 0, 1)
        slab(4, -4, 1, 8, 1)
        slab(3, 4, 8, 1, 7)
        slab(14, -2, 5, 4, 1)
        if station:
            slab(14, -1, 3, 2, 5)
    for closed in (True, False):
        start()
        for x in (-10, 7):
            slab(3, x, -4, 3, 17)
            slab(13, x, 10, 3, 1)
        slab(5, -10, 12, 20, 2)
        if closed:
            slab(2, -7, -4, 14, 13)
            slab(9, -7, 2, 14, 1)
    start()
    slab(1, -8, -4, 16, 3, 0, 1)
    for x in (-6, -3, 0, 3, 6):
        slab(4, x - 1, -4, 2, 2)
    slab(3, -9, -2, 18, 4, 0, 3)
    slab(6, -6, 1, 12, 1)
    slab(2, -4, 2, 8, 3, 0, 1)
    slab(1, -10, 3, 9, 1)
    slab(15, -7, -1, 2, 1)
    slab(15, 5, -1, 2, 1)
    start()
    for x in (-5, 4):
        slab(3, x, -4, 1, 22)
    for y in range(-4, 18, 5):
        tri(4, (-5, y, 0), (-5, y + 1, 0), (5, y + 5, 0))
        tri(4, (5, y, 0), (5, y + 1, 0), (-5, y + 5, 0))
    slab(2, -8, 16, 16, 1)
    slab(3, -1, 17, 2, 7)
    start()
    slab(15, -1, -1, 2, 2)
    start()
    tri(4, (-20, -4, 0), (-4, 13, 1), (17, -4, 0))
    tri(6, (-4, 13, 1), (6, 10, 2), (17, -4, 0))
    start()
    slab(8, -13, -5, 26, 2)
    slab(12, -8, -4, 14, 1)
    start()
    slab(3, -4, -4, 8, 1)
    slab(12, -1, -4, 2, 2)
    start()
    slab(2, -11, -4, 22, 13, 0, 2)
    slab(5, -7, 9, 14, 4)
    slab(9, -7, 5, 14, 1)
    slab(1, -2, 11, 4, 6)
    start()
    shapes[-1].extend(shapes[7])
    slab(14, -3, 4, 6, 4)
    slab(2, -2, 5, 4, 2)
    start()
    slab(2, -1, -4, 2, 12)
    tri(3, (-6, 2, 0), (0, 16, 0), (6, 2, 0))
    start()
    slab(3, -8, -4, 16, 4, 0, 3)
    tri(1, (-4, 0, 0), (3, 4, 1), (6, 0, 0))
    shapes.append(shapes[4])
    start()
    slab(4, -4, -4, 8, 6)
    slab(13, -3, -2, 6, 1)
    slab(13, -1, -3, 2, 4)
    start()
    slab(3, -2, -4, 4, 20)
    tri(6, (-9, 19, 1), (0, 12, 0), (9, 19, 1))
    slab(2, -1, 14, 2, 8)

    # Flash, expanding fireball, breakup, rising smoke and dispersal.
    # Each silhouette is a radial fan over the last position of the tracks.
    def fan(cx, cy, points, light, shadow):
        for a, b in zip(points, points[1:] + points[:1]):
            tri(
                light if a[1] + b[1] > 2 * cy else shadow, (cx, cy, 0), (*a, 0), (*b, 0)
            )

    assert len(shapes) == 19
    start()
    slab(1, -8, -4, 16, 3, 0, 1)
    fan(
        0,
        1,
        [
            (-10, 2),
            (-4, 3),
            (-6, 8),
            (-1, 4),
            (2, 10),
            (3, 3),
            (10, 5),
            (5, 0),
            (8, -3),
            (-8, -3),
        ],
        15,
        13,
    )
    start()
    fan(
        0,
        3,
        [
            (-13, 1),
            (-8, 5),
            (-9, 9),
            (-3, 8),
            (0, 14),
            (4, 8),
            (11, 9),
            (9, 4),
            (14, 0),
            (7, -4),
            (-6, -4),
        ],
        13,
        6,
    )
    fan(0, 2, [(-8, 2), (-3, 5), (0, 10), (2, 5), (7, 4), (5, -2), (-4, -2)], 15, 14)
    start()
    fan(
        0,
        5,
        [
            (-13, 2),
            (-9, 9),
            (-4, 10),
            (-2, 15),
            (6, 13),
            (7, 8),
            (12, 7),
            (10, 0),
            (3, -3),
            (-7, -3),
        ],
        5,
        2,
    )
    fan(-1, 3, [(-9, 5), (-3, 6), (0, 11), (2, 5), (9, 6), (4, 0), (-5, -1)], 14, 11)
    tri(15, (-12, 9, 0), (-17, 14, 0), (-13, 9, 0))
    tri(15, (11, 8, 0), (16, 12, 0), (11, 7, 0))
    start()
    fan(
        -2,
        9,
        [(-12, 9), (-9, 15), (-4, 14), (0, 19), (6, 16), (9, 10), (5, 4), (-4, 1)],
        6,
        3,
    )
    fan(2, 1, [(-8, 1), (-4, 5), (1, 4), (6, 8), (10, 3), (7, -3), (-5, -3)], 4, 2)
    tri(13, (-4, -1, 0), (-1, 4, 0), (2, -1, 0))
    start()
    fan(-5, 15, [(-11, 16), (-7, 21), (-2, 20), (1, 15), (-2, 11), (-9, 12)], 9, 7)
    fan(2, 7, [(-5, 8), (2, 12), (8, 10), (7, 5), (1, 2)], 8, 6)
    slab(5, -6, -4, 12, 2, 0, 2)
    return (
        "\nmodel_table:\n.word "
        + ",".join(f"m{i}" for i in range(len(shapes)))
        + "\n"
        + "".join(
            f"m{i}:\n"
            + "".join(".word " + ",".join(map(str, t)) + "\n" for t in shape)
            + ".word 0\n"
            for i, shape in enumerate(shapes)
        )
    )
