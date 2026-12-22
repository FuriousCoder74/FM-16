"""Build Reef on Windows with project-local dependencies."""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / "build"
PACKAGE = "clang+llvm-21.1.8-x86_64-pc-windows-msvc"
SHA256 = "749d22f565fcd5718dbed06512572d0e5353b502c03fe1f7f17ee8b8aca21a47"


def compiler():
    # Reef's lowering pass depends on the LLVM IR dialect.
    if os.environ.get("CLANG"):
        return os.environ["CLANG"]
    dest = BUILD / "llvm/bin/clang.exe"
    if not dest.exists():
        url = "https://github.com/llvm/llvm-project/releases/download/llvmorg-21.1.8/"
        with tempfile.TemporaryDirectory(dir=BUILD) as temp:
            archive = Path(temp) / "llvm.tar.xz"
            subprocess.run(["curl.exe", "-fsSL", "--retry", "2",
                            url + PACKAGE.replace("+", "%2B") + ".tar.xz", "-o", archive], check=True)
            with archive.open("rb") as stream:
                if hashlib.file_digest(stream, "sha256").hexdigest() != SHA256:
                    sys.exit("LLVM archive checksum mismatch")
            member = PACKAGE + "/bin/clang.exe"
            # Hosted runners can pick up a tar.exe that stalls on drive-letter paths.
            # Stop reading the archive as soon as the verified compiler is unpacked.
            with tarfile.open(archive, "r:xz") as package:
                for entry in package:
                    if entry.name == member and entry.isfile():
                        package.extract(entry, temp, filter="data")
                        break
                else:
                    sys.exit("Clang executable missing from LLVM archive")
            dest.parent.mkdir(parents=True, exist_ok=True)
            (Path(temp) / member).rename(dest)
    return str(dest)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="verify the disk and gameplay")
    args = parser.parse_args()
    if args.check and not all((BUILD / name).exists() for name in ("fm16.exe", "furyos.bin")):
        parser.error("Build the windows CMake preset before running checks")
    env = BUILD / "reef-env"
    python = env / "Scripts/python.exe"
    if not python.exists():
        subprocess.run([sys.executable, "-m", "venv", env], check=True)
    subprocess.run([python, "-m", "pip", "install", "-r", "demos/reef/requirements.txt"],
                   cwd=ROOT, check=True)
    subprocess.run([python, "demos/reef/build.py"], cwd=ROOT, check=True,
                   env={**os.environ, "CLANG": compiler()})
    if args.check:
        subprocess.run([python, "sdk/furydisk.py", "check", "build/Reef.f32"], cwd=ROOT, check=True)
        subprocess.run([python, "demos/reef/checks.py"], cwd=ROOT, check=True)


if __name__ == "__main__":
    main()
