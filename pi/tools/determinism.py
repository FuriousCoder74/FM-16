"""Cross-build determinism check for the FM-16 core.

Builds pi/tools/selftest.cpp against the working tree's core and runs the
scenarios in pi/tests/determinism.suite, then compares every checkpoint
(whole-machine state hash plus audio hash) with other builds:

  python3 pi/tools/determinism.py --against origin/main   # old core vs this core
  python3 pi/tools/determinism.py --x86_64                 # arm64 vs x86_64 (Rosetta)
  python3 pi/tools/determinism.py --log fm16.log           # a Pi's log, or another machine's output
  python3 pi/tools/determinism.py --qemu                   # Pi image in QEMU vs desktop
  python3 pi/tools/determinism.py --against origin/main --x86_64 --tier quick

Run "cmake --preset release && cmake --build --preset release" first, and
"python3 pi/build.py" for the Pi-only disks (Firefly, Undertow, Benchmark).
Results go to build-pi/determinism/. Exits 1 if any build differs.
"""
import argparse
import concurrent.futures
import os
import platform
import re
import shutil
import signal
import subprocess
import sys
import tarfile
import io
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "build-pi" / "determinism"
SUITE = ROOT / "pi" / "tests" / "determinism.suite"
SEARCH = [ROOT / "build", ROOT / "build-pi" / "card" / "FM16" / "Disks", ROOT]
LINE = re.compile(r"selftest (\S+) (\d+) ([0-9a-f]{16}) ([0-9a-f]{16})")


def scenarios(tier):
    names = []
    for line in SUITE.read_text().splitlines():
        line = line.split("#", 1)[0].split()
        if line and (tier == "full" or line[-1] == "quick"):
            names.append(line[0])
    return names


def build(core, label, arch=None):
    """Compile the suite runner against the core sources in directory core."""
    exe = OUT / f"selftest-{label}"
    sources = [str(p) for p in sorted(core.glob("*.cpp")) if p.name != "main.cpp"]
    cmd = [os.environ.get("CXX", "c++"), "-O2", "-std=c++20", f"-I{core}", f"-I{ROOT / 'build'}",
           f"-I{ROOT / 'pi' / 'src'}", str(ROOT / "pi" / "tools" / "selftest.cpp"), *sources, "-o", str(exe)]
    if arch:
        cmd[1:1] = ["-arch", arch]
    print(f"building {label}: {core.relative_to(ROOT) if core.is_relative_to(ROOT) else core}"
          + (f" ({arch})" if arch else ""), flush=True)
    subprocess.run(cmd, check=True)
    return exe


def checkout_core(rev):
    """Extract core/ at a git revision into build-pi/determinism/core-REV."""
    sha = subprocess.run(["git", "-C", ROOT, "rev-parse", "--short", rev], check=True,
                         capture_output=True, text=True).stdout.strip()
    dest = OUT / f"core-{sha}"
    if not dest.exists():
        data = subprocess.run(["git", "-C", ROOT, "archive", sha, "core"], check=True, capture_output=True).stdout
        tmp = OUT / f"tmp-{sha}"
        shutil.rmtree(tmp, ignore_errors=True)
        with tarfile.open(fileobj=io.BytesIO(data)) as tar:
            tar.extractall(tmp, filter="data")
        (tmp / "core").rename(dest)
        shutil.rmtree(tmp)
    return dest, sha


def run(exe, names, prefix=()):
    """Run each scenario in its own process; return {name: [lines]}."""
    def one(name):
        args = [*prefix, str(exe), str(SUITE), "--only", name]
        for d in SEARCH:
            args += ["--search", str(d)]
        r = subprocess.run(args, capture_output=True, text=True)
        if r.returncode:
            return name, None, r.stderr.strip()
        return name, r.stdout.split("\n")[:-1], None

    results, errors = {}, {}
    jobs = max(1, (os.cpu_count() or 2) - 1)
    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        for name, lines, error in pool.map(one, names):
            if error:
                errors[name] = error
            else:
                results[name] = lines
    return results, errors


def parse_log(text):
    """selftest lines from a Pi log (FM16/Logs/fm16.log)."""
    results = {}
    for line in text.splitlines():
        m = LINE.search(line)
        if m:
            results.setdefault(m.group(1), []).append(m.group(0))
    return results


def compare(reference, other, label, names):
    bad = 0
    for name in names:
        a, b = reference.get(name), other.get(name)
        if b is None:
            print(f"  {name:20} {label}: missing")
            bad += 1
            continue
        if a == b:
            continue
        bad += 1
        for i, (x, y) in enumerate(zip(a, b)):
            if x != y:
                tick = LINE.search(x).group(2)
                print(f"  {name:20} {label}: first differs at checkpoint {i + 1} (tick {tick})")
                print(f"      reference {x}\n      {label:9} {y}")
                break
        else:
            print(f"  {name:20} {label}: {len(a)} vs {len(b)} checkpoints")
    return bad


