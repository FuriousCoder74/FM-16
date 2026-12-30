"""Build FM-16 OS: a bootable microSD card image for Raspberry Pi 3, 4, 5 and Zero 2 W.

Run from the repository root:  python3 pi/build.py
Needs CMake, zig (aarch64 Linux cross compiler), mtools and git. The card carries every
disk listed in tools/disks.py. The ones with their own build scripts (Reef, LOW VISIBILITY,
Hostile System, FurySpeak) also need Clang with the MSP430 target (set CLANG to choose one)
and Pillow and NumPy, which tools/disks.py installs in build/disk-env when missing.
"""
import argparse
import gzip
import hashlib
import io
import lzma
import os
import shutil
import stat
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PI = ROOT / "pi"
OUT = ROOT / "build-pi"
HOST = ROOT / "build"
CACHE = OUT / "cache"
FIRMWARE = CACHE / "firmware"
# raspberrypi/firmware "stable" on 2026-06-01: kernel 6.18.33.
FIRMWARE_REPO = "https://github.com/raspberrypi/firmware.git"
FIRMWARE_COMMIT = "12eeaa12865869b07db760f4bbb7507ec6f1976c"
KERNELS = {"kernel8.img": "6.18.33-v8+", "kernel_2712.img": "6.18.33-v8-16k+"}
# Bluetooth radio patches for the on-board Broadcom/Cypress chips, as Raspberry Pi OS
# ships them (RPi-Distro/bluez-firmware, 2026-11-23). btbcm loads brcm/<chip>.hcd.
BT_FIRMWARE = CACHE / "bluez-firmware"
BT_FIRMWARE_REPO = "https://github.com/RPi-Distro/bluez-firmware.git"
BT_FIRMWARE_COMMIT = "924fde7d1f0613d796e4512ac44ac33e4b91c4e3"
BT_PATCHES = ["BCM43430A1.hcd", "BCM43430B0.hcd", "BCM4345C0.hcd", "BCM4345C5.hcd"]
IMAGE_BYTES = 2 * 1024**3
PART_START = 8192  # sectors: 4 MiB alignment
SECTOR = 512

sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(PI / "tools"))
import disks as shipped  # noqa: E402  tools/disks.py: the disks the desktop release ships too.
import font  # noqa: E402
import logo  # noqa: E402
import modules  # noqa: E402

CORE = ["setup", "drive", "cards", "snapshot", "layers", "clover", "disk", "video", "input", "dma", "cpu", "machine"]


def run(*args, **kw):
    print("+", " ".join(map(str, args)), flush=True)
    subprocess.run(list(map(str, args)), check=True, **kw)


def need(tool, hint):
    if not shutil.which(tool):
        sys.exit(f"{tool} not found. {hint}")


def host_build(scripted):
    if not (HOST / "CMakeCache.txt").exists():
        run("cmake", "--preset", "release", cwd=ROOT)
    run("cmake", "--build", "--preset", "release", "--parallel", os.cpu_count() or 4, cwd=ROOT)
    if scripted:
        shipped.build()


def extra_disks():
    """Paul's other originals: the FuryStudio songs as CloverTracker editor disks,
    and the dual-core benchmark demo."""
    extra = OUT / "extra"
    extra.mkdir(parents=True, exist_ok=True)
    disks = []
    for song in ["Firefly", "Undertow"]:
        disk = extra / f"{song}.f32"
        disk.unlink(missing_ok=True)
        run(sys.executable, ROOT / "sdk" / "clovertracker.py", ROOT / "studio" / f"{song}.clover",
            "editor", "-o", disk)
        disks.append(disk)
    bench = extra / "Benchmark.f32"
    shutil.copyfile(HOST / "benchmark" / "disk.f32", bench)
    return disks + [bench]


def fetch_firmware():
    paths = ["/boot/*", "!/boot/kernel.img", "!/boot/kernel7.img", "!/boot/kernel7l.img",
             "!/boot/kernel8_rt.img"]
    paths += [f"/modules/{v}/modules.*" for v in KERNELS.values()]
    if not (FIRMWARE / ".git").exists():
        CACHE.mkdir(parents=True, exist_ok=True)
        run("git", "clone", "--filter=blob:none", "--no-checkout", "--depth", "1",
            "--branch", "stable", FIRMWARE_REPO, FIRMWARE)
    git = ["git", "-C", FIRMWARE]
    if subprocess.run(git + ["cat-file", "-e", FIRMWARE_COMMIT], capture_output=True).returncode:
        run(*git, "fetch", "--depth", "1", "--filter=blob:none", "origin", FIRMWARE_COMMIT)
    run(*git, "sparse-checkout", "set", "--no-cone", *paths)
    run(*git, "checkout", "--detach", FIRMWARE_COMMIT)
    wanted = []
    for version in KERNELS.values():
        wanted += [f"/modules/{version}/{p}" for p in modules.resolve(FIRMWARE / "modules" / version)]
    run(*git, "sparse-checkout", "add", *wanted)


