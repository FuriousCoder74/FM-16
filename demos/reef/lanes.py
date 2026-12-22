"""Pack four safe cardinal exits per 64-pixel sea cell in the level header."""


def lanes(m):
    w, h, ports, total = m[256:260]
    assert w <= 160 and h <= 100

    def safe(x, y):
        if not (25 <= x <= 16 * w - 25 and 26 <= y <= 16 * h - 26):
            return False
        for j in range(total):
            u, v, a, b = m[280 + 4 * j : 284 + 4 * j]
            dx, dy = abs(x - u), abs(y - v)
            if dx < a + 5 and dy < b + 5 and (dx / (a + 5)) ** 2 + (dy / (b + 5)) ** 2 < 1:
                return False
            if j < ports:
                r = abs(y - v - 115)
                if max(dx, r) + min(dx, r) // 2 < 68:
                    return False
        return True

    edges = {}
    for i in range(1000):
        x, y = 32 + 64 * (i % 40), 32 + 64 * (i // 40)
        if not safe(x, y):
            continue
        for bit, (dx, dy) in enumerate(((1, 0), (0, 1))):
            if all(safe(x + t * dx, y + t * dy) for t in range(4, 65, 4)):
                k = i + dx + 40 * dy
                edges.setdefault(i, set()).add(k)
                edges.setdefault(k, set()).add(i)
                m[740 + i // 4] |= 1 << (4 * (i % 4) + bit)
                m[740 + k // 4] |= 4 << (4 * (k % 4) + bit)
    seen = set()
    stack = [next(iter(edges))]
    while stack:
        node = stack.pop()
        if node not in seen:
            seen.add(node)
            stack.extend(edges[node])
    assert len(seen) == len(edges)
