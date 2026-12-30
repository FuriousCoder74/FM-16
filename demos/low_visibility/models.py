"""Camera-facing effects. Terrain and vehicles use the banked solid table."""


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

    shapes.extend([None] * 8)
    start()
    slab(15, -1, -1, 2, 2)
    shapes.extend([None] * 10)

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
        + ",".join(f"m{i}" if shape else "0" for i, shape in enumerate(shapes))
        + "\n"
        + "".join(
            f"m{i}:\n"
            + "".join(".word " + ",".join(map(str, t)) + "\n" for t in shape)
            + ".word 0\n"
            for i, shape in enumerate(shapes)
            if shape
        )
    )