def fetch_bt_firmware():
    paths = ["/debian/copyright"] + [f"/debian/firmware/broadcom/{name}" for name in BT_PATCHES]
    if not (BT_FIRMWARE / ".git").exists():
        CACHE.mkdir(parents=True, exist_ok=True)
        run("git", "clone", "--filter=blob:none", "--no-checkout", BT_FIRMWARE_REPO, BT_FIRMWARE)
    git = ["git", "-C", BT_FIRMWARE]
    if subprocess.run(git + ["cat-file", "-e", BT_FIRMWARE_COMMIT], capture_output=True).returncode:
        run(*git, "fetch", "--filter=blob:none", "origin", BT_FIRMWARE_COMMIT)
    run(*git, "sparse-checkout", "set", "--no-cone", *paths)
    run(*git, "checkout", "--detach", BT_FIRMWARE_COMMIT)


def compile_os():
    obj = OUT / "obj"
    obj.mkdir(parents=True, exist_ok=True)
    font.main(obj / "font.hpp")
    logo.main(obj / "logo.hpp")
    sources = [ROOT / "core" / f"{name}.cpp" for name in CORE] + sorted((PI / "src").glob("*.cpp"))
    binary = obj / "fm16os"
    run("zig", "c++", "-target", "aarch64-linux-musl", "-O3", "-std=c++20", "-static", "-s",
        "-Wall", "-fno-sanitize=all", f"-I{ROOT / 'core'}", f"-I{HOST}", f"-I{obj}",
        f"-I{PI / 'src'}", *sources, "-o", binary)
    return binary


class Cpio:
    """newc archive. Owners are root, so no host privileges are needed."""

    def __init__(self):
        self.data = io.BytesIO()
        self.ino = 1

    def add(self, name, mode, body=b"", rdev=(0, 0)):
        name_bytes = name.encode() + b"\0"
        fields = [self.ino, mode, 0, 0, 1, 0, len(body), 0, 0, rdev[0], rdev[1], len(name_bytes), 0]
        self.ino += 1
        self.data.write(b"070701" + "".join(f"{v:08x}" for v in fields).encode())
        self.data.write(name_bytes)
        self.data.write(b"\0" * (-(110 + len(name_bytes)) % 4))
        self.data.write(body)
        self.data.write(b"\0" * (-len(body) % 4))

    def dir(self, name):
        self.add(name, stat.S_IFDIR | 0o755)

    def file(self, name, body, mode=0o644):
        self.add(name, stat.S_IFREG | mode, body)

    def finish(self):
        self.add("TRAILER!!!", 0)
        return self.data.getvalue()


def initramfs(binary):
    archive = Cpio()
    for d in ["dev", "proc", "sys", "tmp", "boot", "fm16", "lib", "lib/modules", "lib/firmware",
              "lib/firmware/brcm"]:
        archive.dir(d)
    for name in BT_PATCHES:
        archive.file(f"lib/firmware/brcm/{name}", (BT_FIRMWARE / "debian/firmware/broadcom" / name).read_bytes())
    archive.add("dev/console", stat.S_IFCHR | 0o600, rdev=(5, 1))
    archive.file("init", binary.read_bytes(), 0o755)
    archive.file("fm16/furyos.bin", (HOST / "furyos.bin").read_bytes())
    for version in KERNELS.values():
        src = FIRMWARE / "modules" / version
        base = f"lib/modules/{version}"
        archive.dir(base)
        order = []
        for rel in modules.resolve(src):
            name = Path(rel).name.removesuffix(".xz")
            body = (src / rel).read_bytes()
            if rel.endswith(".xz"):
                body = lzma.decompress(body)
            archive.file(f"{base}/{name}", body)
            order.append(name)
        archive.file(f"{base}/load.list", ("\n".join(order) + "\n").encode())
    raw = archive.finish()
    return gzip.compress(raw, 9, mtime=0)