def qemu_log(timeout):
    """Boot the Pi image in QEMU with selftest = quick and return its log."""
    image = ROOT / "build-pi" / "FM-16-OS-RaspberryPi.img"
    if not image.exists():
        sys.exit("build the image first: python3 pi/build.py")
    print("booting the Pi image in QEMU with selftest = quick", flush=True)
    sd = ROOT / "build-pi" / "qemu" / "sd.img"
    qemu = subprocess.Popen([sys.executable, str(ROOT / "pi" / "qemu.py"), "--fresh", "--set", "selftest = quick",
                             "--boot-wait", str(timeout), "--shots", "0", "--wait", "0"],
                            stdout=subprocess.DEVNULL)
    log, started = "", time.time()
    try:
        time.sleep(30)
        while qemu.poll() is None and time.time() - started < timeout:
            time.sleep(15)
            # The guest fdatasyncs each log line, so the card image is current.
            r = subprocess.run(["mtype", "-i", f"{sd}@@4M", "::/FM16/Logs/fm16.log"],
                               capture_output=True, text=True)
            log = r.stdout
            if "selftest done" in log:
                break
    finally:
        if qemu.poll() is None:
            qemu.send_signal(signal.SIGINT)  # qemu.py's cleanup quits QEMU
            qemu.wait(timeout=30)
    if "selftest done" not in log:
        sys.exit(f"QEMU did not finish the selftest in {timeout} s")
    print(f"QEMU finished in {time.time() - started:.0f} s")
    return log


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--tier", choices=["quick", "full"], default="full")
    p.add_argument("--only", action="append", default=[], help="run just this scenario (repeatable)")
    p.add_argument("--against", metavar="REV", action="append", default=[],
                   help="also build the core at this git revision and compare (repeatable)")
    p.add_argument("--x86_64", action="store_true", help="also build for x86_64 and run it under Rosetta")
    p.add_argument("--log", type=Path, action="append", default=[],
                   help="compare with selftest lines saved elsewhere: a Pi's FM16/Logs/fm16.log, or "
                        "build-pi/determinism/current.txt from another machine such as Windows (repeatable)")
    p.add_argument("--qemu", nargs="?", const=900, type=int, metavar="SECONDS",
                   help="boot the Pi image in QEMU with selftest = quick and compare (implies --tier quick)")
    args = p.parse_args()
    if args.qemu:
        args.tier = "quick"
    OUT.mkdir(parents=True, exist_ok=True)
    names = args.only or scenarios(args.tier)

    started = time.time()
    exe = build(ROOT / "core", "current")
    reference, errors = run(exe, names)
    for name, error in errors.items():
        print(f"  {name}: {error}")
    if errors:
        sys.exit("the reference run failed")
    (OUT / "current.txt").write_text("".join(l + "\n" for n in names for l in reference[n]))
    checkpoints = sum(len(v) for v in reference.values())
    print(f"reference: {len(names)} scenarios, {checkpoints} checkpoints, {time.time() - started:.0f} s")

    others = []
    for rev in args.against:
        core, sha = checkout_core(rev)
        results, errors = run(build(core, sha), names)
        others.append((f"core {sha}", results, errors))
    if args.x86_64:
        if platform.system() != "Darwin":
            sys.exit("--x86_64 uses Rosetta and needs macOS")
        if subprocess.run(["arch", "-x86_64", "/usr/bin/true"], capture_output=True).returncode:
            sys.exit("--x86_64 needs Rosetta: softwareupdate --install-rosetta")
        results, errors = run(build(ROOT / "core", "x86_64", "x86_64"), names, ["arch", "-x86_64"])
        others.append(("x86_64", results, errors))
    for log in args.log:
        others.append((log.name, parse_log(log.read_text(errors="replace")), {}))
    if args.qemu:
        log = qemu_log(args.qemu)
        (OUT / "qemu-fm16.log").write_text(log)
        others.append(("pi (qemu)", parse_log(log), {}))

    failed = 0
    for label, results, errors in others:
        for name, error in errors.items():
            print(f"  {name}: {label} failed: {error}")
        bad = compare(reference, results, label, [n for n in names if n not in errors]) + len(errors)
        safe = re.sub(r"\W+", "-", label)
        (OUT / f"{safe}.txt").write_text("".join(l + "\n" for n in names for l in results.get(n, [])))
        print(f"{label}: " + ("identical" if not bad else f"{bad} of {len(names)} scenarios differ")
              + f" ({sum(len(v) for v in results.values())} checkpoints)")
        failed += bad
    if not others:
        print("nothing to compare: pass --against, --x86_64, --pi-log or --qemu")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
