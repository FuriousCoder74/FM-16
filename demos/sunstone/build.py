#!/usr/bin/env python3
"""Build Sunstone: art, world and tables, the executable, then the disk.

    python3 demos/sunstone/build.py [--out build/sunstone] [--disk build/Sunstone.f32]

Needs only Python 3. The game streams ART.BIN from a fixed sector, so the
build checks that the disk put it where the game expects.

The sources are FuryASM with two conveniences, expanded here before
assembly:

  .name:  .name        local labels, scoped to the last global label
  lv r0,NAME           ld r0,[r10],NAME-DRAM     (a variable)
  sv r0,NAME           st r0,[r10],NAME-DRAM
  lr r0,REG            ld r0,[r12],REG-MODEL     (a device register)
  sr r0,REG            st r0,[r12],REG-MODEL
  le r0,FIELD          ld r0,[r8],FIELD          (a field of the current entity)
  se r0,FIELD          st r0,[r8],FIELD
"""
import argparse
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SDK = ROOT / 'sdk'
SOURCES = ['main.asm', 'vars.inc', 'area.inc', 'hero.inc', 'ents.inc', 'ai.inc', 'hud.inc', 'sound.inc',
           'save.inc', 'text.inc']
ART_LBA = 200

SHORT = {
    'LV': 'ld {0},[r10],{1}-DRAM', 'SV': 'st {0},[r10],{1}-DRAM',
    'LR': 'ld {0},[r12],{1}-MODEL', 'SR': 'st {0},[r12],{1}-MODEL',
    'LE': 'ld {0},[r8],{1}', 'SE': 'st {0},[r8],{1}',
}


def preprocess(text, name):
    out = []
    scope = name.replace('.', '_')
    for n, raw in enumerate(text.splitlines(), 1):
        code, sep, comment = raw.partition(';')
        if '"' in code:                      # leave string directives alone
            out.append(raw)
            continue
        label = ''
        m = re.match(r'^(\s*[A-Za-z_]\w*:)(.*)$', code)
        if m:
            scope = m[1].strip()[:-1]
            label, code = m[1], m[2]
        m = re.match(r'^(\s*)\.([A-Za-z_]\w*):(.*)$', code)
        if m:
            code = f'{m[1]}{scope}__{m[2]}:{m[3]}'
        else:
            parts = code.split(None, 1)
            if parts and not parts[0].startswith('.') and len(parts) == 2:
                ops = re.sub(r'(?<![\w.])\.([A-Za-z_]\w*)', lambda k: f'{scope}__{k[1]}', parts[1])
                code = code[:len(code) - len(code.lstrip())] + parts[0] + ' ' + ops
        parts = code.split(None, 1)
        if parts and parts[0].upper() in SHORT and len(parts) == 2:
            a = [x.strip() for x in parts[1].split(',')]
            if len(a) != 2:
                sys.exit(f'{name}:{n}: {parts[0]} takes two operands')
            code = ' ' + SHORT[parts[0].upper()].format(*a)
        out.append(label + code + (sep + comment if sep else ''))
    return '\n'.join(out) + '\n'


def run(*args):
    subprocess.run([sys.executable, *map(str, args)], check=True, cwd=ROOT)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--out', type=Path, default=ROOT / 'build' / 'sunstone')
    parser.add_argument('--disk', type=Path, default=ROOT / 'build' / 'Sunstone.f32')
    parser.add_argument('--test', action='store_true',
                        help='test build: starts a new game at once and reports progress')
    parser.add_argument('--start', type=int, default=0, metavar='AREA',
                        help='test build: start in this area (1-5 dungeons) with every item')
    parser.add_argument('--room', type=int, default=-1, help=argparse.SUPPRESS)
    parser.add_argument('--hold', type=int, default=0, help=argparse.SUPPRESS)
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    subprocess.run([sys.executable, HERE / 'assets.py', out], check=True, cwd=HERE)
    for name in SOURCES:
        (out / name).write_text(preprocess((HERE / name).read_text(), name))
    (out / 'options.inc').write_text(f'.equ TEST,{int(args.test)}\n.equ TEST_START,{args.start}\n.equ TEST_HOLD,{args.hold}\n.equ TEST_ROOM,{args.room & 0xFFFF}\n'
                                  f'.equ TEST_GEAR,{int(args.start > 0 or args.room >= 0)}\n')
    exe = out / 'sunstone.exe'
    exe.unlink(missing_ok=True)
    run(SDK / 'furypack.py', 'pack', out / 'main.asm', exe, '--map', out / 'sunstone.map')
    disk = args.disk.resolve()
    disk.unlink(missing_ok=True)
    run(SDK / 'disk.py', '--exe', exe, disk,
        '--raw', f'ART.BIN={out / "art.bin"}', '--raw', f'WORLD.BIN={out / "world.bin"}',
        '--raw', f'SAVE.DAT={out / "save.bin"}')
    listing = subprocess.run([sys.executable, SDK / 'furydisk.py', 'check', '--json', disk],
                             check=True, cwd=ROOT, capture_output=True, text=True).stdout
    files = {f['name']: f for f in json.loads(listing)['files']}
    if files['ART.BIN']['lba'] != ART_LBA:
        sys.exit(f"ART.BIN is at LBA {files['ART.BIN']['lba']}, the game reads {ART_LBA}")
    world_lba = files['WORLD.BIN']['lba']
    print(f'{disk.relative_to(ROOT) if disk.is_relative_to(ROOT) else disk}: '
          f'BOOT.EXE {files["BOOT.EXE"]["bytes"]} bytes, ART.BIN {files["ART.BIN"]["bytes"]} bytes, '
          f'WORLD.BIN at LBA {world_lba}')


if __name__ == '__main__':
    main()
