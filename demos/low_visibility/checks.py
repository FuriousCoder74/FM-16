"""Offline disk checks and lossless export of captures from the native pilot."""

import contextlib, io
import hashlib
import json
import struct
import sys
import wave
import zlib
from copy import deepcopy
from pathlib import Path
from unittest.mock import patch
import build
import sectors

out = build.out


def check():
    raw = (out.parent / "LOWVIS.f32").read_bytes()
    catalog = build.disk.catalog(raw)
    manifest = json.loads((out / "manifest.json").read_text())
    for name, (lba, length, digest) in manifest.items():
        entry = catalog[name]
        assert (entry.start, entry.size) == (lba * 512, length)
        data = raw[entry.start : entry.start + entry.size]
        assert hashlib.sha256(data).hexdigest() == digest
        if name.endswith(".PCM"):
            assert 0 < length <= 65535 and any(data)
        if name.endswith(".DAT"):
            assert not any(data)
    with (
        patch.object(Path, "exists", return_value=False),
        contextlib.redirect_stdout(io.StringIO()),
    ):
        assert build.voice(1) == b""
    assert set(range(1, 25)) == {r for s in sectors.maps for x, y, r in s[2]}
    assert [a for s in sectors.maps for x, y, name, a in s[1] if a <= 15] == list(
        range(1, 16)
    )
    for i, m in enumerate(sectors.maps):
        assert sectors.pack(m, i) == (out / f"S{i}.SEC").read_bytes()

    def reject(sec):
        try:
            sectors.pack(sec, 0)
        except AssertionError:
            return
        raise AssertionError("invalid sector accepted")

    for row in [(23, 3, "WALL", 1), (9, 9, "DUP", 1), (8, 5, "UNKNOWN", 21)]:
        bad = deepcopy(sectors.maps[0])
        bad[1].append(row)
        reject(bad)
    for kind, cells in [(19, [(1, 1)]), (1, [(x, 4) for x in range(1, 23)])]:
        bad = deepcopy(sectors.maps[0])
        bad[4][kind] = cells
        reject(bad)
    lut = (out / "FOG.LUT").read_bytes()
    assert len(lut) == 65536
    for s in range(256):
        for material in range(16):
            shades = lut[256 * s + material : 256 * (s + 1) : 16]
            assert shades[0] == material and shades[-1] == 10
            assert list(shades) == sorted(shades, reverse=material > 10)
    field = (out / "BAYER.IMG").read_bytes()
    assert len(field) == 48000 and sorted(build.bayer) == list(range(16))
    assert all(
        t == build.bayer[(y % 4) * 4 + x % 4]
        for y in range(150)
        for x, t in enumerate(field[y * 320 : y * 320 + 320])
    )
    print(
        "Disk allocation, hashes, sectors, reachability, missing voice and LUT checks passed"
    )


def png(w, h, data):
    def chunk(tag, buf):
        return (
            struct.pack(">I", len(buf))
            + tag
            + buf
            + struct.pack(">I", zlib.crc32(tag + buf))
        )

    header = struct.pack(">2I5B", w, h, 8, 2, 0, 0, 0)
    scan = b"".join(b"\0" + data[i : i + w * 3] for i in range(0, len(data), w * 3))
    return (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", header)
        + chunk(b"IDAT", zlib.compress(scan, 9))
        + chunk(b"IEND", b"")
    )


def previews():
    """North-up authoring previews, distinct from native cockpit captures."""
    colors = {
        0: 0x101824,
        3: 0x40BEEB,
        4: 0xC8F1D1,
        5: 0xFFD648,
        11: 0x234A8D,
        12: 0xFE8751,
        14: 0xD189ED,
        17: 0xF4C935,
        18: 0xA9ED97,
    }
    for i, sector in enumerate(sectors.maps):
        record = sectors.pack(sector, i)
        pixels = bytearray()
        for y in range(192):
            for x in range(192):
                cell = (23 - y // 8) * 24 + x // 8
                ink = colors.get(record[512 + cell], 0x6D737F)
                if cell == 60:
                    ink = 0xFFFFFF
                if x % 8 == 7 or y % 8 == 7:
                    ink = 0x202938
                pixels.extend(ink.to_bytes(3, "big"))
        (out / f"S{i}.png").write_bytes(png(192, 192, bytes(pixels)))


def export():
    dest = out / "captures"
    dest.mkdir(exist_ok=True)
    names = "title controls ignition start patrol blast0 blast1 blast2 blast3 blast4 bunker radio log map repair death S2-0 S3-0 S4-0site S5-0 S6-0 S7-0 S8-0 choice1 choice2 ending1 ending2".split()
    hashes = {}
    for name in names:
        frame = (out / (name + ".ppm")).read_bytes()
        header = b"P6\n640 400\n255\n"
        assert frame.startswith(header)
        pixels = frame[len(header) :]
        assert len(pixels) == 640 * 400 * 3
        hashes[name] = hashlib.sha256(pixels).hexdigest()
        (dest / (name + ".png")).write_bytes(png(640, 400, pixels))
    assert len(set(hashes.values())) == len(names)
    (dest / "frames.json").write_text(json.dumps(hashes, indent=2))
    with wave.open(str(dest / "gameplay.wav"), "wb") as audio:
        audio.setparams((2, 2, 22050, 0, "NONE", "not compressed"))
        audio.writeframes((out / "gameplay.raw").read_bytes())
    print("Exported native RGB and stereo captures", dest)


if __name__ == "__main__":
    check()
    previews()
    if "--export" in sys.argv:
        export()
