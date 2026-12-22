"""Disassemble Gemini-16 binaries with the shared FuryASM decoder."""
import argparse
from pathlib import Path
from furyasm import listing


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('binary', type=Path)
    p.add_argument('base', type=lambda s:int(s,0), default=0, nargs='?')
    p.add_argument('--source', action='store_true', help='print reassemblable source for PRAM or ROM')
    p.add_argument('--strict', action='store_true', help='reject invalid or incomplete instructions')
    args = p.parse_args()
    try:
        listing(args.binary, args.base, args.source, args.strict)
    except (ValueError, OSError) as error:
        p.error(str(error))


if __name__ == '__main__':
    main()