def stage(binary, disks):
    card = OUT / "card"
    if card.exists():
        shutil.rmtree(card)
    shutil.copytree(FIRMWARE / "boot", card, ignore=shutil.ignore_patterns("kernel.img", "kernel7*.img", "kernel8_rt.img"))
    for name in ["config.txt", "cmdline.txt"]:
        shutil.copyfile(PI / "boot" / name, card / name)
    (card / "fm16os.cpio.gz").write_bytes(initramfs(binary))
    home = card / "FM16"
    for sub in ["Disks", "Saves", "Logs", "Docs"]:
        (home / sub).mkdir(parents=True)
    shutil.copyfile(PI / "boot" / "fm16.txt", home / "fm16.txt")
    # Offer an installer without populating any live LINKn.F256 slot.
    shutil.copyfile(HOST / shipped.SYSTEM_KIT, home / shipped.SYSTEM_KIT)
    shutil.copyfile(ROOT / "docs/FuryDesk_Install.md", home / "Docs/FuryDesk_Install.md")
    for disk in disks:
        shutil.copyfile(disk, home / "Disks" / disk.name)
    shutil.copyfile(PI / "boot" / "README.txt", card / "FM16-README.txt")
    # Determinism suite for "selftest = quick|full": the suite, the bare test
    # programs, test-only disks and the recorded inputs it names.
    tests = home / "Selftest"
    tests.mkdir()
    shutil.copyfile(PI / "tests" / "determinism.suite", tests / "determinism.suite")
    for line in (PI / "tests" / "determinism.suite").read_text().splitlines():
        fields = line.split("#", 1)[0].split()
        if not fields:
            continue
        for name in (fields[1], fields[2], fields[4]):
            if name.endswith(".bin") and name != "furyos.bin":
                shutil.copyfile(HOST / name, tests / name)
            elif name.endswith(".f32") and not (home / "Disks" / name).exists():
                shutil.copyfile(HOST / name, tests / name)  # test-only disks
            elif name.endswith(".events"):
                shutil.copyfile(ROOT / name, tests / Path(name).name)
    for doc in ["system/FM-16.pdf", "Splashdown.md", "FuryStudio.md", "FurySDK.md", "peripherals.md"]:
        src = ROOT / "docs" / doc
        if src.exists():
            shutil.copyfile(src, home / "Docs" / src.name)
    shutil.copyfile(ROOT / "demos" / "splashdown" / "Splashdown.pdf", home / "Docs" / "Splashdown.pdf")
    for notice in ["LICENSE", "THIRD_PARTY_NOTICES.md"]:
        shutil.copyfile(ROOT / notice, home / notice)
    shutil.copyfile(BT_FIRMWARE / "debian" / "copyright", home / "LICENSE.bluetooth-firmware.txt")
    return card


def mbr(sectors):
    table = bytearray(SECTOR)
    disk_id = int.from_bytes(hashlib.sha256(b"FM-16 OS").digest()[:4], "little")
    table[440:444] = disk_id.to_bytes(4, "little")
    entry = bytearray(16)
    entry[0] = 0x00
    entry[1:4] = b"\xfe\xff\xff"  # CHS unused: LBA only
    entry[4] = 0x0C               # FAT32 with LBA
    entry[5:8] = b"\xfe\xff\xff"
    entry[8:12] = PART_START.to_bytes(4, "little")
    entry[12:16] = sectors.to_bytes(4, "little")
    table[446:462] = entry
    table[510:512] = b"\x55\xaa"
    return bytes(table)


def image(card, target):
    sectors = IMAGE_BYTES // SECTOR - PART_START
    part = OUT / "partition.img"
    with open(part, "wb") as f:
        f.truncate(sectors * SECTOR)
    # 4 KiB clusters, volume label FM16, hidden sectors = partition offset.
    run("mformat", "-i", part, "-F", "-c", "8", "-H", PART_START, "-T", sectors,
        "-h", "255", "-s", "63", "-v", "FM16", "::")
    entries = sorted(card.iterdir())
    run("mcopy", "-s", "-Q", "-m", "-i", part, *entries, "::/")
    with open(target, "wb") as out:
        out.write(mbr(sectors))
        out.seek(PART_START * SECTOR)
        with open(part, "rb") as f:
            # Keep zero blocks sparse.
            while chunk := f.read(1 << 20):
                if chunk.count(0) == len(chunk):
                    out.seek(len(chunk), 1)
                else:
                    out.write(chunk)
        out.truncate(IMAGE_BYTES)
    part.unlink()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--skip-scripted", action="store_true",
                        help="reuse the existing Reef, LOW VISIBILITY, Hostile System and FurySpeak disks")
    parser.add_argument("--skip-host", action="store_true", help="reuse the existing build/ tree")
    parser.add_argument("--no-zip", action="store_true", help="skip the compressed copy")
    args = parser.parse_args()
    need("zig", "Install it with: brew install zig")
    need("mformat", "Install mtools with: brew install mtools")
    need("git", "Install the Xcode command line tools.")
    if not args.skip_host:
        host_build(not args.skip_scripted)
    scripted = {name for entry in shipped.SCRIPTED for name in entry.disks}
    disks = []
    for path in shipped.paths(HOST):
        if path.exists():
            disks.append(path)
        elif path.stem in scripted:
            print(f"note: build/{path.name} could not be built; the image will not include it")
        else:
            sys.exit(f"missing disk: build/{path.name}")
    for name in shipped.unlisted(HOST):
        print(f"note: build/{name}.f32 is not in tools/disks.py, so the image leaves it out")
    disks += extra_disks()
    fetch_firmware()
    fetch_bt_firmware()
    binary = compile_os()
    card = stage(binary, disks)
    target = OUT / "FM-16-OS-RaspberryPi.img"
    image(card, target)
    digest = hashlib.sha256(target.read_bytes()).hexdigest()
    (OUT / "FM-16-OS-RaspberryPi.img.sha256").write_text(f"{digest}  {target.name}\n")
    if not args.no_zip:
        archive = target.with_suffix(".zip")
        archive.unlink(missing_ok=True)
        with zipfile.ZipFile(archive, "x", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
            z.write(target, target.name)
        print(archive)
    print(f"{target}  ({len(disks)} disks)")


if __name__ == "__main__":
    main()
