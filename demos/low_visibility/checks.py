"""Offline disk checks and lossless export of captures from the native pilot."""

import contextlib
import hashlib
import io
import json
import struct
import sys
import wave
import zlib
from copy import deepcopy
from pathlib import Path
from unittest.mock import patch

import sectors

import build

out = build.out


def check():
    raw = (out.parent / "LOWVIS.f32").read_bytes()
    catalog = build.disk.catalog(raw)
    exe = build.disk.read_boot(out.parent / "LOWVIS.f32")
    info = build.boot.inspect_exe(exe)
    assert info["version"] == 2
    for page in (1, 2):
        address = 0x200000 + (page - 1) * build.LIST_STRIDE
        segment = next(s for s in info["segments"] if s["address"] == address)
        start = segment["file_offset"]
        commands = exe[start : start + segment["bytes"]]
        surface = bytearray(320 * 150)
        for op, words, dst, bank, w, h, pitch, ink, _, _ in struct.iter_unpack(
            "<10H", commands
        ):
            assert (op, words, bank, w, pitch) == (1, 10, page, 320, 320)
            surface[dst : dst + w * h] = bytes([ink]) * (w * h)
        field = build.field()
        assert surface == field[: 33 * 320] + bytes(48 * 320) + field[81 * 320 :]
    for address, name in [
        (0x10000, "meshes.bin"),
        (0x230000, "weather.bin"),
        (0x240000, "BAYER.IMG"),
        (0x250000, "TYPE.IMG"),
        (0x320000, "FOG.LUT"),
    ]:
        segment = next(s for s in info["segments"] if s["address"] == address)
        start = segment["file_offset"]
        assert exe[start : start + segment["bytes"]] == (out / name).read_bytes()
    meshes = (out / "meshes.bin").read_bytes()
    offsets = struct.unpack_from("<33H", meshes)
    for model in [0, *range(2, 8), *range(9, 16), 17, 18, *range(24, 33)]:
        assert 66 <= offsets[model] < len(meshes) and offsets[model] % 2 == 0
    storm = (out / "weather.bin").read_bytes()
    assert len(storm) == 65536 and storm[:32768] != storm[32768:]
    assert set(storm) <= {0, *range(10, 16)}
    # Decode the actual near-DRAM rectangles. Every visible texel must
    # survive trimming, including drops split across two cell boundaries.
    addr = json.loads((out / "addresses.json").read_text())["@patches"]
    data = next(s for s in info["segments"] if s["region"] == "DRAM")
    pos = data["file_offset"] + 0x100000 + addr - data["address"]
    for start in (0, 32768):
        texture = storm[start : start + 32768]
        copy = bytearray(32768)
        for _ in range(len(build.patches(texture)) // 4):
            x, y, w, h = struct.unpack_from("<4H", exe, pos)
            pos += 8
            assert w and h and x + w <= 256 and y + h <= 128
            for row in range(y, y + h):
                i = row * 256 + x
                copy[i : i + w] = texture[i : i + w]
        assert copy == texture
    skies = [(out / f"H{i}.IMG").read_bytes() for i in range(len(sectors.maps))]
    assert len(set(skies)) == len(skies)
    for sky in skies:
        assert len(sky) == 65536 and sky[49152:] == skies[0][49152:]
        for y in range(48):
            row = sky[y * 1024 : (y + 1) * 1024]
            assert row[704:] == row[:320]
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


def cockpit():
    # Keep relative levels from the emulator. Fade just the splice points.
    with wave.open(str(out / "cockpit.wav"), "wb") as wav:
        wav.setparams((2, 2, 22050, 0, "NONE", "not compressed"))
        for name in ("idle", "engine", "radar", "rain", "snow"):
            samples = bytearray((out / (name + ".raw")).read_bytes())
            assert len(samples) >= 88200 and len(samples) % 4 == 0
            for i in range(220):
                for pos in (4 * i, len(samples) - 4 * (i + 1)):
                    l, r = struct.unpack_from("<hh", samples, pos)
                    struct.pack_into("<hh", samples, pos, l * i // 220, r * i // 220)
            wav.writeframes(samples)


def export():
    cockpit()
    dest = out / "captures"
    dest.mkdir(exist_ok=True)
    names = [
        "title",
        "controls",
        "ignition",
        "start",
        "sweep",
        "rain",
        "snow",
        "tower",
        "wall-front",
        "wall-0",
        "wall-1",
        "wall-2",
        "patrol",
        "blast0",
        "blast1",
        "blast2",
        "blast3",
        "blast4",
        "bunker",
        "radio",
        "log",
        "map",
        "repair",
        "death",
        "S2-0",
        "S3-0",
        "S4-0site",
        "S5-0",
        "S6-0",
        "S7-0",
        "S8-0",
        "choice1",
        "choice2",
        "ending1",
        "ending2",
    ]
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
