#!/usr/bin/env python3
"""Play Apex Circuit with its test driver and check the machine stays healthy.

    python3 demos/apex/checks.py BUILD_DIR

Builds the --autopilot variant, which starts a game by itself and steers
with the same inputs a player has. The debugger runs it through the
qualifying lap and the first race lap, then checks that both cores are
fault free, Prism and Clover report no errors, the car qualified, the lap
counters advanced and the game state is sane.
"""
import json
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
LIMIT = 3_000_000_000      # master ticks allowed for each stage


def main():
    build = Path(sys.argv[1]).resolve()
    out = build / 'apex-auto'
    disk = out / 'Apex.f32'
    subprocess.run([sys.executable, HERE / 'build.py', '--autopilot', '--out', out, '--disk', disk],
                   check=True, stdout=subprocess.DEVNULL)
    script = '\n'.join([
        f'watch QTIME {LIMIT}', 'peek QTIME 2',
        f'watch PLAP {LIMIT}', 'peek PLAP 2', 'peek GRID 2', 'peek SCORE 2', 'peek TIME 2',
        'peek NCAND 2', 'state', 'quit']) + '\n'
    result = subprocess.run([build / 'furydbg', build / 'furyos.bin', '--disk', disk,
                             '--map', out / 'apex.map'], input=script, text=True,
                            capture_output=True, check=True)
    replies = [json.loads(line) for line in result.stdout.splitlines()]
    words = [r['bytes'][0] | r['bytes'][1] << 8 for r in replies if 'bytes' in r]
    stops = [r for r in replies if r.get('reason') not in (None, 'state')]
    state = replies[-1]
    qtime, plap, grid, score, time_left, ncand = words
    problems = []
    if any(s['reason'] != 'watch' for s in stops):
        problems.append(f'a stage did not finish within {LIMIT} ticks')
    for i, cpu in enumerate(state['cpu']):
        if cpu['fault']:
            problems.append(f'core {i} fault {cpu["fault"]} at pc {cpu["pc"]:#x}')
    if state['video']['error']:
        problems.append(f'Prism VIDEO_ERR {state["video"]["error"]:#x}')
    if state['audio']['error']:
        problems.append(f'Clover SOUND_ERR {state["audio"]["error"]:#x}')
    if not 2400 <= qtime <= 4500:
        problems.append(f'qualifying lap of {qtime} frames is implausible')
    if not 1 <= grid <= 8:
        problems.append(f'grid slot {grid} after qualifying')
    if plap != 1:
        problems.append(f'{plap} race laps counted after the first')
    if not score or not time_left:
        problems.append(f'score {score}, time left {time_left}')
    if not 1 <= ncand <= 40:
        problems.append(f'{ncand} sprites on screen')
    print(f'qualifying {qtime / 60:.1f} s, grid {grid}, first race lap done with '
          f'{time_left / 60:.1f} s left, score {score * 10}, {ncand} sprites')
    if problems:
        sys.exit('\n'.join(problems))


if __name__ == '__main__':
    main()
