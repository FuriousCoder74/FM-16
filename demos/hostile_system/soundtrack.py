"""Render one uninterrupted A/B pass per sector on the release FM-16."""
from io import BytesIO
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import wave

import build
import cloverplay


def render(name):
    seq, patches, frames, _ = build.compile_track(name, preview=True)
    args = SimpleNamespace(
        emulator=build.out.parent / "fm16", rom=build.out.parent / "furyos.bin"
    )
    with TemporaryDirectory() as folder:
        tmp = Path(folder)
        disk = cloverplay.preview_disk(tmp, seq, False, patches)
        return cloverplay.render(args, tmp, disk, frames)


if __name__ == "__main__":
    path = build.out.parent / "HostileSystem-OST.wav"
    with wave.open(str(path), "wb") as album:
        album.setparams((2, 2, 22050, 0, "NONE", ""))
        for sector in build.rooms.sectors:
            name = sector.title()
            print(name, flush=True)
            wav = render(name)
            (build.out / (name + ".wav")).write_bytes(wav)
            if album.tell():
                album.writeframesraw(bytes(11025 * 4))
            with wave.open(BytesIO(wav), "rb") as source:
                album.writeframesraw(source.readframes(source.getnframes()))
    print(path)
