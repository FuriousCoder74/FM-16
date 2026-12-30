"""Structural tests on the actual packed bytes, including reachable water."""

import json
import struct
from pathlib import Path

import numpy as np


def connected(points, start):
    visited = set()
    todo = [start]
    while todo:
        x, y = todo.pop()
        if (x, y) in visited or (x, y) not in points:
            continue
        visited.add((x, y))
        todo.extend(((x + 1, y), (x - 1, y), (x, y - 1), (x, y + 1)))
    return visited


def inspect_world(image, budget):
    out = Path(__file__).resolve().parents[2] / "build/reef"
    masks = json.loads((out / "addresses.json").read_text())["@masks"]
    seg = next(s for s in budget["boot"]["segments"] if s["region"] == "DRAM")
    p = 72 * 512 + seg["file_offset"] + masks - (seg["address"] - 0x100000)
    for mask in struct.unpack_from("<16H", image, p):
        points = {(i % 4, i // 4) for i in range(16) if mask >> i & 1}
        assert points and connected(points, next(iter(points))) == points
        rotated = points
        for _ in range(4):
            maxy = max(y for x, y in rotated)
            rotated = {(maxy - y, x) for x, y in rotated}
            assert all(0 <= x < 5 and 0 <= y < 4 for x, y in rotated)
        assert rotated == points
    species = set()
    for l in range(1, 10):
        sector = budget[f"L{l}.PAK"]["sector"]
        m = struct.unpack_from("<1024H", image, sector * 512)
        w, h, ports, land, _, count = m[256:262]
        assert 1 <= ports <= 3 and all(m[262:262+ports])
        if l == 7:
            assert count > 13  # Three salvage sites at schools 3, 8 and 13.
        assert 40 <= w <= 255 and 25 <= h <= 255 and 4 * w * h < 65536
        offset = (sector + 772) * 512
        tiles = np.frombuffer(image, dtype="<u4", count=w * h, offset=offset)
        assert 4 * w * h + (1 + int(max(tiles))) * 256 <= 196608
        # Eight-pixel grid with coastline guard. All boat tiers use this hull.
        y, x = np.mgrid[0 : h * 2, 0 : w * 2] * 8
        sea = (x >= 32) & (y >= 32) & (x <= 16 * w - 32) & (y <= 16 * h - 32)
        targets = []
        for j in range(land):
            u, v, a, b = m[280 + j * 4 : 284 + j * 4]
            sea &= ((x - u) / (a + 5)) ** 2 + ((y - v) / (b + 5)) ** 2 > 1
            if j < ports:
                targets.append((u, v + 115))
        for j in range(count):
            u, v, f = m[400 + j * 3 : 403 + j * 3]
            targets.append((u, v))
            species.add(f)
        accessible = connected(set(zip(*sea.T.nonzero())), (44, 45))
        for u, v in targets:
            assert (round(u / 8), round(v / 8)) in accessible, (l, u, v)
        print("Level", l, "reachable ports", ports, "schools", count, "atlas tiles", int(max(tiles)) + 1)
    assert species == set(range(16)), species
