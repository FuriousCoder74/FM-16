"""Check a clean-room rebuild from the SDK kit, then run the two clients."""

from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    with zipfile.ZipFile("FuryDeskSDK.zip") as archive:
        archive.extractall(root)
    subprocess.run([sys.executable, "-I", "demos/deskcalc/build.py", "."], cwd=root, check=True)
    for name in ("DeskCalc.exe", "DeskCalc.f32"):
        assert (root / name).read_bytes() == Path(name).read_bytes(), name
    sys.path.insert(0, str(root / "sdk"))
    from furydesk import Button, button_tables

    good = Button(0, 0, 64, 20, 13, "Use")
    for bad in (
        Button(620, 0, 64, 20, 27, "Cancel"),
        Button(10, 10, 64, 20, 27, "Cancel"),
        Button(80, 0, 64, 20, 13, "Cancel"),
        Button(80, 0, 64, 20, 9, "Cancel"),
        Button(80, 0, 16, 20, 27, "Cancel"),
    ):
        try:
            button_tables({"group": [good, bad]})
        except ValueError:
            continue
        raise AssertionError(bad)

subprocess.run([sys.argv[1], "--widgets"], check=True)
