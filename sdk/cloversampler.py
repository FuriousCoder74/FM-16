"""Copy a saved CloverSampler take onto a new disk with the current recorder."""
import argparse
from pathlib import Path
import struct

from clovertracker import load_sample
from disk import read_disk, SECTOR, SUPER


def refresh(source, template, destination, name=None):
    with source.open('rb') as stream:
        if stream.read(len(SUPER)) != SUPER:
            raise ValueError('choose a saved CloverSampler disk')
    pcm = load_sample(source, name)
    image, entries = read_disk(template)
    for name, sector, size in [('CAPTURE.PCM', 200, 44100), ('PANEL.IMG', 288, 256000),
                               ('TAKE.LEN', 788, 2)]:
        entry = entries.get(name)
        if not entry or entry.start != sector * SECTOR or entry.size != size:
            raise ValueError('expected the current CloverSampler template')
    take = entries['CAPTURE.PCM']
    image[take.start:take.start + take.size] = pcm.ljust(take.size, b'\0')
    struct.pack_into('<H', image, entries['TAKE.LEN'].start, len(pcm))
    with destination.open('xb') as out:
        out.write(image)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('destination', type=Path, help='new .f32 file')
    parser.add_argument('--take', help='PCM filename on a recording disk')
    parser.add_argument('--template', type=Path,
                        default=Path(__file__).resolve().parents[1]/'build'/'CloverSampler.f32')
    args = parser.parse_args()
    try:
        refresh(args.source, args.template, args.destination, args.take)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
