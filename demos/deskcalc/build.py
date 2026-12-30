"""Build the calculator independently of the desktop."""

from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parents[1] / "sdk"), str(HERE)]

import disk
from furydesk import application
from keypad import calculator, calc_tiles
from outputs import check_outputs, write_output


def build(output):
    exe = application(HERE / "calculator.inc", {"calc_buttons": calculator()}, calc_tiles())
    targets = [output / "DeskCalc.exe", output / "DeskCalc.f32"]
    check_outputs(targets, set())
    for path, data in zip(targets, (exe, disk.build(exe, [], set()))):
        write_output(path, data, set())


if __name__ == "__main__":
    build(Path(sys.argv[1]))
