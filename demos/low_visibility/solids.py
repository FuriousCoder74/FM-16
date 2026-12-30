"""Indexed, world-space convex parts for the LOW VISIBILITY Prism3D path."""


def solids():
    meshes = {}

    def begin(index):
        nonlocal vertices, faces
        vertices, faces = {}, []
        meshes[index] = vertices, faces

    def face(ink, normal, *points):
        # The dot test uses the camera-relative instance origin, so the
        # plane constant and shared vertex offsets can be computed offline.
        nx, ny, nz = normal
        plane = sum(a * b for a, b in zip(points[0], normal))
        assert all(sum(a * b for a, b in zip(p, normal)) == plane for p in points)
        ids = [128 + 6 * vertices.setdefault(p, len(vertices)) for p in points]
        for j in range(2, len(ids)):
            faces.append((ids[0], ids[j - 1], ids[j], nx, ny, nz, plane, ink))

    def hull(x, z, w, d, y, top, colors, inset=0):
        # Taper the top ring to form sloped armor or a battered foundation.
        def ring(h, a, b):
            return [
                (x - a, h, z - b),
                (x + a, h, z - b),
                (x + a, h, z + b),
                (x - a, h, z + b),
            ]

        lo, hi = ring(y, w, d), ring(top, w - inset, d - inset)
        for j, (dx, dz) in enumerate(((0, -1), (1, 0), (0, 1), (-1, 0))):
            k = (j + 1) % 4
            scale = top - y if inset else 1
            face(colors[j], (dx * scale, inset, dz * scale), lo[j], lo[k], hi[k], hi[j])
        if top <= 2:
            face(colors[4], (0, 1, 0), *hi)

    vertices, faces = {}, []
    concrete = (5, 3, 4, 7, 9)
    dark = (3, 1, 2, 4, 6)
    rim = (10, 7, 8, 11, 12)
    # Each wall spans exactly one collision cell. All four boundaries
    # meet the next cell at the same integer world coordinates.
    for j, (a, b) in enumerate(((0, -1), (1, 0), (0, 1), (-1, 0))):
        for base, bands in (
            (25, [(-5, 7, concrete[j]), (7, 9, rim[j])]),
            (29, [(-5, 1, dark[j]), (1, 2, 13), (2, 9, dark[j]), (9, 11, rim[j])]),
        ):
            begin(base + j)
            for low, high, color in bands:
                face(
                    color,
                    (a, 0, b),
                    *(
                        (a * 8 + t * b, h, b * 8 + t * a)
                        for t, h in [(-8, low), (8, low), (8, high), (-8, high)]
                    ),
                )
    for i in (2, 3, 12):
        begin(i)
        hull(0, 0, 8, 8, -4, 6, concrete, 2)
        hull(0, 0, 6, 6, 6, 7, rim)
        hull(0, 0, 5, 5, 7, 9, dark)
        if i == 12:
            hull(0, 0, 3, 3, 9, 13, concrete)
        else:
            hull(0, 0, 1, 1, 9, 15, dark)
            hull(0, 0, 1, 1, 15, 17, (15,) * 5)
        # Raised luminous station stripes on all sides.
        panels = [(4, 0, 2)]
        if i == 3:
            panels.append((1, -2, 4))
        for sign in (-1, 1):
            for a, b in ((0, sign), (sign, 0)):
                for w, low, high in panels:
                    face(
                        14 if i == 3 else 2,
                        (a, 0, b),
                        *(
                            (a * 8 + t * b, h, b * 8 + t * a)
                            for t, h in [(-w, low), (w, low), (w, high), (-w, high)]
                        ),
                    )
    for i in (4, 5):
        begin(i)
        if i != 5:
            hull(0, 0, 8, 8, -5, 9, dark)
            hull(0, 0, 8, 8, 1, 2, (13,) * 5)
        else:
            for u in (-7, 7):
                hull(u, 0, 1, 2, -4, 9, concrete)
        hull(0, 0, 8, 2 if i == 5 else 8, 9, 11, rim)
    # The patrol drives east/west. Three levels of armor sit on two
    # independent tracks. The cannon has its own bearing.
    begin(6)
    face(1, (0, 1, 0), (-10, -4, -7), (10, -4, -7), (10, -4, 7), (-10, -4, 7))
    for side in (-4, 4):
        hull(0, side, 9, 2, -4, -1, (2, 1, 2, 1, 5))
        for x in (-5, 0, 5):
            face(
                6,
                (0, 0, side),
                (x - 1, -4, side * 3 // 2),
                (x + 1, -4, side * 3 // 2),
                (x + 1, -2, side * 3 // 2),
                (x - 1, -2, side * 3 // 2),
            )
    hull(0, 0, 9, 5, -2, 1, (5, 4, 6, 3, 9), 2)
    hull(0, 0, 5, 3, 1, 4, (3, 2, 4, 2, 7), 1)
    hull(0, 0, 2, 2, 4, 5, rim)
    for s in (-1, 1):
        face(
            15,
            (s, 0, 0),
            (s * 9, -2, -3),
            (s * 9, -2, 3),
            (s * 9, -1, 3),
            (s * 9, -1, -3),
        )
    begin(24)
    hull(0, 7, 1, 6, 2, 3, (2, 3, 1, 5, 7))
    hull(0, 13, 1, 1, 2, 4, (4, 7, 1, 9, 10))
    # Open truss with four braced sides. Each side shares its posts
    # with the next. Taper the support as it approaches the platform.
    for i in (7, 13):
        begin(i)
        for j, (a, b) in enumerate(((0, -1), (1, 0), (0, 1), (-1, 0))):
            normal = (5 * a, 1, 5 * b)

            def post(t, h, a=a, b=b):
                w = 6 - (h + 4) // 5
                return (w * a + t * b, h, w * b - t * a)

            color = dark[j]
            for sign in (-1, 1):
                face(
                    color,
                    normal,
                    post(sign * 6, -4),
                    post(sign * 5, -4),
                    post(sign, 16),
                    post(sign * 2, 16),
                )
            for k in range(2):
                h = -4 + 10 * k
                w = 6 - 2 * k
                sign = 1 if k else -1
                face(
                    concrete[j],
                    normal,
                    post(-sign * w, h),
                    post(-sign * (w - 2), h),
                    post(sign * (w - 4), h + 10),
                    post(sign * (w - 2), h + 10),
                )
        hull(0, 0, 5, 5, 16, 17, concrete)
        hull(0, 0, 1, 1, 17, 23, dark)
        hull(0, 0, 1, 1, 23, 24, (15,) * 5)
        if i == 13:
            hull(0, 0, 4, 4, 0, 6, dark)
            hull(0, 0, 4, 4, 2, 4, (15,) * 5)
    # A dished receiver, octagonal rim, dark underside and feed horn.
    begin(18)
    hull(0, 0, 4, 4, -4, 12, concrete, 3)
    rim_points = [
        (8, 18, 3),
        (3, 18, 8),
        (-3, 18, 8),
        (-8, 18, 3),
        (-8, 18, -3),
        (-3, 18, -8),
        (3, 18, -8),
        (8, 18, -3),
    ]
    for i, (a, b) in enumerate(zip(rim_points, rim_points[1:] + rim_points[:1])):
        dx, dz = b[0] - a[0], b[2] - a[2]
        face(
            (4, 5, 6, 8, 7, 4, 3, 2)[i],
            (dz * 6, dx * a[2] - dz * a[0], -dx * 6),
            (0, 12, 0),
            a,
            b,
        )
    hull(0, 0, 1, 1, 18, 22, rim)
    # Conifers with two overlapping, faceted tiers.
    begin(14)
    hull(0, 0, 1, 1, -4, 5, dark)
    hull(0, 0, 6, 6, 1, 11, (3, 1, 2, 4, 6), 5)
    hull(0, 0, 4, 4, 8, 17, (5, 2, 3, 6, 8), 3)
    begin(11)
    hull(0, 0, 4, 4, -4, -2, dark, 1)
    hull(0, 0, 1, 1, -2, -1, (15,) * 5)
    begin(0)
    hull(0, 0, 7, 6, -4, 3, concrete, 4)
    begin(9)
    hull(0, 0, 8, 8, -5, 12, concrete, 7)
    begin(10)
    face(8, (0, 1, 0), (-8, -4, -8), (8, -4, -8), (8, -4, 8), (-8, -4, 8))
    begin(15)
    hull(0, 0, 8, 5, -4, 0, dark, 2)
    hull(2, 0, 4, 3, 0, 2, concrete, 1)
    begin(17)
    hull(0, 0, 4, 4, -4, 2, concrete)
    hull(0, 0, 4, 4, -1, 0, (14,) * 5)

    def words(record):
        return ".word " + ",".join(map(str, record)) + "\n"

    text = (
        "\nsolid_table:\n.word "
        + ",".join(f"solid_{i}" if i in meshes else "0" for i in range(33))
        + "\n"
    )
    for i, (verts, tris) in meshes.items():
        assert 0 < len(verts) <= 80 and len(tris) <= 128
        text += f"solid_{i}:\n" + words([len(verts)])
        text += "".join(words(p) for p in verts)
        text += "".join(words(t) for t in tris) + ".word 0\n"
    return text
