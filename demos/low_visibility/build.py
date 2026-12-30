"""LOW VISIBILITY. Reuse Reef's Clang IR lowering and the native SDK."""

import binascii
import hashlib
import json
import os
import re
import struct
import subprocess
import sys
import textwrap
from pathlib import Path

here = Path(__file__).resolve().parent
root = here.parents[1]
out = root / "build/lowvis"
out.mkdir(parents=True, exist_ok=True)
lib = root / "sdk/prism3d"
sys.path[:0] = [
    str(root / "sdk"),
    str(lib),
    str(here.parent / "reef"),
    str(here.parent),
]
import boot
import disk
import furyasm
import furyaudio
import generate
from compiler import gemini
from prism3d.assets import letters, rgb


# Two page-specific list prefixes in Prism bank zero. The skyline supplies
# rows 33..80. Each remaining flat band costs one FILL and no source reads.
# Reserve 7200 bytes for the HUD above the expanding 3D list.
# Both must fit below the C globals and frame stacks.
LIST_STRIDE = 20480
DATA_BASE = 20480
HUD_BASE = DATA_BASE - 7200


class Guest(gemini.Module):
    data_base = DATA_BASE

    def global_var(self, line):
        if len(self.data) == 1024:
            self.data.extend(bytes(self.data_base - 1024))
        super().global_var(line)

    def __init__(self, ir):
        ir = "\n".join(
            sorted(
                ir.splitlines(),
                key=lambda s: (
                    0
                    if s.startswith("@")
                    and (
                        "constant " in s
                        or "global [" in s
                        and "zeroinitializer" not in s
                    )
                    else 1
                ),
            )
        )
        super().__init__(ir)
        self.labels.update(
            {
                s[:-1]: s[:-1]
                for s in drivers.splitlines()
                if re.fullmatch(r"asm_\w+:", s)
            }
        )

        # Resolve Clang's constant array subscripts before splitting IR operands.
        def address(m):
            return str(self.address[m[2]] + self.size(m[1]) * int(m[3]))

        for _, _, body in self.functions.values():
            for i, s in enumerate(body):
                s = re.sub(
                    r"getelementptr [a-z ]*\((i8), ptr (@[\w.]+), i16 (-?\d+)\)",
                    address,
                    s,
                )
                body[i] = re.sub(
                    r"getelementptr [a-z ]*\(\[\d+ x (\w+)\], ptr (@[\w.]+), i16 0, i16 (-?\d+)\)",
                    address,
                    s,
                )
        self.strings.clear()


def compile_game(source, preload=(), *, meshes=None):
    (out / "fm_registers.h").write_text(
        "".join(
            f"#define FM_{k} {v - 0xF20000}u\n"
            for k, v in furyasm.regs.items()
            if 0xF20000 <= v < 0xF20600
        )
    )
    ir = subprocess.check_output(
        [
            os.getenv("CLANG", "clang"),
            "-target",
            "msp430-none-elf",
            "-std=c17",
            "-ffreestanding",
            "-nostdinc",
            "-fno-builtin",
            "-fno-discard-value-names",
            "-fno-vectorize",
            "-fno-slp-vectorize",
            "-fno-unroll-loops",
            "-fno-inline",
            # Keep switch edges explicit. Some Clang builds otherwise emit
            # constant tables of string pointers unsupported by FuryCC.
            "-fno-jump-tables",
            "-O1",
            "-I",
            out,
            "-I",
            root / "sdk/compiler",
            "-S",
            "-emit-llvm",
            here / source,
            "-o",
            "-",
        ],
        text=True,
    )
    (out / "game.ll").write_text(ir)
    import lowering

    mod = Guest(
        lowering.normalize(
            ir.replace("[ undef,", "[ 0,").replace("icmp samesign ", "icmp ")
        )
    )
    asm = lowering.compact(mod.emit().split(".section DRAM")[0]) + drivers
    asm = re.sub(r"(\[r[046]\]),0\n", r"\1\n", asm)
    asm = re.sub(r"jmp (\w+)\n\1:", r"\1:", asm)
    asm = re.sub(r"(st (r\d+),(\[r6\](?:,\d+)?))\nld \2,\3\n", r"\1\n", asm)
    path = out / "game.asm"
    path.write_text(asm)
    sections, _ = furyasm.assemble(path)
    code = sections["PRAM"]
    assert len(code) <= 65536, "code and effects must fit below the mesh bank"
    print("PRAM", len(code), "near end", len(mod.data))
    assert len(mod.data) <= 32768
    (out / "addresses.json").write_text(json.dumps(mod.address, indent=2))
    data = mod.data[mod.data_base:]
    end = (len(data.rstrip(b"\0")) + 1) & ~1
    parts = [("PRAM", 0, code)]
    if meshes is not None:
        parts.append(("PRAM", 65536, meshes))
    if end:
        parts.append(("DRAM", mod.data_base, data[:end]))
    if len(data) > end:
        parts.append(("DRAM", mod.data_base + end, len(data) - end))
    return boot.pack_segments(parts + list(preload), version=2 if preload or meshes is not None else 1)


