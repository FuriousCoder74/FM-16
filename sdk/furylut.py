"""Generate a complete Prism lookup SRAM image, source index first."""
import argparse
from fractions import Fraction
from pathlib import Path

from furyasm import regions
from outputs import write_output
from prism import matcher, read_palette

INDEX = {'source': lambda a,b:a, 'destination': lambda a,b:b,
         'add': lambda a,b:min(a+b,255), 'multiply': lambda a,b:(a*b+127)//255,
         'xor': lambda a,b:a^b}


def table(operation, colors=None, opacity=Fraction(1,2), key=None):
    if operation in INDEX and colors is None:
        combine = INDEX[operation]
    else:
        if colors is None or len(colors) != 256 or operation not in ('alpha','add','multiply'):
            raise ValueError('palette blending needs 256 entries and alpha, add or multiply')
        if not 0 <= opacity <= 1:
            raise ValueError('opacity must be in [0,1]')
        match = matcher(colors)
        num, den = opacity.numerator, opacity.denominator

        def blend(a, b, maximum):
            if operation == 'add':
                return min(maximum, a+b)
            if operation == 'multiply':
                return (a*b+maximum//2)//maximum
            return (a*num+b*(den-num)+den//2)//den

        def combine(src, dst):
            a,b = colors[src], colors[dst]
            return match((blend(a>>11,b>>11,31)<<11) |
                         (blend((a>>5)&63,(b>>5)&63,63)<<5) | blend(a&31,b&31,31))
    result = bytes(d if s == key else combine(s,d) for s in range(256) for d in range(256))
    if len(result) != regions['LUT'][1]:
        raise ValueError('table size disagrees with hardware registry')
    return result


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--operation', required=True, choices=[*INDEX, 'alpha'])
    p.add_argument('--palette', type=Path, help='perform arithmetic in RGB565')
    p.add_argument('--opacity', help='alpha source weight, default 0.5')
    p.add_argument('--key', type=int, help='transparent source index')
    p.add_argument('-o','--output', required=True, type=Path)
    args = p.parse_args()
    try:
        if args.opacity is not None and args.operation != 'alpha':
            p.error('opacity applies only to alpha')
        if args.key is not None and not 0 <= args.key <= 255:
            p.error('key must be an index from 0 to 255')
        colors = read_palette(args.palette) if args.palette else None
        data = table(args.operation, colors, Fraction(args.opacity or '0.5'), args.key)
        write_output(args.output, data, {args.palette.resolve()} if args.palette else set())
        print(f'{args.operation}: {len(data)} bytes')
    except (ValueError, OSError, ZeroDivisionError) as error:
        p.error(str(error))


if __name__ == '__main__':
    main()
