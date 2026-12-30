"""Original Clover arrangements and signed mono Q12-rate voice banks."""

import functools
import json
import struct
from pathlib import Path

import furyaudio
import numpy as np


@functools.lru_cache(None)
def speech(out):
    clips = {}
    for wav in sorted((Path(__file__).parent / "audio_samples_source").glob("*.wav")):
        data, hz = furyaudio.decode(wav.read_bytes())
        x = np.array(data)
        keep = np.where(abs(x) > max(abs(x)) * 0.018)[0]
        x = x[max(0, keep[0] - hz // 32) : keep[-1] + hz // 16]
        raw = furyaudio.convert(x * (112 / max(abs(x))), hz * 3)
        (out / (wav.stem + ".pcm")).write_bytes(raw)
        clips[wav.stem] = raw
    return clips


def score(l, kind):
    # Eighth-note phrases over a sixteen-bar progression
    riffs = [
        [4, 6, 7, 9, 7, 4, 2, 1],
        [2, 4, 7, 6, 4, 5, 2, 0],
        [7, 9, 10, 8, 6, 4, 6, 3],
        [0, 2, 4, 5, 4, 1, 2, 0],
        [4, 3, 1, 0, 6, 5, 2, 1],
        [0, 1, 4, 3, 0, 6, 2, 1],
        [2, 6, 9, 8, 4, 7, 6, 2],
        [0, 3, 2, 5, 1, 0, 4, 2],
        [5, 7, 4, 6, 2, 3, 1, 0],
        [7, 3, 6, 1, 5, 2, 4, 0],
    ]
    scale = [0, 2, 4, 5, 7, 9, 11] if l in (0,1,2,6) and kind != 1 else [0, 1 if l == 5 else 2, 3, 5, 7, 8, 10]
    tonic = [62, 60, 65, 57, 55, 53, 64, 58, 61, 51][l]

    def pitch(i):
        return round(7040 * 2 ** ((tonic + scale[i % 7] + 12 * (i // 7) - 69) / 12))

    beat = 661500 / [106, 109, 122, 103, 92, 84, 126, 98, 117, 79][l]
    if kind == 1:
        beat = 661500 / (136 + l * 4)
    if kind == 2:
        beat *= 1.17
    events = []

    def note(t, v, f, dur):
        events.extend([(t, 1, v, f), (t + dur, 2, v, 0)])

    bars = 16 if kind < 2 else 4
    for bar in range(bars):
        root = ([0, 4, 5, 3, 0, 2, 3, 4, 5, 3, 0, 4, 1, 3, 4, 0] if kind != 1 else [0, 0, 5, 4] * 4)[bar]
        for i in range(8):
            t = 8 * bar + i
            if i in ([0, 2, 3, 5, 7] if kind == 1 else [0, 3, 5]):
                note(t, 1, pitch(root - 14 + (4 if i == 5 else 0)), 0.84)
            if i in ([0, 1, 3, 4, 5, 7] if kind == 1 else [2, 6, 7]):
                note(t, 2, 800, 0.17 if i != 7 else 0.08)
            if i in ([0, 2, 4, 5, 6] if bar % 2 else [0, 1, 3, 4, 6, 7]):
                n = riffs[l][(i + 2 * (bar // 4) + kind) % 8] + root
                if kind == 1:
                    n = ([0, 1, 4, 0, 7, 4, 1, 3] if l <= 5 else riffs[l][::-1])[i] + root
                if kind >= 3:
                    n = ([0, 2, 4, 7, 9, 11, 9, 7] if kind == 3 else [4, 3, 2, 1, 0, -1, -2, -3])[i]
                note(t, 0, pitch(n), 0.76 if i != 4 else 0.94)
    seq = bytearray(struct.pack("<IBBH", 0, 7, 0, 256))
    last = 0
    for t, op, v, p in sorted(events + [(bars * 8, 8, 0, 0)]):
        now = round(t * beat)
        seq += struct.pack("<IBBH", now - last, op, v, p)
        last = now
    return bytes(seq) + bytes(8)


def bank(l, m, out):
    raw = bytearray()
    for k in range(5):
        m[480 + k] = len(raw)
        raw += score(l, k)
    clips = speech(out)
    names = [
        "AHOY",
        "FISH_ON",
        "BEAUTY",
        "WHOPPER",
        "BLAST",
        "WATER",
        "BRACE",
        "TAKE_THAT",
        ["SHARK", "SHARK", "SHARK", "ALL_HANDS", "DOWN_THERE", "KRAKEN", "SHARK", "SHARK", "BRACE", "DOWN_THERE"][l],
        ["LAUGH", "LAUGH", "GASP", "GROAN", "BLOWS", "ARGH", "LAUGH", "GROAN", "BLOWS", "GASP"][l],
        ["PORT", "PORT", "DEAD_AHEAD", "GRUNT", "PORT", "ALL_HANDS", "PORT", "GRUNT", "ALL_HANDS", "DEAD_AHEAD"][l],
    ]
    info = {}
    for i, n in enumerate(names):
        a = len(raw)
        raw += clips[n]
        b = len(raw)
        m[500 + 4 * i : 504 + 4 * i] = [a & 65535, a >> 16, b & 65535, b >> 16]
        info[n] = [a, b]
    (out / f"voice{l}.json").write_text(json.dumps(info, indent=2))
    assert len(raw) <= 114688, len(raw)
    return raw.ljust(131072, b"\0")
