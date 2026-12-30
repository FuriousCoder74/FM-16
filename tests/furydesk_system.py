"""Boot the actual distribution media, then check the writable copy offline."""

import mmap
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "sdk"))
import boot
import furyfs2

installer = root / "demos/furydesk/system.py"
with tempfile.TemporaryDirectory() as tmp:
    hd = Path(tmp) / "New system.f256"
    install = [sys.executable, installer, Path.cwd(), "--install", hd]
    with zipfile.ZipFile("FuryDeskSystem.zip") as kit:
        assert sorted(n for n in kit.namelist() if n.endswith((".f32", ".f256"))) == [
            "FuryDesk.f256",
            "FuryDesk.f32",
        ]
        assert kit.read("FuryDesk.f32") == Path("FuryDesk.f32").read_bytes()
        assert kit.read("INSTALL.md") == (root / "docs/FuryDesk_Install.md").read_bytes()
        assert kit.getinfo("FuryDesk.f256").file_size == furyfs2.SIZE
    subprocess.run(install, check=True)
    with hd.open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as data:
        rows = furyfs2.tree(data)
        before = {
            name: furyfs2.contents(data, row) for name, row in rows.items() if not row["flags"] & 1
        }
        assert "DESK.CFG" not in rows and rows["WORK"]["flags"] & 1
        assert before["BOOT.EXE"] == Path("FuryDesk.exe").read_bytes()
        assert before["APPS/DESKCALC.EXE"] == Path("DeskCalc.exe").read_bytes()
        assert boot.inspect_exe(before["APPS/HELLO.EXE"])["version"] == 1
        assert boot.inspect_exe(before["APPS/SQUARE.EXE"])["version"] == 2
        assert b"READY" in before["DOCS/RECOVERY.TXT"]

    frames = []
    for n in range(2):
        frame = Path(tmp) / f"frame{n}.ppm"
        args = [
            sys.argv[2],
            "furyos.bin",
            "116000000",
            "--disk",
            "DeskCalc.f32",
            "--link2",
            hd,
            "--boot",
            "link2,internal",
            "--require",
            "pram",
            "--replay",
            root / "pi/tests/furydesk.events",
            "--frame",
            frame,
        ]
        result = subprocess.run(args, check=True, text=True, stdout=subprocess.PIPE)
        assert result.stdout.count("fault 0") == 2, result.stdout
        frames.append(frame.read_bytes())
    assert frames[0] == frames[1] and len(set(frames[0])) > 16
    subprocess.run([sys.argv[1], "--system", hd], check=True)
    # A second install must not replace the saved settings or any other user file.
    refused = subprocess.run(install, capture_output=True, text=True)
    assert refused.returncode and "already exists" in refused.stderr
    with hd.open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as data:
        after = furyfs2.tree(data)
        assert set(after) == set(rows) | {"DESK.CFG"}
        assert after["DESK.CFG"]["bytes"] == 2048
        for name, payload in before.items():
            assert furyfs2.contents(data, after[name]) == payload, name
