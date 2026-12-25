#!/usr/bin/env python3
"""Run Sunstone headless and check that the game and the machine stay healthy.

    python3 demos/sunstone/checks.py BUILD_DIR

Two runs under the debugger:

  title    the release build boots to its title screen with the art and
           world loaded;
  dungeon  a test build starts at the door of the Mossy Crypt with every
           item and holds Up. Wren walks north, opens the locked door with
           a key and stops in the next room, whose shutters close behind
           monsters.

Each run must finish with both cores fault free and no Prism or Clover
error.
"""
import json
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
BOOT = 90_000_000          # master ticks to reach the title
MARCH = 400_000_000        # master ticks for the walk through the crypt
UP = 1


def build(build_dir, name, *flags):
    out = build_dir / f'sunstone-{name}'
    disk = out / 'Sunstone.f32'
    subprocess.run([sys.executable, HERE / 'build.py', '--out', out, '--disk', disk, *flags],
                   check=True, stdout=subprocess.DEVNULL)
    return out, disk


def debug(build_dir, out, disk, ticks, names):
    script = [f'run {ticks}'] + [f'peek {n} 2' for n in names] + ['state', 'quit']
    result = subprocess.run([build_dir / 'furydbg', build_dir / 'furyos.bin', '--disk', disk,
                             '--map', out / 'sunstone.map'], input='\n'.join(script) + '\n',
                            text=True, capture_output=True, check=True)
    replies = [json.loads(line) for line in result.stdout.splitlines()]
    words = [r['bytes'][0] | r['bytes'][1] << 8 for r in replies if 'bytes' in r]
    return dict(zip(names, words)), replies[-1]


def health(label, state, problems):
    for i, cpu in enumerate(state['cpu']):
        if cpu['fault']:
            problems.append(f'{label}: core {i} fault {cpu["fault"]} at pc {cpu["pc"]:#x}')
    if state['video']['error']:
        problems.append(f'{label}: Prism VIDEO_ERR {state["video"]["error"]:#x}')
    if state['audio']['error']:
        problems.append(f'{label}: Clover SOUND_ERR {state["audio"]["error"]:#x}')


def main():
    build_dir = Path(sys.argv[1]).resolve()
    problems = []

    out, disk = build(build_dir, 'title')
    v, state = debug(build_dir, out, disk, BOOT, ['GSTATE', 'MTRACK', 'FRAME'])
    health('title', state, problems)
    if v['GSTATE'] != 0:
        problems.append(f'title: game state {v["GSTATE"]} instead of the title')
    if v['MTRACK'] == 0xFFFF:
        problems.append('title: no music started')
    if v['FRAME'] < 30:
        problems.append(f'title: only {v["FRAME"]} frames ran')

    out, disk = build(build_dir, 'dungeon', '--test', '--start', '1', '--hold', str(UP))
    names = ['GSTATE', 'AREA', 'SCRIDX', 'NKEYS', 'HP', 'SPRCNT', 'SPAWNED']
    w, state = debug(build_dir, out, disk, MARCH, names)
    health('dungeon', state, problems)
    if (w['AREA'], w['SCRIDX']) != (1, 4):
        problems.append(f'dungeon: reached area {w["AREA"]} screen {w["SCRIDX"]}, expected 1, 4')
    if w['NKEYS'] != 8:
        problems.append(f'dungeon: {w["NKEYS"]} keys left, expected one used')
    if w['GSTATE'] not in (1, 6, 7):
        problems.append(f'dungeon: game state {w["GSTATE"]}')
    if not w['SPAWNED']:
        problems.append('dungeon: no monsters in the second room')
    if not 1 <= w['SPRCNT'] <= 64:
        problems.append(f'dungeon: {w["SPRCNT"]} sprites')

    print(f'title after {v["FRAME"]} frames; crypt screen {w["SCRIDX"]} reached with {w["NKEYS"]} keys, '
          f'{w["HP"] / 2:g} hearts, {w["SPAWNED"]} monsters, {w["SPRCNT"]} sprites')
    if problems:
        sys.exit('\n'.join(problems))


if __name__ == '__main__':
    main()
