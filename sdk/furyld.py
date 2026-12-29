"""Link FM16OBJ modules in order and package a FuryOS executable and map."""
import argparse
from pathlib import Path

from boot import pack, version_option
from furyasm import regions
from objects import load
from validation import require
from outputs import check_outputs, write_output


def link(paths, entry=None, *, version=1):
    image, exports, symbols, modules = {}, {}, {}, []
    for index, path in enumerate(paths):
        obj, sections = load(path)
        starts = {}
        for bank, data in sections.items():
            buf = image.setdefault(bank, bytearray())
            if len(buf) % 2:
                buf.append(0)
            starts[bank] = len(buf)
            require(len(buf)+len(data) <= regions[bank][1], f'{path}: {bank} overflow')
            buf.extend(data)
        local = {}
        for name, (bank, offset) in obj['labels'].items():
            address = regions[bank][0] + starts[bank] + offset
            local[name] = address
            if name in obj['exports']:
                require(name not in exports, f'{path}: duplicate export {name}')
                exports[name] = address
                symbols[name] = address
            else:
                symbols[f'{index}.{name}'] = address
        modules.append((path, obj, starts, local))
    if entry:
        require(exports.get(entry.upper()) == 0, f'entry {entry} must be exported at PRAM zero')
    for path, obj, starts, local in modules:
        for name in obj['imports']:
            require(name in exports, f'{path}: unresolved import {name}')
            local[name] = exports[name]
        for bank, offset, kind, name in obj['relocations']:
            target = local[name]
            pos = starts[bank] + offset
            if kind == 'PC16':
                require(target < len(image['PRAM']) and target % 2 == 0,
                        f'{path}: {name} must be an aligned PRAM label')
                delta = (target - pos - 2) // 2
                require(-32768 <= delta <= 32767, f'{path}: branch out of range: {name}')
                target = delta & 65535
            elif kind == 'HI16':
                target >>= 16
            elif kind == 'LO16':
                target &= 65535
            require(target <= 65535, f'{path}: {name} needs explicit low/high address halves')
            image[bank][pos:pos+2] = target.to_bytes(2, 'little')
    symbol_map = ''.join(f'{addr:06x} {name}\n' for name, addr in sorted(symbols.items()))
    return pack(image, version=version), symbol_map.encode()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    version_option(parser)
    parser.add_argument('modules', nargs='+', type=Path)
    parser.add_argument('-o', '--output', type=Path, required=True)
    parser.add_argument('--entry', help='verify an exported symbol at PRAM zero')
    args = parser.parse_args()
    try:
        inputs = {path.resolve() for path in args.modules}
        symbol_path = args.output.with_suffix('.map')
        check_outputs([args.output, symbol_path], inputs)
        exe, symbols = link(args.modules, args.entry, version=args.exe_version)
        write_output(args.output, exe, inputs)
        write_output(symbol_path, symbols, inputs)
    except (ValueError, OSError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
