#!/usr/bin/env python3
"""Build Apex Circuit: art and tables, the executable, then the disk.

    python3 demos/apex/build.py [--out build/apex] [--disk build/Apex.f32]

Needs only Python 3. The guest streams ART.BIN from a fixed sector, so the
build checks that the disk put it where the program expects.
"""
import argparse
import json
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SDK = ROOT / 'sdk'
SOURCES = ['main.asm', 'vars.inc', 'game.inc', 'road.inc', 'sprites.inc', 'hud.inc',
           'sound.inc', 'strings.inc']
ART_LBA = 200


def run(*args):
    subprocess.run([sys.executable, *map(str, args)], check=True, cwd=ROOT)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--out', type=Path, default=ROOT / 'build' / 'apex')
    parser.add_argument('--disk', type=Path, default=ROOT / 'build' / 'Apex.f32')
    parser.add_argument('--autopilot', action='store_true',
                        help='test build: the car drives itself once the race starts')
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    run(HERE / 'assets.py', out)
    for name in SOURCES:
        shutil.copyfile(HERE / name, out / name)
    (out / 'options.inc').write_text(f'.equ AUTOPILOT,{int(args.autopilot)}\n')
    exe = out / 'apex.exe'
    exe.unlink(missing_ok=True)
    run(SDK / 'furypack.py', 'pack', out / 'main.asm', exe, '--map', out / 'apex.map')
    disk = args.disk.resolve()
    disk.unlink(missing_ok=True)
    run(SDK / 'disk.py', '--exe', exe, disk,
        '--raw', f'ART.BIN={out / "art.bin"}', '--raw', f'SCORES.DAT={out / "scores.bin"}')
    listing = subprocess.run([sys.executable, SDK / 'furydisk.py', 'check', '--json', disk],
                             check=True, cwd=ROOT, capture_output=True, text=True).stdout
    files = {f['name']: f for f in json.loads(listing)['files']}
    if files['ART.BIN']['lba'] != ART_LBA:
        sys.exit(f"ART.BIN is at LBA {files['ART.BIN']['lba']}, the guest reads {ART_LBA}")
    print(f'{disk.relative_to(ROOT) if disk.is_relative_to(ROOT) else disk}: '
          f'BOOT.EXE {files["BOOT.EXE"]["bytes"]} bytes, ART.BIN {files["ART.BIN"]["bytes"]} bytes')


if __name__ == '__main__':
    main()
