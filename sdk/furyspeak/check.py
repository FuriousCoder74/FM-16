"""Bit-exact fixed-point reference for the three native keyboard checks."""

import math
from pathlib import Path
from voice import phones


def reference(sequence):
    out = bytearray()
    sine = [round(60 + 58 * math.sin(i * math.tau / 256)) for i in range(256)]
    prev = None
    for i, c in enumerate(sequence):
        f, g, t, *noise = phones[c]
        a, b = [round(j * 65536 / 8000) for j in (f, g)]
        count = round(t * 1.16) * 8
        if noise:
            state = 3917
            for _ in range(count):
                state = (state >> 1) ^ (0xB400 if state & 1 else 0)
                out.append(((state & noise[0]) - (noise[0] >> 1)) & 255)
            prev = None
            continue
        chunks = []
        if prev:
            chunks.append(((a + prev[0]) // 2, (b + prev[1]) // 2, 128))
            count -= 128
        chunks.append((a, b, count))
        prev = a, b
        for u, v, n in chunks:
            for sample in range(n):
                k = sample % (64 + i % 4)
                x = sine[((k + 1) * u >> 8) & 255] - 60
                y = sine[((k + 1) * v >> 8) & 255] - 60
                out.append(((x + y // 2) >> (k // 16)) & 255)
    return out


for index, phonestring in enumerate(
    ["kz fORtYtU ", "mAinVssEvIntYTrY pRsEnt", "hEloU"]
):
    actual = Path(f"furyspeak/test{index}.pcm").read_bytes()
    expected = reference(phonestring)
    assert actual == expected, (index, len(actual), len(expected))
    print("PCM matched", len(actual), "bytes")
