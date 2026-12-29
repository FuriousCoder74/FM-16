"""Build the contiguous FuryDisk boot profile described in decisions 011 and 012."""
import argparse
from pathlib import Path
from struct import Struct, pack as encode
from dataclasses import dataclass

from boot import MAX_V2, SECTOR, inspect_exe, pack, read_exe, version_option
from outputs import check_outputs, write_output
from furyasm import assemble

SECTORS = 65536
CLUSTER = 4 * SECTOR
ROOT = 68 * SECTOR
BOOT = ROOT + CLUSTER
SUPER = encode('<8sHHIHHHH', b'FURYFS1', 1, SECTOR, SECTORS, 1, 64, 2, 68)
RECORD = Struct('<12sBBHI12x')
LINK = Struct('<H')
END = 0xffff
# FORMAT YES reserves FAT entries 0 and 1 and terminates the empty root at 2.
# All bytes after this prefix are zero on a fresh volume.
EMPTY_PREFIX = SUPER.ljust(SECTOR, b'\0') + encode('<3H', 0xfffe, 0xfffe, END)
FIRST_RESOURCE = 35
CLUSTER_LIMIT = 2 + (SECTORS * SECTOR - ROOT) // CLUSTER
FAT_END = SECTOR + 64 * SECTOR


def cluster_offset(number):
    return ROOT + (number - 2) * CLUSTER


def cluster_count(size):
    return (size + CLUSTER - 1) // CLUSTER


def first_resource(boot_size):
    return max(FIRST_RESOURCE, 3 + cluster_count(boot_size))


def resource_name(name):
    if (not name.isascii() or not name.isprintable() or not 1 <= len(name) <= 12
            or name.strip() != name or name in ('.','..') or any(c in name for c in '/\\:')):
        raise ValueError(f'invalid resource name: {name!r}')
    return name.upper()


@dataclass(frozen=True)
class Entry:
    name: str
    slot: int
    cluster: int
    size: int

    @property
    def start(self):
        return cluster_offset(self.cluster)

    @property
    def clusters(self):
        return range(self.cluster, self.cluster + cluster_count(self.size))

    def write(self, disk, data):
        if len(data) != self.size or not self.size or self.clusters.stop > CLUSTER_LIMIT:
            raise ValueError(f'{self.name}: empty, mismatched or oversized resource')
        for c in self.clusters:
            LINK.pack_into(disk, SECTOR + c * LINK.size, c+1 if c+1 < self.clusters.stop else END)
        RECORD.pack_into(disk, ROOT + self.slot * RECORD.size, self.name.encode('ascii'), 0, 0,
                         self.cluster, self.size)
        disk[self.start:self.start+self.size] = data


def boot_links(size):
    last = 2 + cluster_count(size)
    yield 2, END
    for cluster in range(3, last + 1):
        yield cluster, cluster + 1 if cluster < last else END


def boot_size(prefix):
    if len(prefix) < BOOT or not prefix.startswith(SUPER):
        raise ValueError('invalid FuryFS1 superblock')
    name, flags, reserved, first, size = RECORD.unpack_from(prefix, ROOT)
    if (name, flags, reserved, first) != (b'BOOT.EXE'.ljust(12, b'\0'), 0, 0, 3):
        raise ValueError('expected BOOT.EXE in root slot zero at cluster 3')
    if not 2 * SECTOR <= size <= MAX_V2 or size % SECTOR:
        raise ValueError('invalid BOOT.EXE directory length')
    for cluster, expected in boot_links(size):
        if LINK.unpack_from(prefix, SECTOR + cluster * LINK.size)[0] != expected:
            raise ValueError(f'invalid FAT link at cluster {cluster}')
    return size


def read_boot(path):
    """Read only the boot metadata and executable inspected by the native loader."""
    with path.open('rb') as stream:
        if stream.seek(0, 2) != SECTORS * SECTOR:
            raise ValueError('expected a 32 MiB FuryDisk image')
        stream.seek(0)
        size = boot_size(stream.read(BOOT))
        image = stream.read(size)
        if len(image) != size:
            raise ValueError('truncated BOOT.EXE')
        return image


def inspect_disk(path):
    return inspect_exe(read_boot(path))


