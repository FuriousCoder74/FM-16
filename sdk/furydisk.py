"""Inspect and edit copies of flat SDK FuryDisk images. Use disk.py to build one."""
import argparse
import json
from pathlib import Path

from disk import (tree, contents, SECTORS, CLUSTER, CLUSTER_LIMIT, FIRST_RESOURCE, LINK, RECORD, ROOT, SECTOR,
                  Entry, catalog, cluster_count, read_disk, report, resource_name)
from outputs import write_output


def allocate(files, name, size):
    slots = {e.slot for e in files.values()}
    slot = next((i for i in range(1, CLUSTER//RECORD.size) if i not in slots), None)
    if slot is None:
        raise ValueError('directory full')
    start = FIRST_RESOURCE
    for entry in sorted(files.values(), key=lambda e: e.cluster):
        if not entry.slot:
            continue
        if start + cluster_count(size) <= entry.cluster:
            break
        start = entry.clusters.stop
    if start + cluster_count(size) > CLUSTER_LIMIT:
        raise ValueError('no contiguous space for resource')
    return Entry(name, slot, start, size)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='command', required=True)
    for command in ('check', 'list', 'extract', 'replace', 'add', 'delete'):
        cmd = commands.add_parser(command)
        cmd.add_argument('image', type=Path)
        if command in ('check','list','extract'):
            cmd.add_argument('--tree', action='store_true', help='inspect native FuryOS directories and chains')
        if command in ('check', 'list'):
            cmd.add_argument('--json', action='store_true')
        else:
            cmd.add_argument('name')
            if command in ('replace', 'add'):
                cmd.add_argument('file', type=Path)
            cmd.add_argument('output', type=Path, help='new path, must not already exist')
    args = parser.parse_args()
    try:
        if getattr(args,'tree',False):
            with args.image.open('rb') as stream:
                disk=stream.read(SECTORS*SECTOR+1)
            files=tree(disk)
            if args.command=='extract':
                row=files.get(args.name.upper())
                if not row or row['flags']&1 or args.output.exists() or args.output.is_symlink():
                    raise ValueError('expected a file and a new output path')
                write_output(args.output, contents(disk,row['clusters'],row['bytes']), {args.image.resolve()})
            elif args.json:
                print(json.dumps(files,sort_keys=True))
            else:
                if args.command=='list':
                    for row in files.values():
                        print('{name:24} {bytes:8} bytes  flags {flags}  time {timestamp}'.format(**row))
                print(f'FuryFS1 OK  {len(files)} entries')
            return
        disk, files = read_disk(args.image)
        if args.command in ('check', 'list'):
            info = report(files)
            if args.json:
                print(json.dumps(info, sort_keys=True))
                return
            if args.command == 'list':
                for row in info['files']:
                    print('{name:12}  LBA {lba:5}  {bytes:8} bytes  {clusters:5} clusters'.format(**row))
            print('FuryFS1 OK  {file_bytes} file bytes  {free_resource_bytes} resource bytes free  '
                  '{free_slots} slots free'.format(**info))
            return
        name = resource_name(args.name)
        entry = files.get(name)
        if args.output.exists() or args.output.is_symlink():
            raise ValueError(f'choose a new output path: {args.output}')
        if args.command == 'add':
            if entry:
                raise ValueError(f'already present: {name}')
        elif not entry:
            raise ValueError(f'file not found: {name}')
        if args.command == 'extract':
            write_output(args.output, disk[entry.start:entry.start+entry.size], {args.image.resolve()})
            return
        if name == 'BOOT.EXE':
            raise ValueError('use disk.py to package BOOT.EXE')
        inputs = {args.image.resolve()}
        if args.command == 'delete':
            pos = ROOT + entry.slot * RECORD.size
            disk[pos:pos+RECORD.size] = bytes(RECORD.size)
            for c in entry.clusters:
                LINK.pack_into(disk, SECTOR + c * LINK.size, 0)
            size = len(entry.clusters) * CLUSTER
            disk[entry.start:entry.start+size] = bytes(size)
        else:
            inputs.add(args.file.resolve())
            with args.file.open('rb') as stream:
                data = stream.read(len(disk)+1)
            if not entry:
                entry = allocate(files, name, len(data))
            entry.write(disk, data)
        catalog(disk)
        write_output(args.output, disk, inputs)
    except (ValueError, OSError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
