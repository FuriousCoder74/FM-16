"""FM16 executable formats accepted by firmware/loader.inc."""
from struct import Struct

from furyasm import regions, boot_banks as BANKS

SECTOR = 512
MAX_EXE = 127 * SECTOR  # Default v1 limit retained for SDK callers.
MAX_V2 = 3073 * SECTOR
HEADER = Struct('<4sHHIIHHIII')
SEGMENT = Struct('<BBHIIIII')
STACK = sum(regions['DRAM'])  # One past the last byte.


def max_size(version):
    if type(version) is not int or version not in (1, 2):
        raise ValueError('unsupported FM16 executable version')
    return MAX_EXE if version == 1 else MAX_V2


def version_option(parser):
    parser.add_argument('--exe-version', choices=(1, 2), type=int, default=1,
                        help='FM16 format (default 1, version 2 requires FuryOS 2.1)')


def preload_limit(name):
    return 65536 if name == 'DRAM' else regions[name][1]


def pack(sections, *, version=1):
    if not sections.get('PRAM') or sections.keys() - set(BANKS):
        raise ValueError('expected a PRAM program with optional DRAM, VRAM, ARAM or LUT')
    limit = max_size(version)
    image = bytearray(SECTOR)
    count = 0
    for kind, name in enumerate(BANKS):
        if name not in sections:
            continue
        data = sections[name]
        size = (len(data) + SECTOR - 1) // SECTOR * SECTOR
        if not size or len(image) + size > limit:
            raise ValueError(f'{name}: expected nonempty segments within {limit//SECTOR-1} payload sectors total')
        SEGMENT.pack_into(image, HEADER.size + count * SEGMENT.size,
                          kind, 0, 0, 0, len(image), size, size, 0)
        image.extend(data)
        image.extend(bytes(size - len(data)))
        count += 1
    HEADER.pack_into(image, 0, b'FM16', version, HEADER.size, 0, STACK, count, 0,
                     HEADER.size, len(image), 0)
    inspect_exe(image)
    return image


def pack_segments(parts, entry=0, stack=STACK, *, version=1):
    """Build sorted (region, offset, bytes or zero-fill count) descriptors."""
    limit = max_size(version)
    image = bytearray(SECTOR)
    if not 1 <= len(parts) <= 20:
        raise ValueError('expected 1..20 segments')
    for i, (name, offset, payload) in enumerate(parts):
        zero = isinstance(payload, int)
        length = payload if zero else len(payload)
        if not 0 <= offset < regions[name][1] or not 0 < length <= regions[name][1]:
            raise ValueError('invalid region range')
        if not zero and len(image)+length > limit:
            raise ValueError('executable too large')
        SEGMENT.pack_into(image, HEADER.size+i*SEGMENT.size, BANKS.index(name), int(zero), 0,
                          offset, 0 if zero else len(image), 0 if zero else length, length, 0)
        if not zero:
            image.extend(payload)
    image.extend(bytes(-len(image) % SECTOR))
    HEADER.pack_into(image, 0, b'FM16', version, HEADER.size, entry, stack, len(parts), 0,
                     HEADER.size, len(image), 0)
    inspect_exe(image)
    return image


def inspect_exe(image):
    if not 2 * SECTOR <= len(image) <= MAX_V2 or len(image) % SECTOR:
        raise ValueError('BOOT.EXE must occupy 2 to 3073 whole sectors')
    magic, version, size, entry, sp, count, flags, table, total, reserved = HEADER.unpack_from(image)
    if len(image) > max_size(version):
        raise ValueError('FM16 v1 executable exceeds 127 sectors')
    if (magic, size, table) != (b'FM16', HEADER.size, HEADER.size) or flags or reserved:
        raise ValueError('invalid or unsupported FM16 header')
    if entry % 2 or sp % 2 or not regions['DRAM'][0] <= sp <= STACK:
        raise ValueError('invalid entry or stack')
    if total != len(image) or not 1 <= count <= 20:
        raise ValueError('invalid executable size or segment count')

    segments = []
    cursor, end = SECTOR, 0
    executable = False
    for i in range(count):
        kind, flags, pad, offset, source, stored, length, tail = SEGMENT.unpack_from(
            image, table + i * SEGMENT.size)
        if kind >= len(BANKS) or flags > 1 or pad or tail:
            raise ValueError(f'segment {i}: invalid type, flags or padding')
        name = BANKS[kind]
        base, capacity = regions[name]
        address = base + offset
        if address < end or not length or offset+length > preload_limit(name):
            raise ValueError(f'{name}: unordered, overlapping or invalid range')
        end = address + length
        if flags:
            if stored or source > 65535:
                raise ValueError('invalid zero-fill descriptor')
        else:
            if stored != length or source < cursor or source+stored > total:
                raise ValueError(f'{name}: invalid source range')
            cursor = source+stored
            executable |= name=='PRAM' and address <= entry and entry+2 <= end
        segment = dict(region=name, address=address, file_offset=source,
                       bytes=length, capacity=capacity)
        if flags:
            segment['zero_fill'] = True
        segments.append(segment)
    if not executable:
        raise ValueError('entry outside stored program')
    return dict(version=version, entry=entry, stack=sp, bytes=total, segments=segments)


def read_exe(path):
    with path.open('rb') as stream:
        return stream.read(MAX_V2 + 1)
