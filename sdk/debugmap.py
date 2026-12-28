"""Host-only source records collected in FuryASM's resolving pass."""

import hashlib
import json
import os
from pathlib import Path

from contract import contract_digest


def identity(data):
    # Same stable 64-bit FNV-1a identifier as Machine::stateHash.
    value = 14695981039346656037
    for byte in data:
        value = ((value ^ byte) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{value:016x}"


class DebugMap:
    def __init__(self, main):
        self.root = main.resolve().parent
        self.files = {}
        self.sources = []
        self.lines = []
        self.symbols = []

    def source(self, path, text):
        if path not in self.files:
            index = len(self.files)
            self.files[path] = (index, text.splitlines())
            name = Path(os.path.relpath(path, self.root)).as_posix()
            self.sources.append(
                dict(id=index, path=name, sha256=hashlib.sha256(text.encode()).hexdigest())
            )

    def location(self, where, section, pc):
        path, line = where.rsplit(":", 1)
        index, lines = self.files[Path(path)]
        text = lines[int(line) - 1]
        self.here = dict(
            region=section,
            address=pc,
            source=index,
            line=int(line),
            column=len(text) - len(text.lstrip()) + 1,
            text=text,
        )

    def label(self, name):
        self.symbols.append(dict(name=name, kind="data", **self.here))
        text = self.here["text"]
        rest = text.partition(":")[2].lstrip()
        self.here["column"] = len(text) - len(rest) + 1

    def constant(self, name, value):
        if 0 <= value < 1 << 32:
            self.symbols.append(dict(name=name, kind="constant", **{**self.here, "address": value}))

    def emit(self, length, instruction):
        if length:
            kind = "code" if instruction and self.here["region"] == "PRAM" else "data"
            self.lines.append(dict(bytes=length, kind=kind, **self.here))

    def serialize(self, exe, info, rom):
        code = {row["address"] for row in self.lines if row["kind"] == "code"}
        for symbol in self.symbols:
            if symbol["kind"] == "data" and symbol["address"] in code:
                symbol["kind"] = "code"
        firmware = ""
        if rom:
            with rom.open("rb") as stream:
                raw = stream.read(32769)
            if len(raw) > 32768:
                raise ValueError("oversized ROM")
            firmware = identity(raw.ljust(32768, b"\0"))
        data = dict(
            schema="fm16-debug-map-v1",
            contract=contract_digest(),
            boot_id=identity(exe),
            rom_id=firmware,
            entry_pc=info["entry"],
            sources=self.sources,
            segments=info["segments"],
            symbols=self.symbols,
            lines=self.lines,
        )
        return (json.dumps(data, ensure_ascii=False, indent=2) + "\n").encode()
