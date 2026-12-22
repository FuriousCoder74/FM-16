"""Convert RGB PNG or 24-bit BMP into tightly packed native Prism pixels."""
import argparse
import json
from pathlib import Path
import zlib
from outputs import check_outputs, write_output
from prism import convert, image, read_palette, words


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('source', type=Path)
    p.add_argument('-o','--output', type=Path, required=True)
    p.add_argument('--format', choices=['indexed4','indexed8','rgb565'], default='indexed8')
    group = p.add_mutually_exclusive_group()
    group.add_argument('--palette', type=Path, help='reuse a native palette')
    group.add_argument('--palette-out', type=Path, help='write the generated palette')
    p.add_argument('--reserve-zero', action='store_true', help='map transparent pixels to index zero')
    args = p.parse_args()
    try:
        inputs = {args.source.resolve()}
        if args.palette:
            inputs.add(args.palette.resolve())
        if args.format != 'rgb565' and not (args.palette or args.palette_out):
            p.error('indexed pixels need --palette or --palette-out')
        if args.format == 'rgb565' and args.palette_out:
            p.error('RGB565 does not use a palette')
        check_outputs([args.output]+([args.palette_out] if args.palette_out else []), inputs)
        w,h,pixels = image(args.source)
        colors = read_palette(args.palette) if args.palette else None
        data, colors = convert(w,h,pixels,args.format,colors,args.reserve_zero)
        if args.palette_out:
            write_output(args.palette_out, words(colors), inputs)
        write_output(args.output, data, inputs)
        print(json.dumps(dict(width=w,height=h,format=args.format,stride=len(data)//h,
                              vram_bytes=len(data), transparent_pixels=pixels.count(None))))
    except (ValueError, OSError, zlib.error) as error:
        p.error(str(error))


if __name__ == '__main__':
    main()
