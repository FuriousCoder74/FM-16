"""Static controls and a single-tasking runtime for FuryASM programs."""

from dataclasses import dataclass
from itertools import chain
from pathlib import Path
from struct import pack
from tempfile import TemporaryDirectory
from typing import Union

import boot
import furyasm

from .art import COLORS, FACE, GOLD, TEAL, glyphs, rgb565

HERE = Path(__file__).resolve().parent


@dataclass(frozen=True)
class Button:
    x: int
    y: int
    w: int
    h: int
    key: Union[int, str]
    label: str
    face: int = FACE


def button_tables(groups):
    """Produce aligned descriptors followed by counted, printable ASCII labels."""
    tables = [".section DRAM", ".org 0x106400"]
    strings = []
    for name, buttons in groups.items():
        if not name.isascii() or not name.isidentifier() or not buttons:
            raise ValueError("expected a named, nonempty button group")
        tables.append(name + ":")
        keys = set()
        for i, b in enumerate(buttons):
            if any(type(v) is not int for v in (b.x, b.y, b.w, b.h)):
                raise ValueError(f"{name}: expected integer coordinates")
            code = ord(b.key) if isinstance(b.key, str) and len(b.key) == 1 else b.key
            if type(code) is not int or not 1 <= code < 480 or code == 9 or code in keys:
                raise ValueError(f"{name}: invalid, reserved or duplicate key {code}")
            keys.add(code)
            if (
                b.face not in (FACE, TEAL, GOLD)
                or not b.label
                or not all(32 <= ord(c) <= 126 for c in b.label)
            ):
                raise ValueError(f"{name}: unsupported label or face")
            if not (
                0 <= b.x <= 640 - b.w
                and 0 <= b.y <= 400 - b.h
                and b.w >= 6 * len(b.label) + 6
                and b.h >= 14
            ):
                raise ValueError(f"{name}: control or label out of bounds")
            for other in buttons[:i]:
                if (
                    b.x < other.x + other.w
                    and other.x < b.x + b.w
                    and b.y < other.y + other.h
                    and other.y < b.y + b.h
                ):
                    raise ValueError(f"{name}: overlapping buttons")
            label = f"{name}_text_{i}"
            tables.append(
                f".word {code},{b.x},{b.y},{b.w},{b.h},{b.face},{label}&65535,{len(b.label)}"
            )
            strings.append(f"{label}: .byte " + ",".join(str(ord(c)) for c in b.label))
        tables.append(".word 0")
    return tables + strings


def descriptors(banks):
    """Allocate scanlines and tile descriptors. Each bank reserves [start, end) in VRAM."""
    table = bytearray().join(pack("<I", y * 640) for y in range(400))
    names = "ink blue face light edge paper white teal ice gold red sky mint orange green lilac"
    constants = [f".equ {name}_color,{index}" for index, name in enumerate(names.split(), 65)]
    blocks = []
    for start, end, tiles in banks:
        block = bytearray()
        for name, tile in tiles:
            if not (0 < tile.w <= 640 and 0 < tile.h <= 400 and len(tile.data) == tile.w * tile.h):
                raise ValueError(f"invalid tile {name}")
            constants.append(f".equ {name},{0x2000+len(table)}")
            table.extend(pack("<IHH", start + len(block), tile.w, tile.h))
            block.extend(tile.data)
        if start + len(block) > end or len(table) > 0x1800:
            raise ValueError("tile atlas or descriptor overflow")
        blocks.append(block)
    return table, constants, blocks


def assemble(source, constants, groups, *, standalone=False):
    lines = list(constants)
    if standalone:
        lines.append(f".include {str(HERE / 'standalone.inc')!r}")
    lines.extend(
        f".include {str(path.resolve())!r}"
        for path in [source, HERE / "canvas.inc", HERE / "widgets.inc"]
    )
    lines.extend(button_tables(groups))
    with TemporaryDirectory() as tmp:
        path = Path(tmp) / "app.asm"
        path.write_text("\n".join(lines) + "\n", encoding="utf-8")
        code = furyasm.assemble(path)[0]
    if len(code["DRAM"]) > 0x6800:
        raise ValueError("widget data overlaps the command list")
    return code


def application(source, groups, tiles=()):
    """Return a self-contained FM16 v2 executable. No desktop or ROM extension required."""
    table, constants, (atlas,) = descriptors([(0xC0000, 0xF0000, chain(glyphs(), tiles))])
    code = assemble(source, constants, groups, standalone=True)
    data = code["DRAM"]
    if any(data[:0x6000]) or any(code[k] for k in code if k not in ("PRAM", "DRAM")):
        raise ValueError("place standalone literals at DRAM 0x106000..0x1063FF")
    palette = pack("<16H", *map(rgb565, COLORS))
    return boot.pack_segments(
        [
            ("PRAM", 0, code["PRAM"]),
            ("DRAM", 0, bytes(256)),
            ("DRAM", 0x1000 + 65 * 2, palette),
            ("DRAM", 0x2000, table),
            ("DRAM", 0x6000, data[0x6000:]),
            ("VRAM", 0xC0000, atlas),
        ],
        stack=0x13F000,
        version=2,
    )
