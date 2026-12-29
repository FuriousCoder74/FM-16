"""Measure explicit ROM padding and optional boot timings from this checkout."""
import argparse
import json
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'sdk'))
from furyasm import assemble


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, help='verify the built ROM and time boots with FuryDbg')
    args = parser.parse_args()
    gaps = []
    sections, symbols = assemble(ROOT / 'firmware/boot.asm', padding=gaps)
    rom = sections['ROM']
    if len(rom) != 32768:
        parser.error('expected a 32 KiB ROM')
    for _, start, length in gaps:
        print(f'{start:06x}..{start+length-1:06x}  {length:4} bytes')
    free = sum(length for _, _, length in gaps)
    print(f'{len(rom)-free} bytes used, {free} bytes of .org padding')
    if args.build:
        if (args.build / 'furyos.bin').read_bytes() != rom:
            parser.error('rebuild furyos.bin before measuring')
        debugger = args.build / ('furydbg.exe' if sys.platform == 'win32' else 'furydbg')
        for name, address, options in [('Prompt', symbols['LOOP'], []),
                                       ('Diagnostics', 0, ['--disk', 'Diagnostics.f32'])]:
            result = subprocess.check_output(
                [debugger.resolve(), 'furyos.bin', *options], cwd=args.build,
                input=f'until 0 {address:#x} 50000000\n', text=True)
            state = json.loads(result)
            if state['reason'] != 'until' or state['pc'] != address:
                parser.error(f'{name} failed to reach {address:#x}')
            print(f'{name} reached {address:#08x} at {state["ticks"]} ticks')


if __name__ == '__main__':
    main()
