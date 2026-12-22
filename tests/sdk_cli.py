from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def cli(tool, *args, fails=False):
    result = subprocess.run([sys.executable, ROOT / 'sdk' / tool, *args],
                            capture_output=True, text=True)
    if (result.returncode != 0) != fails or 'Traceback' in result.stderr:
        raise AssertionError(f'{result.args}: {result.returncode} {result.stderr}')
    return result.stdout
