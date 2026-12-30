"""Build local macOS release candidates from a clean Git snapshot."""
import argparse
import hashlib
from pathlib import Path
import platform
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

import disks as shipped  # tools/disks.py: every disk the desktop release and the Pi image ship

ROOT = Path(__file__).resolve().parents[1]
NOTICES = ("LICENSE", "THIRD_PARTY_NOTICES.md")


def run(*args, cwd=ROOT):
    subprocess.run(args, cwd=cwd, check=True)


def package(path, base, entries):
    with zipfile.ZipFile(path, "x", zipfile.ZIP_DEFLATED) as archive:
        for entry in entries:
            item = base / entry
            for file in sorted(item.rglob("*")) if item.is_dir() else [item]:
                if file.is_symlink():
                    raise ValueError(f"Unexpected symlink in package: {file}")
                if file.is_dir() or "__pycache__" in file.parts or file.name == ".DS_Store":
                    continue
                archive.write(file, file.relative_to(base))
    with zipfile.ZipFile(path) as archive:
        if archive.testzip():
            raise ValueError(f"Invalid ZIP: {path}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("version", help="e.g. 0.1.0-alpha.1")
    parser.add_argument("--no-scripted", action="store_true",
                        help="leave out the disks with their own build scripts (Reef, LOW VISIBILITY, "
                             "Hostile System, FurySpeak), which need Clang with the MSP430 target")
    args = parser.parse_args()
    if sys.platform != "darwin" or not re.fullmatch(r"\d+\.\d+\.\d+(?:-[\w.-]+)?", args.version):
        parser.error("Use macOS and a version such as 0.1.0-alpha.1")
    dest = ROOT / "build" / "releases" / args.version
    dest.parent.mkdir(parents=True, exist_ok=True)
    if dest.exists():
        parser.error(f"Release already exists: {dest}")
    rev = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip()
    print(f"Packaging committed source {rev}. Local edits are excluded.", flush=True)
    with tempfile.TemporaryDirectory(dir=dest.parent) as work:
        tmp = Path(work)
        src, out = tmp / "source", tmp / "packages"
        src.mkdir()
        out.mkdir()
        sdk = out / f"FurySDK-{args.version}-source.zip"
        run("git", "archive", "--format=zip", "--prefix=FM-16/", "-o", sdk, rev)
        run("unzip", "-q", sdk, "-d", src)
        src = src / "FM-16"
        package(out / f"FM-16-Documentation-{args.version}.zip", src, ["docs", *NOTICES])
        run("cmake", "--preset", "release", cwd=src)
        run("cmake", "--build", "--preset", "release", "--parallel", "4", cwd=src)
        run("ctest", "--preset", "release", "-j4", cwd=src)
        build = src / "build"
        shutil.copyfile(build / "FuryDeskSDK.zip", out / f"FuryDeskSDK-{args.version}.zip")
        shutil.copyfile(build / shipped.SYSTEM_KIT, out / f"FuryDeskSystem-{args.version}.zip")
        for notice in NOTICES:
            shutil.copyfile(src / notice, build / notice)
        for app in ("FM-16", "FuryStudio"):
            name = f"{app}-{args.version}-macOS-{platform.machine()}.zip"
            package(out / name, build, [app + ".app", *NOTICES])
        disks = [name + ".f32" for name in shipped.CMAKE]
        if not args.no_scripted:
            shipped.build(root=src, strict=True)
            disks += [name + ".f32" for entry in shipped.SCRIPTED for name in entry.disks]
        package(out / f"FM-16-Demo-Disks-{args.version}.zip", build, [*disks, *NOTICES])
        (out / "REVISION").write_text(rev + "\n")
        sums = [f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n"
                for p in sorted(out.iterdir())]
        (out / "SHA256SUMS").write_text("".join(sums))
        out.rename(dest)
    print(dest)


if __name__ == "__main__":
    main()
