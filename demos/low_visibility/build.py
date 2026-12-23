"""LOW VISIBILITY. Reuse Reef's Clang IR lowering and the native SDK."""

from pathlib import Path
import binascii, hashlib, json, os, re, subprocess, sys, textwrap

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
import boot, disk, furyasm, furyaudio, generate
from compiler import gemini
from prism3d.assets import letters, rgb


class Guest(gemini.Module):
    def global_var(self, line):
        if len(self.data) == 1024:
            self.data.extend(bytes(16384 - 1024))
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


def compile_game(source):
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
    sections, syms = furyasm.assemble(path)
    code = sections["PRAM"]
    print("PRAM", len(code), "near end", len(mod.data))
    assert len(mod.data) <= 32768
    (out / "addresses.json").write_text(json.dumps(mod.address, indent=2))
    data = mod.data[16384:]
    end = (len(data.rstrip(b"\0")) + 1) & ~1
    parts = [("PRAM", 0, code)]
    if end:
        parts.append(("DRAM", 16384, data[:end]))
    if len(data) > end:
        parts.append(("DRAM", 16384 + end, len(data) - end))
    return boot.pack_segments(parts)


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


bayer = (0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5)


def fog(s, d):
    band, m = divmod(d, 16)
    q, r = divmod(m * (15 - band) + 10 * band, 15)
    return q + (r * 16 > (s % 16) * 15 + 7)


def skyline():
    # Two low-contrast ridgelines wrap over one turn. The scope is packed
    # to the right of the copied window, in the last 64 columns.
    import random

    rng = random.Random(2719)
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
        "AIR.IMG": field(),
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
    files["SKY.IMG"] = skyline()
    for i in range(2):
        files[f"SAVE{i}.DAT"] = bytes(512)
    raw = []
    for name, data in files.items():
        (out / name).write_bytes(data)
        raw.append(f"{name}={out / name}")
    cat = disk.catalog(
        disk.build(boot.pack_segments([("PRAM", 0, bytes(512))]), [], set(), raw)
    )
    ids = (
        list(files)[:4]
        + [f"R{i:02}.PCM" for i in range(1, 25)]
        + [f"S{i}.SEC" for i in range(len(sectors.maps))]
    )
    header = f"#define SKY {cat['SKY.IMG'].start // 512}\n"
    header += array("palette", palette) + array(
        "lba", [cat[n].start // 512 if n in cat else 0 for n in ids]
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
    for name, items, width in [("record", logs, 44), ("caption", radio, 48)]:
        header += "const char *" + name + "(int i){\n"
        for number, s in enumerate(items, 1):
            lines = textwrap.wrap(s.upper().replace("’", "'"), width)
            header += f'if(i=={number})return "' + "\\n".join(lines) + '";\n'
        header += 'return "";}\n'
    (out / "resources.h").write_text(header + f"#define COUNT {len(sectors.maps)}\n")
    global drivers
    shared = (here.parent / "reef/drivers.asm").read_text()
    drivers = (
        "\n"
        + shared[: shared.index("; UI map")]
        + shared[shared.index("asm_stream:") : shared.index("asm_icon:")]
    )
    drivers += (here / "display.asm").read_text()
    for name in ["layout", "math", "raster"]:
        drivers += f'\n.include "{lib.as_posix()}/{name}.asm"\n'
    drivers += '\n.include "kernels.inc"\n'
    import models

    drivers += models.source()
    exe = compile_game("game.c")
    (out / "BOOT.EXE").write_bytes(exe)
    image = disk.build(exe, [], set(), raw)
    actual = disk.catalog(image)
    assert all(actual[n].start == cat[n].start for n in files)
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
            },
            indent=2,
        )
    )
    checksum = hashlib.sha256(image).hexdigest()
    (out.parent / "LOWVIS.f32.sha256").write_text(f"{checksum}  build/LOWVIS.f32\n")
    print(checksum, path)


if __name__ == "__main__":
    build()
