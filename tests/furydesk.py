"""Boot the packaged F32 and the same executable installed on a disposable HD."""

from pathlib import Path
import mmap
import subprocess
import sys
from tempfile import TemporaryDirectory

sdk = Path(__file__).resolve().parents[1] / "sdk"
sys.path.insert(0, str(sdk))
import disk
import boot
import furyfs2


def directory_fixture(data, hd):
    """Fragment the root, leave holes and put hidden files across a page break."""
    offset = furyfs2.offset if hd else disk.cluster_offset
    block = furyfs2.CLUSTER if hd else disk.CLUSTER
    # Keep BOOT.EXE intact. The two systems have different cluster sizes.
    free = 512

    def allocate():
        nonlocal free
        free += 1
        disk.LINK.pack_into(data, 512 + 2 * free, disk.END)
        return free

    def record(parent, index, name, flags=0):
        child = allocate()
        size = block if flags & 1 else 7
        disk.RECORD.pack_into(data, offset(parent) + 32 * index, name, flags, 0, child, size)
        if flags & 1:
            disk.RECORD.pack_into(data, offset(child), b"..", 1, 0, parent, block)
        else:
            data[offset(child) : offset(child) + 7] = b"Welcome"
        return child

    folder = record(2, 3, b"ILLUSTRATION", 1)
    record(folder, 1, b"PALETTE.PAL", 2)
    record(folder, 2, b"EMPTY", 1)
    if hd:
        # Nine 12-character components fit after LINK2:/, one more does not.
        nested = record(folder, 3, b"DEEPDIRECTRY", 1)
        for _ in range(7):
            nested = record(nested, 1, b"DEEPDIRECTRY", 1)
        record(nested, 1, b"LONG", 1)
    tail = allocate()
    disk.LINK.pack_into(data, 512 + 2 * 2, tail)
    for i in range(1, 7):
        record(2, i + 4, f"FILE{i:02}.TXT".encode())
    for i in range(9):
        record(2, i + 20, f"HIDE{i}".encode(), 4)
    for i in range(7, 18):
        record(tail, 2 * i, f"FILE{i:02}.TXT".encode())
    record(tail, 50, b"HIDDEN", 4)
    (furyfs2.tree if hd else disk.tree)(data)


image = Path("FuryDesk.f32").read_bytes()
row = disk.tree(image)["BOOT.EXE"]
exe = disk.contents(image, row["clusters"], row["bytes"])
assert exe == Path("FuryDesk.exe").read_bytes()
info = boot.inspect_exe(exe)
assert info["version"] == 2 and info["stack"] == 0x13F000
with TemporaryDirectory() as tmp:
    blank = Path(tmp) / "blank.f256"
    hd = Path(tmp) / "system.f256"
    tool = [sys.executable, sdk / "furydisk.py"]
    subprocess.run(tool + ["create-hd", blank, "--label", "FURYDESK-012"], check=True)
    subprocess.run(tool + ["add", blank, "BOOT.EXE", "FuryDesk.exe", hd], check=True)
    with hd.open("r+b") as f, mmap.mmap(f.fileno(), 0) as data:
        directory_fixture(data, True)
    floppy = Path(tmp) / "work.f32"
    work = bytearray(image)
    directory_fixture(work, False)
    floppy.write_bytes(work)
    subprocess.run([sys.argv[1], hd, blank, floppy], check=True)
