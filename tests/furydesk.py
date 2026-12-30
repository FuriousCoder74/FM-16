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
import furyasm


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
        payload = b"Welcome"
        if hd and name == b"FILE17.TXT":
            payload = b"".join(
                f"Line {i:03}    testing the pager and scrollback.\r\n".encode() for i in range(150)
            )
        if hd and name == b"FILE16.TXT":
            payload = b"X" * block
        if name == b"FILE15.TXT":
            payload = b"EXIT\r\nQ\x00RUN\x1b\xff"
        size = block if flags & 1 else len(payload)
        assert size <= block
        disk.RECORD.pack_into(data, offset(parent) + 32 * index, name, flags, 0, child, size)
        if flags & 1:
            disk.RECORD.pack_into(data, offset(child), b"..", 1, 0, parent, block)
        else:
            data[offset(child) : offset(child) + size] = payload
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
root = disk.tree(image)
guide = root["GUIDE.TXT"]
assert disk.contents(image, guide["clusters"], guide["bytes"]).startswith(b"FuryDesk 0.8")
row = root["BOOT.EXE"]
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
    prefs = Path(tmp) / "prefs.f256"
    subprocess.run(tool + ["add", blank, "BOOT.EXE", "FuryDesk.exe", prefs], check=True)
    symbols = furyasm.assemble(sdk.parent / "firmware/boot.asm")[1]
    subprocess.run([sys.argv[1], "--prefs", prefs, str(symbols["MOUNT_GEN"])], check=True)
    with prefs.open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as data:
        rows = furyfs2.tree(data)
        assert set(rows) == {"BOOT.EXE", "DESK.CFG"} and rows["DESK.CFG"]["bytes"] == 2048
    with hd.open("r+b") as f, mmap.mmap(f.fileno(), 0) as data:
        directory_fixture(data, True)
    floppy = Path(tmp) / "work.f32"
    work = disk.build(exe, [], set())
    directory_fixture(work, False)
    floppy.write_bytes(work)
    subprocess.run([sys.argv[1], hd, blank, floppy], check=True)

    result = Path(tmp) / "result.f32"
    subprocess.run([sys.argv[1], "--files", blank, result], check=True)
    internal = result.read_bytes()
    rows = disk.tree(internal)
    assert set(rows) == {"BOOT.EXE", "GUIDE.TXT", "TEST", "STUDIO"}, rows.keys()
    payload = disk.contents(image, guide["clusters"], guide["bytes"])
    with blank.open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as data:
        rows = furyfs2.tree(data)
        assert set(rows) == {"TARGET", "TARGET/GUIDE.TXT", "GUIDE.TXT"}, rows.keys()
        for name in ("TARGET/GUIDE.TXT", "GUIDE.TXT"):
            assert furyfs2.contents(data, rows[name]) == payload

    full = Path(tmp) / "full.f32"
    filled = bytearray(image)
    first = guide["clusters"][-1] + 1
    size = (disk.CLUSTER_LIMIT - first) * disk.CLUSTER
    disk.Entry("FILLER", 2, first, size).write(filled, bytes(size))
    disk.tree(filled)
    full.write_bytes(filled)
    subprocess.run([sys.argv[1], "--guard", full], check=True)
