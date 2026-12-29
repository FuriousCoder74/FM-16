"""Pack or inspect a native executable for the current FuryOS ROM."""
import argparse
import json
from pathlib import Path

from boot import BANKS, inspect_exe, pack, read_exe, version_option, preload_limit
from outputs import check_outputs, write_output
from disk import read_boot, read_disk, report as disk_report
from furyasm import assemble, disassemble, regions, symbol_bytes


def inspect_image(path, disk=False, budget=False, symbols=None, listing=False):
    if disk and budget:
        raw, files = read_disk(path)
        boot = files['BOOT.EXE']
        image = raw[boot.start:boot.start+boot.size]
    else:
        image = read_boot(path) if disk else read_exe(path)
    report = inspect_exe(image)
    if budget:
        used = {}
        for segment in report['segments']:
            name=segment['region']
            used[name]=used.get(name,0)+segment['bytes']
        report['preload'] = [dict(region=name,address=regions[name][0],capacity=preload_limit(name),
                                  loaded=used.get(name,0),available=preload_limit(name)-used.get(name,0))
                             for name in BANKS]
        if disk:
            report['disk'] = disk_report(files)
    labels = {}
    if symbols:
        report['symbols'] = {}
        for line in symbols.read_text().splitlines():
            value, name = line.split()
            address = int(value,16)
            if name in report['symbols']:
                raise ValueError(f'duplicate map symbol: {name}')
            report['symbols'][name] = address
            labels.setdefault(address,[]).append(name)
    if listing:
        code = report['segments'][0]
        if code['address'] or code.get('zero_fill') or sum(
                s['region']=='PRAM' for s in report['segments']) != 1:
            raise ValueError('linear listing requires one PRAM section at zero')
        start = code['file_offset']
        data = image[start:start+code['bytes']]
        report['listing'] = [dict(address=pc,symbols=labels.get(pc,[]),text=text)
                             for pc,text in disassemble(data)]
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='command', required=True)
    create = commands.add_parser('pack', help='assemble sections into BOOT.EXE')
    version_option(create)
    create.add_argument('source', type=Path)
    create.add_argument('output', type=Path)
    create.add_argument('--map', type=Path, help='also write the assembly symbol map')
    inspect = commands.add_parser('inspect', help='validate and list boot segments')
    inspect.add_argument('source', type=Path)
    inspect.add_argument('--disk', action='store_true', help='check the boot chain in a FuryDisk image')
    inspect.add_argument('--json', action='store_true', help='report byte counts and addresses as integers')
    inspect.add_argument('--budget', action='store_true', help='report preload capacity and check disk allocation')
    inspect.add_argument('--map', type=Path, help='load a matching symbol map')
    inspect.add_argument('-d','--disassemble', action='store_true', help='list all PRAM, including data and padding')
    args = parser.parse_args()
    try:
        if args.command == 'pack':
            inputs = set()
            sections, symbols = assemble(args.source, inputs)
            if args.map:
                check_outputs([args.output, args.map], inputs)
            write_output(args.output, pack(sections, version=args.exe_version), inputs)
            if args.map:
                write_output(args.map, symbol_bytes(symbols), inputs)
            return
        report = inspect_image(args.source,args.disk,args.budget,args.map,args.disassemble)
        if args.json:
            print(json.dumps(report, sort_keys=True))
            return
        print('FM16 v{version}  {bytes} bytes  entry {entry:#08x}  SP {stack:#08x}'.format(**report))
        for segment in report['segments']:
            print('{region:4}  file +{file_offset:5} -> {address:#08x}  '
                  '{bytes:6} / {capacity:7} bytes'.format(**segment))
        if args.budget:
            print('Preload only, before runtime allocations')
            for row in report['preload']:
                print('{region:4}  loaded {loaded:7}  available {available:7}'.format(**row))
            if args.disk:
                print('Disk  {file_bytes} file bytes  {free_resource_bytes} resource bytes free'
                      .format(**report['disk']))
        for name, address in report.get('symbols',{}).items():
            print(f'{address:06x}  {name}')
        for row in report.get('listing',[]):
            print('{address:06x}  {text:28}'.format(**row), ' '.join(row['symbols']))
    except (ValueError, OSError, SyntaxError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
