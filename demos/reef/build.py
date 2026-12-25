"""Build from the repository's FuryCC backend and the stock FuryDisk profile."""

import hashlib
import zlib
import json
import os
import re
import subprocess
import sys
from importlib.util import find_spec
from pathlib import Path

here = Path(__file__).resolve().parent
root = here.parents[1]
probe = "--probe" in sys.argv
if not probe and "--code" not in sys.argv:
    dependencies = (("PIL", "Pillow"), ("numpy", "NumPy"))
    missing = [name for module, name in dependencies if find_spec(module) is None]
    if missing:
        python = "python" if os.name == "nt" else "python3"
        venv = "build/reef-env/Scripts/python.exe" if os.name == "nt" else "build/reef-env/bin/python"
        sys.exit(
            f"Reef needs {' and '.join(missing)} for asset generation. From the repository root run\n"
            f"  {python} -m venv build/reef-env\n"
            f"  {venv} -m pip install -r demos/reef/requirements.txt\n"
            f"  {venv} demos/reef/build.py"
        )
out = root / ("build/reef/probe" if probe else "build/reef")
out.mkdir(exist_ok=True, parents=True)
sys.path.insert(0, str(root / "sdk"))
import boot
import disk
import furyasm
from compiler import gemini


class Guest(gemini.Module):
    def __init__(self, ir):
        ir = "\n".join(
            sorted(
                ir.splitlines(),
                key=lambda s: (
                    0
                    if s.startswith("@")
                    and ("constant " in s or "global [" in s and "zeroinitializer" not in s)
                    else 1
                ),
            )
        )
        super().__init__(ir)
        self.labels.update({s[:-1]: s[:-1] for s in drivers.splitlines() if re.fullmatch(r"asm_\w+:", s)})

        # Resolve Clang's constant array subscripts before splitting IR operands.
        def address(m):
            return str(self.address[m[2]] + self.size(m[1]) * int(m[3]))

        for _, _, body in self.functions.values():
            for i, s in enumerate(body):
                s = re.sub(r"getelementptr [a-z ]*\((i8), ptr (@[\w.]+), i16 (-?\d+)\)", address, s)
                body[i] = re.sub(
                    r"getelementptr [a-z ]*\(\[\d+ x (\w+)\], ptr (@[\w.]+), i16 0, i16 (-?\d+)\)",
                    address,
                    s,
                )
        self.strings.clear()


def compile_game(source):
    (out / "fm_registers.h").write_text(
        "".join(
            f"#define FM_{k} {v - 0xF20000}u\n" for k, v in furyasm.regs.items() if 0xF20000 <= v < 0xF20600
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

    mod = Guest(lowering.normalize(ir.replace("[ undef,", "[ 0,").replace("icmp samesign ", "icmp ")))
    asm = lowering.compact(mod.emit().split(".section DRAM")[0]) + drivers
    asm = re.sub(r"(\[r[046]\]),0\n", r"\1\n", asm)
    asm = re.sub(r"jmp (\w+)\n\1:", r"\1:", asm)
    asm = re.sub(r"(st (r\d+),(\[r6\](?:,\d+)?))\nld \2,\3\n", r"\1\n", asm)
    path = out / "game.asm"
    path.write_text(asm)
    sections, syms = furyasm.assemble(path)
    code = sections["PRAM"]
    print("PRAM", len(code), "near end", len(mod.data))
    assert len(mod.data) <= 16384
    (out / "addresses.json").write_text(json.dumps(mod.address, indent=2))
    data = mod.data[1024:]
    end = (len(data.rstrip(b"\0")) + 1) & ~1
    parts = [("PRAM", 0, code)]
    if end:
        parts.append(("DRAM", 1024, data[:end]))
    if len(data) > end:
        parts.append(("DRAM", 1024 + end, len(data) - end))
    return boot.pack_segments(parts)


drivers = (here / "drivers.asm").read_text()
if not probe:
    if "--code" not in sys.argv:
        import details

        (out / "dial.bin").write_bytes(details.dial()[1])
    drivers += '\ndial_indices:\n.incbin "dial.bin"\n'
else:
    drivers += "\ndial_indices:\n.word 0\n"
exe = compile_game("probe.c" if probe else "game.c")
(out / "BOOT.EXE").write_bytes(exe)
if not probe and "--code" not in sys.argv:
    import assets

    assets.generate(out)
names = ["SAV0.DAT", "SAV1.DAT", "SCORE.DAT"]
for name in names:
    (out / name).write_bytes(bytes(2048))
if not probe:
    names = ["COMMON.PAK", "TITLE.PAK"] + [f"L{i}.PAK" for i in range(1, 6)] + names
image = disk.build(exe, [], set(), [f"{n}={out / n}" for n in names])
path = out / "Probe.f32" if probe else out.parent / "Reef.f32"
if path.exists() and not probe:
    old = path.read_bytes()
    if old != image:
        # Avoid replacing a player's campaign on rebuild.
        for key, entry in disk.catalog(old).items():
            if key.endswith(".DAT") and any(old[entry.start : entry.start + entry.size]):
                sys.exit(f"Keep the played image outside build/ before rebuilding {path}")

report = {"sha256": hashlib.sha256(image).hexdigest(), "boot": boot.inspect_exe(exe)}
pos = 200
for name in names:
    data = (out / name).read_bytes()
    assert disk.catalog(image)[name].start == pos * 512
    if name.endswith(".PAK"):
        expected = {"COMMON.PAK": 128, "TITLE.PAK": 772}.get(name, 1284)
        assert len(data) == 512 * expected
    assert image[pos * 512 : pos * 512 + len(data)] == data
    report[name] = dict(sector=pos, bytes=len(data), crc=zlib.crc32(data))
    pos += 4 * disk.cluster_count(len(data))
report["free_sectors"] = 65536 - pos
(out / "disk_budget.json").write_text(json.dumps(report, indent=2))
path.write_bytes(image)
path.with_suffix(".f32.sha256").write_text(report["sha256"] + "  " + path.name + "\n")
print(path, len(exe), report["sha256"])
