"""Build Hostile System using the same near ABI and backend as LOW VISIBILITY."""

import struct
import re
import hashlib
import json
import sys
from pathlib import Path

here = Path(__file__).resolve().parent
root = here.parents[1]
out = root / "build/hostile"
out.mkdir(parents=True, exist_ok=True)
sys.path[:0] = [str(here.parent), str(root / "sdk")]
from low_visibility import build as native
from furyspeak import voice
import art
import rooms
import boot
import disk
import furyasm
import clovertracker
import cloverpatch
from cloverseq import Score


class Guest(native.Guest):
    def __init__(self, ir):
        ir = re.sub(r"range[(][^)]*[)] ", "", ir)

        # Reef compares word registers. Byte selectors are zero extended and
        # the only switch literals in the text parser are positive ASCII.
        def widen(m):
            assert "i8 -" not in m[0]
            return m[0].replace("i8 ", "i16 ")

        super().__init__(re.sub(r"switch i8 [^\]]+\]", widen, ir))


native.Guest = Guest


def array(name, cells):
    return "static const unsigned " + name + "[]={" + ",".join(map(str, cells)) + "};\n"


def compile_track(name, preview=False):
    # Each tracker file holds at most eight bars. Advance through each END
    # delta before the next part, including silence after the last release.
    menu = name == "MenuMusic"
    score = Score()
    if not preview:
        score.emit(0, 7, 0, 65535)
    time = workspace = 0
    patches = bpm = None
    for part in [""] if menu else ["A", "B"]:
        path = here / "music" / (name + part + ".clover")
        song = json.loads(path.read_text())
        seq, voices, frames = clovertracker.compile_song(song)
        assert not clovertracker.bank(song), f"{path}: use synthesized voices"
        if not menu:
            assert (
                song["bpm"] > 130 and not song["voices"][2]["fx"]
            ), "Use a dry, fast lead"
            assert bpm is None or bpm == song["bpm"], "Match A/B tempos"
            bpm = song["bpm"]
            assert patches is None or patches[:3] == voices[:3], "Match A/B instruments"
        patches = voices
        workspace = max(workspace, clovertracker.budget(song, seq) - len(seq))
        end = time + frames
        for delta, op, channel, value in struct.iter_unpack("<IBBH", seq):
            time += delta
            if not op:
                break
            if not menu:
                assert channel < 3 and op in (1, 2), "Use bass, drums and optional lead"
                if channel == 2 and not preview:
                    # Allocated notes skip reserved voices, even for note-off.
                    op += 8
            score.emit(time, op, channel, value)
        assert time == end
    if not preview:
        score.emit(time, 8)
    score.emit(time, 0)
    return score.data, patches, time, workspace


def soundtrack():
    data, offsets, words = bytearray(), [], []
    workspace = 0
    for name in ["MenuMusic"] + [sector.title() for sector in rooms.sectors]:
        seq, patches, frames, size = compile_track(name)
        offsets.append(len(data))
        data.extend(seq)
        workspace = max(workspace, size)
        for patch in patches[: 4 if name == "MenuMusic" else 3]:
            fields = cloverpatch.decode(patch)["registers"]
            words.extend(
                struct.unpack(
                    "<41H", patch[:46].ljust(46, b"\0") + cloverpatch.extension(fields)
                )
            )
        print(name, frames, "frames per loop,", len(seq), "bytes")
    assert (len(data) + 511) // 512 * 512 + workspace <= 65536, "Score bank overflow"
    return bytes(data), array("patches", words) + array("scores", offsets)


