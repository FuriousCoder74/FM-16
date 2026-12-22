"""Verify the actual assembled system ROM against the source pixel art."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'firmware'))
from indicators import frame

rom = Path(sys.argv[1]).read_bytes()
if len(rom) != 32768:
    sys.exit('Unexpected ROM size')
seen = set()
for kind in range(1, 16):
    start = 0x4000 + 512 * (kind - 1)
    frames = [rom[start+i*128:start+(i+1)*128] for i in range(4)]
    if len(set(frames)) != 4 or tuple(frames) in seen:
        sys.exit(f'Duplicate artwork for indicator {kind:X}')
    seen.add(tuple(frames))
    for phase, data in enumerate(frames):
        if data != frame(kind, phase):
            sys.exit(f'Stale indicator {kind:X}, frame {phase}. Regenerate firmware/assets.inc')
