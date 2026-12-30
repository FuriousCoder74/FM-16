"""Every FuryDisk that ships, in one place.

The desktop release (tools/release.py) and the Raspberry Pi image (pi/build.py) both
take their disks from this file, so a disk added here appears in both.

  python3 tools/disks.py            list the shipped disks and whether each is built
  python3 tools/disks.py build      build the disks that have their own build scripts
  python3 tools/disks.py check      fail unless every shipped disk is built and valid

To ship a new disk, add its name to CMAKE if CMakeLists.txt builds it into build/,
or add a Scripted entry if it has its own build script.
"""
import argparse
import os
import subprocess
import sys
import venv
import zipfile
from dataclasses import dataclass, field
from importlib.util import find_spec
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"

# HD installation kit. Keep the editable image outside build outputs.
SYSTEM_KIT = "FuryDeskSystem.zip"

# Built by `cmake --build --preset release` into build/<name>.f32.
CMAKE = ("Orbit", "Diagnostics", "Tidepool", "Splashdown", "Prism", "PrismPaint", "FuryDesk", "DeskCalc",
         "CloverTracker", "CloverSampler", "FuryTerminal", "FuryEdit", "FuryScan",
         "FuryCamera", "FuryNet", "Apex", "Sunstone", "Prism3D")


@dataclass
class Scripted:
    """Disks made by a demo's own build script. These compile C through Clang's MSP430
    LLVM IR, so they need a Clang with that target (set CLANG to choose one; the scripts
    default to `clang`) and, for asset generation, the Python modules in `modules`."""
    disks: tuple
    script: str
    modules: tuple = ()
    args: tuple = ()
    env: dict = field(default_factory=dict)


SCRIPTED = (
    Scripted(("Reef",), "demos/reef/build.py", modules=("PIL", "numpy")),
    Scripted(("LOWVIS",), "demos/low_visibility/build.py"),
    Scripted(("HostileSystem", "FurySpeak"), "demos/hostile_system/build.py", modules=("PIL",)),
)

# CMake also builds these into build/, but they are test fixtures, not programs to ship.
TEST_ONLY = ("Indicators", "Services", "CloverScore")


def names():
    """Every shipped disk name, in display order."""
    return list(CMAKE) + [disk for entry in SCRIPTED for disk in entry.disks]


def paths(build=BUILD):
    return [build / f"{name}.f32" for name in names()]


def python_with(modules):
    """An interpreter that can import `modules`: this one, Reef's environment, or a
    new build/disk-env made from Reef's pinned requirements (a superset of the others)."""
    if all(find_spec(m) for m in modules):
        return sys.executable
    for env in ("disk-env", "reef-env"):
        exe = BUILD / env / "bin" / "python"
        if exe.exists() and subprocess.run(
                [exe, "-c", "import " + ",".join(modules)], capture_output=True).returncode == 0:
            return str(exe)
    env = BUILD / "disk-env"
    print(f"Creating {env.relative_to(ROOT)} for {', '.join(modules)}", flush=True)
    venv.create(env, with_pip=True, clear=True)
    exe = env / "bin" / "python"
    subprocess.run([exe, "-m", "pip", "install", "-q", "-r", ROOT / "demos/reef/requirements.txt"],
                   check=True)
    return str(exe)


def build(root=ROOT, only=None, strict=False):
    """Build every scripted disk (or those named in `only`). A disk that fails to build
    keeps its previous copy if there is one. Returns the names that are still missing.
    With strict, any failure raises instead."""
    missing = []
    for entry in SCRIPTED:
        if only and not set(entry.disks) & set(only):
            continue
        label = " and ".join(entry.disks)
        print(f"== {label}: {entry.script}", flush=True)
        try:
            python = python_with(entry.modules)
            subprocess.run([python, root / entry.script, *entry.args], cwd=root, check=True,
                           env={**os.environ, **entry.env})
            for disk in entry.disks:
                subprocess.run([sys.executable, root / "sdk/furydisk.py", "check",
                                root / "build" / f"{disk}.f32"], cwd=root, check=True)
        except (subprocess.CalledProcessError, OSError) as error:
            if strict:
                raise
            kept = [d for d in entry.disks if (root / "build" / f"{d}.f32").exists()]
            print(f"warning: {label} did not build ({error}).", file=sys.stderr)
            if kept:
                print(f"         Keeping the existing {', '.join(kept)}.", file=sys.stderr)
            missing += [d for d in entry.disks if d not in kept]
    return missing


def unlisted(build=BUILD):
    """Disks in build/ that are neither shipped nor test fixtures: probably a new
    program someone forgot to add here."""
    known = set(names()) | set(TEST_ONLY)
    return sorted(p.stem for p in build.glob("*.f32") if p.stem not in known)


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", nargs="?", default="list", choices=("list", "build", "check"))
    parser.add_argument("disks", nargs="*", help="with build: only these scripted disks")
    args = parser.parse_args()
    if args.command == "build":
        missing = build(only=args.disks)
        if missing:
            sys.exit(f"not built: {', '.join(missing)}")
    status = 0
    for path in paths():
        ok = path.exists()
        if args.command != "build" or not ok:
            print(f"{'ok' if ok else 'MISSING':8}{path.name}")
        if args.command == "check":
            if not ok or subprocess.run([sys.executable, ROOT / "sdk/furydisk.py", "check", path],
                                        capture_output=True).returncode:
                status = 1
    if args.command == "check":
        try:
            with zipfile.ZipFile(BUILD / SYSTEM_KIT) as kit:
                images = sorted((i.filename, i.file_size) for i in kit.infolist()
                                if i.filename.endswith((".f32", ".f256")))
                if (images != [("FuryDesk.f256", 256 << 20), ("FuryDesk.f32", 32 << 20)] or
                        "INSTALL.md" not in kit.namelist() or kit.testzip()):
                    raise ValueError("incomplete or corrupt system kit")
            print(f"ok      {SYSTEM_KIT}")
        except (OSError, ValueError, zipfile.BadZipFile) as error:
            print(f"FAILED  {SYSTEM_KIT}: {error}")
            status = 1
    for name in unlisted():
        print(f"note: build/{name}.f32 is not listed in tools/disks.py; add it to ship it")
    sys.exit(status)


if __name__ == "__main__":
    main()