def tree(disk, details=False):
    """Walk a native volume, checking ownership including the parent links."""
    if len(disk) != SECTORS*SECTOR or disk[:len(SUPER)] != SUPER:
        raise ValueError('invalid FuryFS1 volume')
    links = [n for n, in LINK.iter_unpack(disk[SECTOR:FAT_END])]
    if links[:2] != [65534,65534] or any(links[CLUSTER_LIMIT:]):
        raise ValueError('invalid reserved FAT entries')
    used = set()
    def chain(first, length, directory=False):
        if not 0 < length <= len(disk):
            raise ValueError('invalid file length')
        result = []
        while len(result)<cluster_count(length) or (directory and first!=END):
            if not 2 <= first < CLUSTER_LIMIT or first in used:
                raise ValueError(f'bad, cyclic or shared cluster {first}')
            used.add(first)
            result.append(first)
            first = links[first]
        if first != END:
            raise ValueError('invalid chain terminator')
        return result

    rows = {}
    root = chain(2, CLUSTER, True)
    pending = [('', root, None)]
    while pending:
        prefix, directory, parent = pending.pop()
        for i,c in enumerate(directory):
            base = cluster_offset(c)
            for slot in range(CLUSTER//RECORD.size):
                pos = base+slot*RECORD.size
                raw = disk[pos:pos+RECORD.size]
                if not any(raw):
                    if not i and not slot and parent is not None:
                        raise ValueError('missing parent')
                    continue
                field, flags, pad, head, length = RECORD.unpack(raw)
                name = field.rstrip(b'\0').decode('ascii')
                if flags & ~7 or pad or any(raw[24:]):
                    raise ValueError('invalid flags or reserved bytes')
                if not i and not slot and parent is not None:
                    if (name,flags,head,length) != ('..',1,parent,CLUSTER):
                        raise ValueError('bad parent')
                    continue
                path = prefix+name
                if resource_name(name)!=name or path in rows:
                    raise ValueError('invalid or duplicate name')
                blocks = chain(head,length,flags&1)
                if flags & 1:
                    if length != CLUSTER:
                        raise ValueError('unsupported directory size')
                    pending.append((path+'/',blocks,directory[0]))
                elif path=='BOOT.EXE':
                    inspect_exe(contents(disk,blocks,length))
                rows[path] = dict(name=path, bytes=length, flags=flags, clusters=blocks,
                                  timestamp=int.from_bytes(raw[20:24],'little'))
                if details:
                    rows[path]['pos'] = pos
    if any(links[c] and c not in used for c in range(2,CLUSTER_LIMIT)):
        raise ValueError('lost cluster')
    return (rows, root) if details else rows


def contents(disk, blocks, size):
    return b''.join(disk[cluster_offset(c):cluster_offset(c)+CLUSTER] for c in blocks)[:size]


def catalog(disk):
    """Check the full flat SDK allocation profile, including all unused FAT entries."""
    if len(disk) != SECTORS * SECTOR:
        raise ValueError('expected a 32 MiB FuryDisk image')
    size = boot_size(disk)
    inspect_exe(disk[BOOT:BOOT+size])
    expected = bytearray(FAT_END - SECTOR)
    expected[:4] = encode('<HH', 0xfffe, 0xfffe)
    for c, link in boot_links(size):
        LINK.pack_into(expected, c * LINK.size, link)
    files = {}
    for slot in range(CLUSTER // RECORD.size):
        pos = ROOT + slot * RECORD.size
        raw = disk[pos:pos+RECORD.size]
        if not any(raw):
            continue
        field, flags, reserved, first, length = RECORD.unpack(raw)
        name = resource_name(field.rstrip(b'\0').decode('ascii'))
        if raw != RECORD.pack(name.encode('ascii'), 0, 0, first, length) or name in files:
            raise ValueError(f'slot {slot}: invalid or duplicate record {name}')
        entry = Entry(name, slot, first, length)
        files[name] = entry
        if not slot:
            continue
        if not length or first < first_resource(size) or entry.clusters.stop > CLUSTER_LIMIT:
            raise ValueError(f'{name}: invalid extent')
        for c in entry.clusters:
            if LINK.unpack_from(expected, c * LINK.size)[0]:
                raise ValueError(f'{name}: cross-linked cluster {c}')
            LINK.pack_into(expected, c * LINK.size, c+1 if c+1 < entry.clusters.stop else END)
    if disk[SECTOR:FAT_END] != expected:
        raise ValueError('FAT disagrees with contiguous file extents')
    return files


def report(files):
    entries = [dict(name=e.name, slot=e.slot, bytes=e.size, lba=e.start//SECTOR,
                    clusters=len(e.clusters)) for e in files.values()]
    used = sum(len(e.clusters) for e in files.values() if e.slot)
    return dict(files=entries, file_bytes=sum(e.size for e in files.values()),
                free_resource_bytes=(CLUSTER_LIMIT-first_resource(files['BOOT.EXE'].size)-used)*CLUSTER,
                free_slots=CLUSTER//RECORD.size-len(files))


def read_disk(path):
    with path.open('rb') as stream:
        disk = bytearray(stream.read(SECTORS * SECTOR + 1))
    return disk, catalog(disk)


def build(exe, resources, inputs, raw=()):
    sources = [(arg, False) for arg in resources] + [(arg, True) for arg in raw]
    return build_image(exe, sources, inputs)


def build_image(exe, sources, inputs):
    inspect_exe(exe)
    disk = bytearray(SECTORS * SECTOR)
    disk[:len(EMPTY_PREFIX)] = EMPTY_PREFIX
    for cluster, link in boot_links(len(exe)):
        LINK.pack_into(disk, SECTOR + cluster * LINK.size, link)
    RECORD.pack_into(disk, ROOT, b'BOOT.EXE', 0, 0, 3, len(exe))
    disk[BOOT:BOOT + len(exe)] = exe
    names = {'BOOT.EXE'}
    cluster = first_resource(len(exe))
    for slot, (arg, binary) in enumerate(sources, 1):
        name, sep, source = arg.partition('=')
        if not sep or not source or slot >= CLUSTER // RECORD.size:
            raise ValueError('expected up to 63 NAME=source resources')
        name = resource_name(name)
        if name in names:
            raise ValueError(f'duplicate directory name: {name}')
        names.add(name)
        path = Path(source)
        if binary:
            inputs.add(path.resolve())
            with path.open('rb') as stream:
                data = stream.read((CLUSTER_LIMIT - cluster) * CLUSTER + 1)
        else:
            sections, _ = assemble(path, inputs)
            if len(sections) != 1:
                raise ValueError(f'{name}: expected one nonempty resource section')
            data = next(iter(sections.values()))
        entry = Entry(name, slot, cluster, len(data))
        entry.write(disk, data)
        cluster = entry.clusters.stop
    catalog(disk)
    return disk


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    source_format = parser.add_mutually_exclusive_group()
    version_option(source_format)
    parser.add_argument('--debug-map', type=Path, help='write assembly source and symbols as JSON')
    parser.add_argument('--rom', type=Path, help='bind debug map to this firmware image')
    source_format.add_argument('--exe', action='store_true', help='input is a packed FM16 executable')
    parser.add_argument('--raw', action='append', default=[], metavar='NAME=file',
                        help='append a binary resource after assembly resources (repeatable)')
    parser.add_argument('source', type=Path, help='assembly source or, with --exe, BOOT.EXE')
    parser.add_argument('output', type=Path)
    parser.add_argument('resources', nargs='*', metavar='NAME=source.asm')
    args = parser.parse_args()
    try:
        inputs = {args.source.resolve()}
        debug = None
        if args.debug_map:
            if args.exe:
                parser.error('--debug-map requires assembly input')
            from debugmap import DebugMap
            debug = DebugMap(args.source)
        elif args.rom:
            parser.error('--rom requires --debug-map')
        exe = read_exe(args.source) if args.exe else pack(
            assemble(args.source, inputs, debug=debug)[0], version=args.exe_version)
        disk = build(exe, args.resources, inputs, args.raw)
        if debug:
            if args.rom:
                inputs.add(args.rom.resolve())
            check_outputs([args.output, args.debug_map], inputs)
            metadata = debug.serialize(exe, inspect_exe(exe), args.rom)
            write_output(args.debug_map, metadata, inputs)
        write_output(args.output, disk, inputs)
    except (ValueError, OSError, SyntaxError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
