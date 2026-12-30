"""Create a distributable system kit. Never rebuild an installed writable HD."""

import argparse
import mmap
import shutil
import sys
import tempfile
import zipfile
from pathlib import Path
from types import SimpleNamespace

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / "sdk"))

import boot
import furyasm
import furyfs2
from outputs import check_outputs

SYSTEM = "FuryDesk-0.9.f256"


def files(build):
    """The original program disks keep their own companion resources."""
    yield "BOOT.EXE", (build / "FuryDesk.exe").read_bytes()
    yield "APPS", None
    yield "WORK", None
    yield "ART", None
    yield "DOCS", None
    yield "GUIDE.TXT", (HERE / "GUIDE.TXT").read_bytes()
    yield "APPS/DESKCALC.EXE", (build / "DeskCalc.exe").read_bytes()
    for name, version in (("hello", 1), ("square", 2)):
        sections, _ = furyasm.assemble(ROOT / "docs/system/examples" / (name + ".asm"))
        yield "APPS/" + name.upper() + ".EXE", boot.pack(sections, version=version)
    yield "ART/COAST.IMG", (HERE / "coast.img").read_bytes()
    yield "ART/COAST.PAL", (HERE / "coast.pal").read_bytes()
    yield "DOCS/RECOVERY.TXT", (HERE / "RECOVERY.TXT").read_bytes()


def build_hd(build, work):
    # Use the same checked, copy-on-write edits as furydisk. Keep only two
    # temporary versions live and never point the editor at a user's disk.
    source = work / "blank.f256"
    furyfs2.create(source, "SYSTEM", serial=0xFD000009)
    for i, (name, payload) in enumerate(files(build)):
        if name.endswith(".EXE"):
            boot.inspect_exe(payload)
        target = work / f"step{i}.f256"
        args = SimpleNamespace(
            command="mkdir" if payload is None else "add", name=name, output=target
        )
        with source.open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as data:
            furyfs2.edit(data, args, payload)
        source.unlink()
        source = target
    return source


def package(build, output):
    check_outputs([output], set())
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        work = Path(tmp)
        hd = build_hd(build, work)
        archive = work / "kit.zip"
        entries = {
            SYSTEM: hd,
            "FuryDesk.f32": build / "FuryDesk.f32",
            "INSTALL.md": ROOT / "docs/FuryDesk_Install.md",
            "LICENSE": ROOT / "LICENSE",
            "THIRD_PARTY_NOTICES.md": ROOT / "THIRD_PARTY_NOTICES.md",
        }
        with zipfile.ZipFile(archive, "x") as kit:
            for name, path in entries.items():
                info = zipfile.ZipInfo(name)
                info.compress_type = zipfile.ZIP_DEFLATED
                info.create_system = 3
                info.external_attr = 0o100644 << 16
                with path.open("rb") as src, kit.open(info, "w") as dest:
                    shutil.copyfileobj(src, dest, 1024 * 1024)
        archive.replace(output)


def install(archive, output):
    """Validate before exclusive publication, including when two installers race."""
    if output.exists() or output.is_symlink():
        raise FileExistsError(output)
    with zipfile.ZipFile(archive) as kit:
        if kit.getinfo(SYSTEM).file_size != furyfs2.SIZE:
            raise ValueError("wrong system image size")

        def extract(data):
            with kit.open(SYSTEM) as src:
                shutil.copyfileobj(src, data, 1024 * 1024)
            rows = furyfs2.tree(data)
            for name in ("BOOT.EXE", "APPS/DESKCALC.EXE"):
                boot.inspect_exe(furyfs2.contents(data, rows[name]))

        furyfs2.publish(output, extract)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path, help="CMake output directory")
    parser.add_argument("--install", type=Path, metavar="NEW.f256", help="extract to a new image")
    args = parser.parse_args()
    archive = args.build / "FuryDeskSystem.zip"
    if args.install is None:
        package(args.build, archive)
    else:
        try:
            install(archive, args.install)
        except FileExistsError:
            parser.error(f"{args.install} already exists. Choose an unused output name.")