def build():
    assets, header = art.resources()
    rooms.check_campaign()
    score, instruments = soundtrack()
    assets["MUSIC.SEQ"] = (49, score)
    header += instruments
    header += array("inks", [c for i in range(9) for c in art.palette(i)])
    header += array(
        "routes", [t for route in rooms.routes for t in route + [0] * (12 - len(route))]
    )
    header += array("actions", list(map(rooms.action, range(len(rooms.names)))))
    header += array("alternate", rooms.alternate)
    header += array("shutters", rooms.shutters)
    header += array(
        "required", [sum(t in rooms.nodes for t in route) for route in rooms.routes]
    )
    header += array("lengths", [len(r) for r in rooms.routes])
    header += array("plats", [n for room in rooms.decks for deck in room for n in deck])
    header += array(
        "objects",
        [
            n
            for v in range(3)
            for i in range(len(rooms.decks))
            for n in rooms.anchors(i, v)
        ],
    )
    header += "const char *zone(int i){\n"
    for i, name in enumerate(rooms.names):
        header += f'if(i=={i})return "{name}";\n'
    header += 'return "";}\n'
    header += "const char *sector(int i){\n"
    for i, name in enumerate(rooms.sectors):
        header += f'if(i=={i})return "{name}";\n'
    header += 'return "";}\n'
    header += f"#define ASSET_WORDS {len(assets)*3}\n"
    raw = []
    manifest = {}
    for name, (bank, data) in assets.items():
        (out / name).write_bytes(data)
        raw.append(f"{name}={out/name}")
        manifest[name] = dict(
            bank=bank, size=len(data), sha256=hashlib.sha256(data).hexdigest()
        )
    cat = disk.catalog(
        disk.build(boot.pack_segments([("PRAM", 0, bytes(512))]), [], set(), raw)
    )
    for n, info in manifest.items():
        info["sector"] = cat[n].start // 512
        info["count"] = (info["size"] + 511) // 512
    header += array(
        "resources",
        [m[k] for m in manifest.values() for k in ("sector", "count", "bank")],
    )
    # Keep game-specific pronunciations local to this disk.
    extra = dict(
        SYSTEM="sIstEm",
        WARDEN="wOrdEn",
        ACTIVE="AktIv",
        NODE="noUd",
        TARGET="tArgEt",
        ACQUIRED="EkwAird",
        CORE="kOr",
        RUN="rVn",
        COOLANT="kUlEnt",
        RISING="rAizing",
    )
    assert not voice.words.keys() & extra.keys()
    voice.words.update(extra)
    try:
        header += voice.header()
    finally:
        for word in extra:
            del voice.words[word]
    (out / "resources.h").write_text(header)
    shared = (here.parent / "reef/drivers.asm").read_text()
    native.here, native.out = here, out
    native.drivers = (
        "\n" + shared[shared.index("asm_stream:") : shared.index("asm_palette:")]
    )
    for path in [here / "driver.asm", root / "sdk/furyspeak/synth.asm"]:
        native.drivers += "\n" + path.read_text()
    exe = native.compile_game("game.c")
    # The hand-written routines borrow R6. Exclude their PCs when sampling
    # the nearest FuryCC frame pointer on each core.
    _, symbols = furyasm.assemble(out / "game.asm")
    (out / "driver.pc").write_text(str(symbols["ASM_STREAM"]))
    (out / "BOOT.EXE").write_bytes(exe)
    image = disk.build(exe, [], set(), raw)
    actual = disk.catalog(image)
    assert all(actual[n].start == cat[n].start for n in assets)
    path = out.parent / "HostileSystem.f32"
    path.write_bytes(image)
    path.with_suffix(".f32.sha256").write_text(
        hashlib.sha256(image).hexdigest() + "  HostileSystem.f32\n"
    )
    (out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print("BOOT.EXE", len(exe), hashlib.sha256(image).hexdigest(), path)


def speech_demo():
    native.here = root / "sdk/furyspeak"
    native.out = out.parent / "furyspeak"
    native.out.mkdir(exist_ok=True)
    native.drivers = "\n" + (native.here / "synth.asm").read_text()
    columns = [
        b
        for i in range(128)
        for b in bytes.fromhex(art.letters.get(chr(i), "0000000000"))
    ]
    (native.out / "resources.h").write_text(
        voice.header() + array("glyph", columns + [1])
    )
    exe = native.compile_game("demo.c")
    (out.parent / "FurySpeak.f32").write_bytes(disk.build(exe, [], set(), []))


if __name__ == "__main__":
    build()
    speech_demo()
