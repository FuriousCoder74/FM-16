"""Run the desktop timing workload on a disposable HD, from the build directory."""

from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
tool = [sys.executable, root / "sdk" / "furydisk.py"]
with TemporaryDirectory() as tmp:
    hd = Path(tmp) / "0.f256"
    subprocess.run(tool + ["create-hd", hd, "--label", "SYSTEM"], check=True)
    for index, args in enumerate(
        [
            ["add", "BOOT.EXE", sys.argv[2] if len(sys.argv) > 2 else "FuryDesk.exe"],
            ["mkdir", "ART"],
            ["add", "ART/COAST.IMG", root / "demos/furydesk/coast.img"],
            ["add", "ART/COAST.PAL", root / "demos/furydesk/coast.pal"],
            ["add", "ART/NOTES.TXT", root / "demos/furydesk/GUIDE.TXT"],
        ],
        1,
    ):
        output = hd.with_name(f"{index}.f256")
        subprocess.run(tool + [args[0], hd, *args[1:], output], check=True)
        hd = output
    subprocess.run([sys.argv[1], hd], check=True)