def field():
    # Encoded gradient only. All landmarks and relief drawn by guest.
    return bytes(
        (
            max(0, 14 - (y - 76) // 5) * 16 + 2
            if y >= 76
            else (min(15, 3 + y // 6) * 16 + 13)
        )
        for y in range(150)
        for x in range(320)
    )


def field_commands(page):
    pixels = field()
    commands = bytearray()
    for start, stop in ((0, 33), (81, 150)):
        y = start
        while y < stop:
            ink = pixels[y * 320]
            end = y + 1
            while end < stop and pixels[end * 320] == ink:
                end += 1
            commands += struct.pack(
                "<10H", 1, 10, y * 320, page, 320, end - y, 320, ink, 0, 0
            )
            y = end
    return bytes(commands)


bayer = (0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5)


def fog(s, d):
    band, m = divmod(d, 16)
    q, r = divmod(m * (15 - band) + 10 * band, 15)
    return q + (r * 16 > (s % 16) * 15 + 7)


def skyline(sector):
    # Two low-contrast ridgelines wrap over one turn. The scope is packed
    # to the right of the copied window, in the last 64 columns.
    import random

    rng = random.Random(2719 + sector)
    a = bytearray(65536)
    for layer, (lo, hi, stride) in enumerate([(7, 29, 44), (2, 17, 32)]):
        heights = [rng.randrange(lo, hi) for _ in range(704 // stride)]
        heights.append(heights[0])
        for x in range(704):
            i, t = divmod(x, stride)
            h = (
                heights[i] * (stride - t) + heights[i + 1] * t
            ) // stride + rng.randrange(2)
            for y in range(43 - h, 48):
                a[1024 * y + x] = (min(15, 13 - layer * 2 + max(0, y - 44)) << 4) + 4

    # Distant silhouettes are encoded before the Prism fog pass. Keep
    # the same azimuth across the wrap and leave the scope rows untouched.
    def block(x, y, w, h, depth=9):
        for v in range(max(0, y), min(48, y + h)):
            for u in range(x, x + w):
                a[v * 1024 + u % 704] = depth * 16 + 3

    for x in range(32, 704, 88):
        y = rng.randrange(6, 21)
        if sector == 1:  # refinery stacks and pipe bridges
            block(x, y, 6, 42 - y)
            block(x - 1, y, 8, 2, 7)
            block(x, 26, 44, 3)
            block(x + 38, 19, 7, 23)
        elif sector == 2:  # broken hulls
            for j in range(12):
                block(x + j * 3, y + 9 + j // 2, 3, 12)
            block(x + 6, y, 2, 15)
        elif sector == 3:  # pump gantries
            for dx in (0, 23):
                block(x + dx, y, 3, 42 - y)
            block(x - 5, y, 36, 3)
            block(x + 11, y, 1, 10)
        elif sector in (4, 7):  # receiver lattice and dishes
            block(x, y, 2, 42 - y, 7)
            for j in range(12):
                block(x - j, y + j * 2, 1, 2)
                block(x + j, y + j * 2, 1, 2)
                if sector == 7:
                    block(x + j - 5, y - 1 - (j - 6) ** 2 // 8, 1, 3, 6)
        elif sector == 6:  # crenellated outer wall
            block(x, 23, 88, 19)
            block(x, y, 18, 30 - y, 7)
            for j in range(0, 18, 5):
                block(x + j, y - 3, 3, 3, 7)
    if sector == 5:
        for i in range(48 * 1024):
            if a[i]:
                a[i] = 14 * 16 + 6
    air = field()
    for y in range(48):
        for x in range(704):
            if not a[y * 1024 + x]:
                a[y * 1024 + x] = air[320 * (33 + y)]
        a[y * 1024 + 704 : y * 1024 + 1024] = a[y * 1024 : y * 1024 + 320]
    for y in range(45):
        for x in range(49):
            d = (x - 24) ** 2 + (y - 22) ** 2
            ink = 20
            if 96 <= d <= 115 or 398 <= d <= 440:
                ink = 22
            if d <= 450 and (x == 24 or y == 22):
                ink = 21
            if d <= 450 and (x == 24 or y == 22) and d > 300:
                ink = 17
            a[48 * 1024 + (y // 15) * 64 + x + (y % 15) * 1024] = ink
    return a


def atlas():
    letters.update(
        {
            "'": "0000030000",
            ",": "0040300000",
            ":": "0036360000",
            "%": "6313086463",
            "?": "0201510906",
            "+": "08083e0808",
        }
    )
    data = bytearray(65536)
    for c in range(32, 96):
        bits = bytes.fromhex(letters.get(chr(c), letters[" "]))
        for i, ink in enumerate([16, 17, 18, 19]):
            for y in range(7):
                for x, b in enumerate(bits):
                    if b >> y & 1:
                        data[i * 8192 + c * 64 + y * 8 + x] = ink
                        if i == 1:
                            for j in range(4):
                                data[
                                    32768
                                    + c * 256
                                    + (y * 2 + j // 2) * 16
                                    + x * 2
                                    + j % 2
                                ] = ink
    return data


def weather():
    """Two transparent, seamless 256 x 128 precipitation layers."""
    import random

    rng = random.Random(415)
    pixels = bytearray(65536)
    for cloud in range(2):
        for _ in range(85 if cloud else 39):
            x, y = rng.randrange(256), rng.randrange(128)
            ink = rng.randrange(10, 16)
            for j in range(rng.choice([1, 1, 1, 2]) if cloud else rng.randrange(3, 8)):
                offset = cloud * 32768 + ((y + j) & 127) * 256
                pixels[offset + ((x - j // 3) & 255)] = ink
    return pixels


def patches(texture):
    """Trim the empty border of each 32 x 16 weather cell."""
    result = []
    for y in range(0, 128, 16):
        for x in range(0, 256, 32):
            points = [
                (u, v)
                for v in range(y, y + 16)
                for u in range(x, x + 32)
                if texture[v * 256 + u]
            ]
            if points:
                xs, ys = zip(*points)
                result.extend(
                    (min(xs), min(ys), max(xs) - min(xs) + 1, max(ys) - min(ys) + 1)
                )
    return result


def voice(i):
    wav = here / f"raw_audio/R{i:02}.wav"
    if not wav.exists():
        print("Missing", wav)
        return b""
    raw = wav.read_bytes()
    tag = hashlib.sha256(raw + (root / "sdk/furyaudio.py").read_bytes()).hexdigest()
    cache = out / tag
    if not cache.exists():
        samples, rate = furyaudio.decode(raw)
        # Twice the input rate selects SDK anti-aliasing for half-rate PCM.
        cache.write_bytes(furyaudio.convert(samples, rate * 2))
    return cache.read_bytes()


def array(name, a):
    return "const unsigned " + name + "[]={" + ",".join(map(str, a)) + "};\n"


def build():
    import sectors

    generate.generate(out)
    palette = [rgb(*([14 + 15 * i] * 3)) for i in range(16)] + [
        0xFF06,
        0x465F,
        0xDEDB,
        0x7412,
        0x0862,
        0x2146,
        0x13D4,
    ]
    files = {
        "FIELD1.CMD": field_commands(1),
        "BAYER.IMG": bytes(
            bayer[y % 4 * 4 + x % 4] for y in range(150) for x in range(320)
        ),
        "FOG.LUT": bytes(fog(s, d) for s in range(256) for d in range(256)),
        "TYPE.IMG": atlas(),
    }
    for i in range(1, 25):
        pcm = voice(i)
        if pcm:
            assert len(pcm) < 65536
            files[f"R{i:02}.PCM"] = pcm
    for i, sec in enumerate(sectors.maps):
        files[f"S{i}.SEC"] = sectors.pack(sec, i)
        files[f"H{i}.IMG"] = skyline(i)
    for i in range(2):
        files[f"SAVE{i}.DAT"] = bytes(512)
    static = list(files)[:4]
    prefix = len(files["FIELD1.CMD"])
    assert prefix == len(field_commands(2)) and prefix + DATA_BASE - 2048 <= LIST_STRIDE
    assert LIST_STRIDE * 2 <= 65536
    storm = bytes(weather())
    (out / "weather.bin").write_bytes(storm)
    preload = [
        ("VRAM", 0, files["FIELD1.CMD"]),
        ("VRAM", LIST_STRIDE, field_commands(2)),
        ("VRAM", 3 * 65536, storm),
        ("VRAM", 4 * 65536, files["BAYER.IMG"]),
        ("VRAM", 5 * 65536, files["TYPE.IMG"]),
        ("LUT", 0, files["FOG.LUT"]),
    ]
    raw = []
    for name, data in files.items():
        (out / name).write_bytes(data)
        if name not in static:
            raw.append(f"{name}={out / name}")
    # Preserve voice IDs 4..27 and sector IDs 28..35.
    ids = (
        static
        + [f"R{i:02}.PCM" for i in range(1, 25)]
        + [f"S{i}.SEC" for i in range(len(sectors.maps))]
    )
    rain = patches(storm[:32768])
    snow = patches(storm[32768:])
    header = array("palette", palette)
    header += array("patches", rain + snow)
    header += (
        f"#define RAIN_END {len(rain)}\n#define SNOW_END {len(rain) + len(snow)}\n"
    )
    header += array("sizes", [len(files.get(n, b"")) % 65536 for n in ids])

    # The native CRC routine consumes little-endian words high bit first.
    def crc(data):
        return binascii.crc_hqx(
            b"".join(data[j : j + 2][::-1] for j in range(0, len(data), 2)), 65535
        )

    header += array(
        "sector_crc", [crc(files[f"S{i}.SEC"]) for i in range(len(sectors.maps))]
    )
    header += array("goal_count", [len(m[1]) for m in sectors.maps])
    text = json.loads((here / "transmissions.json").read_text(encoding="utf-8"))
    logs = [text[f"A{i:02}"] for i in range(1, 16)]
    radio = [text[f"R{i:02}"] for i in range(1, 25)]
    record_bytes = 1
    for name, items, width in [("record", logs, 44), ("caption", radio, 48)]:
        header += "const char *" + name + "(int i){\n"
        for number, s in enumerate(items, 1):
            lines = textwrap.wrap(s.upper().replace("’", "'"), width)
            if name == "record":
                record_bytes = max(record_bytes, len("\n".join(lines).encode("ascii")) + 1)
            header += f'if(i=={number})return "' + "\\n".join(lines) + '";\n'
        header += 'return "";}\n'
    header += f"#define RECORD_BYTES {record_bytes}\n"
    header += f"#define COUNT {len(sectors.maps)}\n"
    global drivers
    shared = (here.parent / "reef/drivers.asm").read_text()
    drivers = (
        "\n"
        + shared[: shared.index("; UI map")]
        + shared[shared.index("asm_stream:") : shared.index("asm_icon:")]
    )
    drivers += f".equ FIELD_BYTES,{prefix}\n.equ LIST_STRIDE,{LIST_STRIDE}\n"
    drivers += f".equ HUD_BASE,{HUD_BASE}\n.equ HUD_END,{DATA_BASE}\n"
    drivers += (here / "display.asm").read_text()
    drivers += (here / "solid.asm").read_text()
    for name in ["layout", "math", "raster", "geometry"]:
        drivers += f'\n.include "{lib.as_posix()}/{name}.asm"\n'
    drivers += '\n.include "kernels.inc"\n'
    import models
    import solids

    drivers += models.source()
    # Assemble bank-relative pointers so LPM can keep R7 fixed at one.
    mesh_source = out / "meshes.asm"
    mesh_source.write_text(".section PRAM\n" + solids.solids())
    sections, symbols = furyasm.assemble(mesh_source)
    meshes = sections["PRAM"]
    assert symbols["SOLID_TABLE"] == 0 and len(meshes) <= 65536
    (out / "meshes.bin").write_bytes(meshes)
    print("PRAM mesh bank", len(meshes))
    exe = boot.pack_segments([("PRAM", 0, bytes(512))] + preload, version=2)
    for attempt in range(3):
        cat = disk.catalog(disk.build(exe, [], set(), raw))
        layout = array("lba", [cat[n].start // 512 if n in cat else 0 for n in ids])
        layout += array(
            "horizon", [cat[f"H{i}.IMG"].start // 512 for i in range(len(sectors.maps))]
        )
        (out / "resources.h").write_text(header + layout)
        exe = compile_game("game.c", preload, meshes=meshes)
        image = disk.build(exe, [], set(), raw)
        actual = disk.catalog(image)
        if all(actual[n].start == cat[n].start for n in cat):
            break
    else:
        raise ValueError("unstable LOWVIS disk layout")
    (out / "BOOT.EXE").write_bytes(exe)
    path = out.parent / "LOWVIS.f32"
    if path.exists():
        old = path.read_bytes()
        for n, e in disk.catalog(old).items():
            if n.endswith(".DAT") and any(old[e.start : e.start + e.size]):
                raise SystemExit("Preserve played disk outside build before rebuilding")
    path.write_bytes(image)
    (out / "manifest.json").write_text(
        json.dumps(
            {
                n: [cat[n].start // 512, len(d), hashlib.sha256(d).hexdigest()]
                for n, d in files.items()
                if n not in static
            },
            indent=2,
        )
    )
    checksum = hashlib.sha256(image).hexdigest()
    (out.parent / "LOWVIS.f32.sha256").write_text(f"{checksum}  build/LOWVIS.f32\n")
    print(checksum, path)


if __name__ == "__main__":
    build()
