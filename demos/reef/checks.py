"""Check pristine media, input-driven sales and saves, recovery and native audio."""

import hashlib
import json
import struct
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

import numpy as np
from PIL import Image

here = Path(__file__).resolve().parent
root = here.parents[1]
sys.path.insert(0, str(root / "sdk"))
import disk

b = root / "build"
o = b / "reef"
src = b / "Reef.f32"
image = src.read_bytes()
budget = json.loads((o / "disk_budget.json").read_text())
assert hashlib.sha256(image).hexdigest() == budget["sha256"]
files = disk.catalog(image)
assert budget["boot"]["version"] == 2
common = files["BOOT.EXE"].start + next(s["file_offset"] for s in budget["boot"]["segments"]
                                        if s["region"] == "VRAM")
from geography import inspect_world

inspect_world(image, budget)
for n, entry in files.items():
    if n == "BOOT.EXE":
        continue
    assert entry.start == 512 * budget[n]["sector"]
    if n.endswith(".DAT"):
        assert not any(image[entry.start : entry.start + entry.size])


# Decode all 24 native layouts, including both rod upgrades and wraparound.
# Check the color directly under each of the 64 possible marker positions.
dial = (o / "dial.bin").read_bytes()
assert dial in image[files["BOOT.EXE"].start : files["BOOT.EXE"].start + files["BOOT.EXE"].size]
patch = np.frombuffer(dial, "<u2")
sine = np.rint(64 * np.sin(np.arange(64) * np.pi / 32)).astype(int)
for variant in range(24):
    face = patch[32:356].copy().reshape(18, 18)
    at = patch[variant] // 2
    while patch[at]:
        row, col = divmod((int(patch[at]) - 16384) // 4, 80)
        face[row - 14, col - 31] = patch[at + 1]
        at += 2
    for tick in range(64):
        x = 72 + sine[tick]
        y = 72 + sine[(tick + 16) % 64]
        address = 36864 + int(face[y // 8, x // 8]) * 64 + (y % 8) * 8 + x % 8
        offset = files["L1.PAK"].start + 2048 + 9 * 65536 + address - 15 * 65536
        expected = abs((tick - 4 * (variant % 8) + 16) % 32 - 16) <= 2 + variant // 8
        assert (image[offset] == 15) == expected, (variant, tick)
print("All 1,536 dial positions match their scoring windows")


def crc(words):
    c = 65535
    for w in words:
        c ^= w
        for _ in range(16):
            c = ((c << 1) ^ (4129 if c & 32768 else 0)) & 65535
    return c


def readslot(img, i):
    p = files[f"SAV{i}.DAT"].start
    s = struct.unpack_from("<384H", img, p)
    assert s[:2] == (0x5246, 1) and s[2] == s[5] and s[3] == 768 and crc(s[5:]) == s[4]
    return s


def run(name, diskfile, events, t, extra=()):
    frame = o / (name + ".ppm")
    p = subprocess.run(
        [
            b / "fm16",
            b / "furyos.bin",
            str(t * 1000000),
            "--require",
            "pram",
            "--disk",
            diskfile,
            "--replay",
            events,
            "--frame",
            frame,
            *extra,
        ],
        capture_output=True,
        text=True,
        check=True,
    )
    assert p.stdout.count("fault 0 ") == 2, p.stdout
    im = Image.open(frame)
    im.save(o / (name + ".png"))
    return np.array(im)


def digit(frame, x, y, n):
    a = frame[y * 8 : y * 8 + 8, x * 8 : x * 8 + 8, 0] > 200
    p = common + 36864 + (176 + n) * 64
    assert np.array_equal(a, np.frombuffer(image[p : p + 64], dtype="u1").reshape(8, 8) == 9)


with tempfile.TemporaryDirectory(dir=o) as folder:
    temp = Path(folder)
    written = temp / "market.f32"
    shop = run(
        "sale", src, here / "harbor.events", 320, ["--save-copy", written, "--audio", o / "harbor.wav"]
    )
    played = bytearray(written.read_bytes())
    # New Game seeds the fishing targets from the title frame (files.h).
    # Check the first checkpoint before looking for the later harbor save.
    initial = readslot(played, 1)
    assert initial[2] == 1
    assert initial[29] == 422, f"Reef replay start drifted: expected seed 422, got {initial[29]}"
    s = readslot(played, 0)
    assert s[2] == 2 and s[7:10] == (3, 5, 3) and s[15:18] == (1, 23, 48) and not s[200]
    print("Native snapper sale, buoy purchase and generation 2 commit OK")
    events = temp / "continue.events"
    events.write_text("110000000 key 50 1\n112000000 key 50 0\n")
    digit(run("restored", written, events, 175), 18, 1, 3)
    # In level four the first spawn bearing leads into the lighthouse
    # at (272,240), the second off the map. The next one must start the hunt.
    chase = [0] * 384
    chase[:9] = [0x5246, 1, 1, 768, 0, 1, 4, 0, 5]
    chase[24:26] = [656, 240]
    seed = next(n for n in range(64) if ((n * 25173 + 13849) >> 2) % 16 == 8)
    chase[29:32] = [seed, 1, 15]
    chase[4] = crc(chase[5:])
    fixture = bytearray(image)
    struct.pack_into("<384H", fixture, files["SAV0.DAT"].start, *chase)
    blocked = temp / "blocked.f32"
    blocked.write_bytes(fixture)
    start = temp / "spawn.events"
    start.write_text(events.read_text() + "180000000 key 13 1\n181000000 key 13 0\n")
    serpent = run("spawn", blocked, start, 199)
    digit(serpent, 62, 1, 1)
    digit(serpent, 63, 1, 5)
    print("Sea serpent retried blocked bearings OK")
    # Fill every cargo and buoy slot in a disposable docked checkpoint.
    full = list(s)
    full[13] = 3
    full[18] = 35
    for j in range(35):
        full[200 + 4 * j : 204 + 4 * j] = [1, 8 * (j // 7) + j % 7, j % 4, j + 1]
    for j in range(24):
        full[110 + 3 * j : 113 + 3 * j] = [55 + 65 * (j % 8), 450 + 60 * (j // 8), 0]
    full[4] = crc(full[5:])
    stress = bytearray(played)
    struct.pack_into("<384H", stress, files["SAV0.DAT"].start, *full)
    written.write_bytes(stress)
    stress_events = temp / "full.events"
    stress_events.write_text(
        events.read_text()
        + "180000000 key 13 1\n181000000 key 13 0\n187000000 key 32 1\n188000000 key 32 0\n"
        "207000000 key 49 1\n208000000 key 49 0\n220000000 key 57 1\n221000000 key 57 0\n"
    )
    result = temp / "stress.f32"
    run("capacity", written, stress_events, 250, ["--save-copy", result])
    saved = readslot(result.read_bytes(), 1)
    assert saved[2] == 3 and saved[7] == 213 and not any(saved[200:340:4])
    assert saved[110:182] == tuple(full[110:182])
    print("Full 7x5 hold, 35 sales and 24 persistent buoys OK")
    # Restore a boat on the first salvage chest and leave it there. It
    # should receive a single payout across many consecutive frames.
    for stage in (7, 8):
        header = struct.unpack_from("<1024H", image, files[f"L{stage}.PAK"].start)
        boat = list(s)
        boat[6] = stage
        if stage == 7:
            boat[24:26] = header[409:411]
        else:
            # Dock at the third pier, sell a six-credit fish and save.
            boat[24:26] = header[288], header[289] + 115
            boat[200:204] = 1, 0, 0, 1
        boat[4] = crc(boat[5:])
        fixture = bytearray(played)
        struct.pack_into("<384H", fixture, files["SAV0.DAT"].start, *boat)
        written.write_bytes(fixture)
        if stage == 7:
            salvage = run("salvage", written, start, 220)
            digit(salvage, 18, 1, 6)
            digit(salvage, 19, 1, 3)
        else:
            result = temp / "rainline.f32"
            run("rainline", written, stress_events, 250, ["--save-copy", result])
            saved = readslot(result.read_bytes(), 1)
            assert saved[6:8] == (8, 14) and not saved[200]
    print("Wreckwater one-time salvage and Rainline third market OK")
    played[files["SAV0.DAT"].start + 659] ^= 128
    written.write_bytes(played)
    recovered = run("fallback", written, events, 175)
    digit(recovered, 18, 1, 0)
    digit(recovered, 31, 1, 2)
    print("Native Continue and CRC fallback OK")
    events.write_text("110000000 key 49 1\n112000000 key 49 0\n")
    damaged = bytearray(image)
    damaged[files["L1.PAK"].start + 500000] ^= 4
    written.write_bytes(damaged)
    err = run("damaged", written, events, 178)
    assert np.any(err[192:200, 168:440, 0] > 200) and not np.any(err[8:16, 48:120, 1] > 200)
    print("Damaged terrain bank rejected")
    # The starting boat faces east. Drop one astern, pause and resume,
    # let it arm, run over it on the way west and save at the dock.
    buoy = temp / "buoy.events"
    buoy.write_text(
        (here / "harbor.events").read_text().split("233000000")[0]
        + "235000000 mouse 0 0 2\n236000000 mouse 0 0 0\n"
        "240000000 key 27 1\n241000000 key 27 0\n250000000 key 27 1\n251000000 key 27 0\n"
        "285000000 key 65 1\n319000000 key 65 0\n326000000 key 32 1\n327000000 key 32 0\n"
        "340000000 key 57 1\n341000000 key 57 0\n"
    )
    result = temp / "buoy.f32"
    run("buoy", src, buoy, 372, ["--save-copy", result])
    saved = readslot(result.read_bytes(), 0)
    assert saved[8:10] == (4, 1) and saved[43] == 1 and not any(saved[110:182:3])
    assert saved[200:204] == (5, 0, 1, 1)
    print("Armed buoy, self damage, pause, retained cargo and dock save OK")
with wave.open(str(o / "harbor.wav")) as f:
    assert f.getnchannels() == 2 and f.getframerate() == 22050
    dtype = {1: "u1", 2: "<i2"}[f.getsampwidth()]
    a = np.frombuffer(f.readframes(f.getnframes()), dtype).reshape(-1, 2)[6 * 22050 :]
    bounds = np.iinfo(a.dtype)
    print("Native stereo WAV range", a.min(), a.max(), "standard deviation", a.std(axis=0))
    assert a.min() > bounds.min and a.max() < bounds.max
    assert np.all(a.std(axis=0) > (bounds.max - bounds.min) / 128) and not np.array_equal(a[:, 0], a[:, 1])


# Reconstruct the glint map directly from the disk and check every allowed
# affine displacement, including a shift over a tile boundary.
title = files["TITLE.PAK"].start + 2048 + 2 * 65536
backdrop = np.frombuffer(image, "u1", 640 * 400, title).reshape(400, 640)
indices = np.frombuffer(image, "<u2", 960, common + 61952)[::2].reshape(12, 40)
tiles = np.frombuffer(image, "u1", 6 * 256, common + 63872).reshape(6, 16, 16)
glints = tiles[indices].transpose(0, 2, 1, 3).reshape(192, 640)
assert np.count_nonzero(glints) > 1000
for shift in range(-3, 4):
    assert np.all(backdrop[206:398][np.roll(glints, shift, axis=1) != 0] >= 163)
print("Title glints clear foreground at all seven raster offsets")

with tempfile.TemporaryDirectory(dir=o) as folder:
    temp = Path(folder)
    # Open the chart, mark an eastern school, then leave the chart.
    # Its gold bead must move to the edge of the live sailing viewport.
    chart = temp / "chart.events"
    chart.write_text(
        (here / "harbor.events").read_text().split("160800000 key 68")[0]
        + "170000000 key 77 1\n171000000 key 77 0\n"
        "196000000 mouse 491 237 1\n197000000 mouse 0 0 0\n"
        "205000000 key 77 1\n206000000 key 77 0\n"
    )
    marked = run("chart", src, chart, 201)
    assert (marked[208:267, 462:521, 0] > 200).sum() > 300
    assert (marked[22, 30:610, 0] > 200).sum() > 480
    sailing = run("waypoint", src, chart, 225)
    assert (sailing[292:309, 620:637, 0] > 200).sum() > 70
    print("Chart selection and offscreen waypoint OK")

    east = temp / "east.events"
    east.write_text((here / "harbor.events").read_text().split("180800000")[0])

    def capture(name, t, events=east):
        return run(name, src, events, t, ["--save-copy", temp / (name + ".f32")])

    wake = capture("wake", 172)
    foam = capture("foam", 175)
    # Two streams of bright foam move independently of the camera-locked hull.
    for y in (179, 210):
        first, second = (frame[y : y + 26, 236:275, 0] > 70 for frame in (wake, foam))
        assert first.sum() > 40 and second.sum() > 40 and (first ^ second).sum() > 40
    offshore = capture("sail", 274)
    # Anchor ring at the left edge. It must be absent while the pier is visible.
    for frame, visible in ((wake, False), (offshore, True)):
        ring = frame[158:190, 2:34]
        gold = (ring[:, :, 0] > 240) & (ring[:, :, 1] > 190) & (ring[:, :, 2] < 100)
        assert (gold.sum() >= 120) == visible
    first = capture("cast", 188, here / "harbor.events")
    wheel = capture("dial", 193, here / "harbor.events")
    # Sample a complete circumference inside the annulus.
    angles = np.arange(128) * np.pi / 64
    x = np.rint(319.5 + 63 * np.cos(angles)).astype(int)
    y = np.rint(183.5 + 63 * np.sin(angles)).astype(int)
    assert np.count_nonzero(wheel[y, x, 1] > 50) >= 124
    print("Animated wake, harbor visibility and fishing ring OK")

    # Two equal arcs, half a revolution apart, shift after the first hit.
    def arcs(frame):
        samples = frame[y, x]
        green = (samples[:, 0] < 130) & (samples[:, 1] > 220)
        # Fill the small gap where the gold marker covers the ring.
        for k in range(1, 5):
            green |= np.roll(green, k) & np.roll(green, -k)
        assert 24 <= green.sum() <= 30 and (green & ~np.roll(green, 1)).sum() == 2
        assert np.array_equal(green[:64], green[64:])
        return green

    assert not np.any(arcs(first) & arcs(wheel))
    print("Two moving fishing arcs OK")
