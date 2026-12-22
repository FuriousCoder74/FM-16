"""Deduplicate a native sheet into Prism tile art and four-byte map entries."""
from pathlib import Path
import argparse
import json
from prism import tiles, LAYER_BITS
from outputs import check_outputs, write_output


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('source', type=Path)
    p.add_argument('--width', required=True, type=int)
    p.add_argument('--format', choices=LAYER_BITS, default='indexed8')
    p.add_argument('--bank', type=int, default=0)
    p.add_argument('--tile', type=int, choices=(8,16), default=8)
    p.add_argument('--dedup-flips', action='store_true')
    p.add_argument('--atlas', type=Path, required=True)
    p.add_argument('--map', type=Path, required=True)
    args = p.parse_args()
    try:
        inputs = {args.source.resolve()}
        check_outputs([args.atlas, args.map], inputs)
        if args.width <= 0:
            p.error('expected positive width')
        bits = LAYER_BITS[args.format]
        with args.source.open('rb') as stream:
            raw = stream.read((255*args.tile)**2*bits//8+1)
        height = len(raw)*8//(args.width*bits)
        art, entries = tiles(raw, args.width, height, args.tile, args.dedup_flips, args.format, args.bank)
        write_output(args.atlas, art, inputs)
        write_output(args.map, entries, inputs)
        print(json.dumps(dict(unique=len(art)*8//(args.tile**2*bits), columns=args.width//args.tile,
                              rows=height//args.tile, vram_bytes=len(art)+len(entries),
                              bytes_saved=len(raw)-len(art)-len(entries))))
    except (ValueError, OSError) as error:
        p.error(str(error))


if __name__ == '__main__':
    main()
