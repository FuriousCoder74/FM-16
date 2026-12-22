"""Disposable checkpoint with the reef shark across a wide island."""

import binascii
import json
from pathlib import Path
import struct

build = Path(__file__).resolve().parents[2] / "build"
o = build / "reef"
disk = bytearray((build / "Reef.f32").read_bytes())
save = [0] * 384
save[:7] = [0x5246, 1, 1, 768, 0, 1, 1]
save[8] = 5
# The island at (944,240) blocks the direct path in both directions.
save[24:26] = [1150, 240]
save[31:35] = [6, 730, 240, 1]
save[4] = binascii.crc_hqx(struct.pack(">379H", *save[5:]), 65535)
offset = json.loads((o / "disk_budget.json").read_text())["SAV0.DAT"]["sector"] * 512
struct.pack_into("<384H", disk, offset, *save)
(o / "detour.f32").write_bytes(disk)
