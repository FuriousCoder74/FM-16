"""Prism raw pixel, palette and tile conversions. All hardware words are little endian."""
from collections import Counter
from functools import lru_cache
from struct import pack, unpack_from
import zlib

from furyasm import regions

VRAM = regions['VRAM'][1]


def rgb565(r, g, b):
    return (r >> 3) << 11 | (g >> 2) << 5 | b >> 3


def channels(color):
    # Normalize the five-bit channels to approximately the same scale as green.
    return ((color >> 11)*2, (color >> 5) & 63, (color & 31)*2)


def words(values):
    return pack(f'<{len(values)}H', *values)


def read_palette(path):
    data = path.read_bytes()
    if len(data) not in (32, 512):
        raise ValueError('expected 16 or 256 little-endian RGB565 entries')
    return unpack_from(f'<{len(data)//2}H', data)


def dimensions(w, h):
    if w <= 0 or h <= 0 or w*h > VRAM*2:
        raise ValueError('invalid dimensions or image exceeds one packed 4-bit VRAM bank')


def bmp(data):
    if len(data) < 54:
        raise ValueError('truncated BMP')
    size, offset, header, w, h, planes, bits, codec = unpack_from('<I4xIIIiHHI', data, 2)
    dimensions(w, abs(h))
    stride = (w*3 + 3) & ~3
    if (header < 40 or offset < 14+header or planes != 1 or bits != 24 or codec
            or size != len(data) or offset + abs(h)*stride > size):
        raise ValueError('expected complete, uncompressed 24-bit BMP')
    pixels = []
    for y in range(abs(h)):
        pos = offset + (h-1-y if h > 0 else y)*stride
        for i in range(pos, pos+w*3, 3):
            pixels.append(rgb565(data[i+2], data[i+1], data[i]))
    return w, abs(h), pixels


def png(data):
    """Decode 8-bit non-interlaced RGB/RGBA without external image dependencies."""
    pos = 8
    payload = bytearray()
    channels_per_pixel = 0
    ended = False
    while pos+12 <= len(data):
        n, kind = unpack_from('>I4s', data, pos)
        end = pos + 8 + n
        if end+4 > len(data) or zlib.crc32(data[pos+4:end]) != unpack_from('>I',data,end)[0]:
            raise ValueError('truncated PNG chunk or invalid CRC')
        chunk = data[pos+8:end]
        if kind == b'IHDR' and pos == 8 and n == 13:
            w, h, depth, color, comp, filt, interlace = unpack_from('>IIBBBBB', chunk)
            dimensions(w, h)
            if depth != 8 or color not in (2,6) or comp or filt or interlace:
                raise ValueError('expected non-interlaced 8-bit RGB or RGBA PNG')
            channels_per_pixel = 3 if color == 2 else 4
        elif not channels_per_pixel:
            raise ValueError('missing PNG header')
        elif kind == b'IDAT':
            payload.extend(chunk)
        elif kind == b'IEND' and not n and end+4 == len(data):
            ended = True
            break
        elif kind == b'tRNS' or not kind[0] & 32:
            raise ValueError(f'unsupported PNG chunk {kind!r}')
        pos = end+4
    if not ended or not payload:
        raise ValueError('incomplete PNG')
    stride = w*channels_per_pixel
    expected = h*(stride+1)
    stream = zlib.decompressobj()
    raw = stream.decompress(payload, expected+1)
    if len(raw) != expected or not stream.eof or stream.unused_data:
        raise ValueError('invalid PNG pixel length')
    prev = bytearray(stride)
    pixels = []
    for start in range(0, expected, stride+1):
        mode = raw[start]
        if mode > 4:
            raise ValueError('invalid PNG scanline filter')
        row = bytearray(raw[start+1:start+stride+1])
        for i in range(stride):
            a = row[i-channels_per_pixel] if i >= channels_per_pixel else 0
            b = prev[i]
            c = prev[i-channels_per_pixel] if i >= channels_per_pixel else 0
            if mode == 4:
                p = a+b-c
                prediction = min((a,b,c), key=lambda v: abs(p-v))
            else:
                prediction = (0,a,b,(a+b)//2)[mode]
            row[i] = (row[i]+prediction) & 255
        for i in range(0,stride,channels_per_pixel):
            alpha = row[i+3] if channels_per_pixel == 4 else 255
            if alpha not in (0,255):
                raise ValueError('partial alpha is unsupported')
            pixels.append(rgb565(*row[i:i+3]) if alpha else None)
        prev = row
    return w, h, pixels


def image(path):
    with path.open('rb') as stream:
        data = stream.read(32*1024*1024+1)
    if len(data) > 32*1024*1024:
        raise ValueError('source exceeds 32 MiB')
    if data.startswith(b'BM'):
        return bmp(data)
    if data.startswith(b'\x89PNG\r\n\x1a\n'):
        return png(data)
    raise ValueError('expected an RGB PNG or 24-bit BMP')


def palette(pixels, count, reserve_zero=False):
    """Weighted median cut. Stable sorting fixes the outcome of every tie."""
    freq = Counter(c for c in pixels if c is not None)
    slots = count - int(reserve_zero)
    if len(freq) <= slots:
        result = sorted(freq)
    else:
        coords = {c:channels(c) for c in freq}

        def box(colors):
            ranges = [max(axis)-min(axis) for axis in zip(*(coords[c] for c in colors))]
            axis = ranges.index(max(ranges))
            weight = sum(freq[c] for c in colors)
            return ranges[axis]*weight, axis, weight, colors

        boxes = [box(sorted(freq))]
        while len(boxes) < slots:
            index = max(range(len(boxes)), key=lambda i: boxes[i][0])
            _, axis, weight, colors = boxes.pop(index)
            colors.sort(key=lambda c: (coords[c][axis], c))
            cumulative = 0
            for j, c in enumerate(colors[:-1], 1):
                cumulative += freq[c]
                if cumulative*2 >= weight:
                    break
            boxes.extend((box(colors[:j]), box(colors[j:])))
        result = []
        for _, _, weight, colors in boxes:
            r,g,b = [(sum(coords[c][i]*freq[c] for c in colors)+weight//2)//weight
                     for i in range(3)]
            result.append((r//2)<<11 | g<<5 | (b//2))
    return ([0] if reserve_zero else []) + result + [0]*(slots-len(result))


def matcher(colors, start=0):
    coords = [channels(c) for c in colors]
    exact = {colors[i]:i for i in reversed(range(start, len(colors)))}

    @lru_cache(maxsize=65536)
    def match(c):
        if c in exact:
            return exact[c]
        r,g,b = channels(c)
        best, distance = start, 1 << 30
        for i in range(start, len(coords)):
            x,y,z = coords[i]
            d = (x-r)**2 + (y-g)**2 + (z-b)**2
            if d < distance:
                best, distance = i, d
        return best
    return match


def convert(w, h, pixels, fmt, colors=None, reserve_zero=False):
    if fmt == 'rgb565':
        if None in pixels or colors is not None or reserve_zero:
            raise ValueError('RGB565 requires opaque input without palette options')
        data = words(pixels)
    else:
        count = 16 if fmt == 'indexed4' else 256
        if count == 16 and w % 2:
            raise ValueError('packed rows require even width')
        if None in pixels and not reserve_zero:
            raise ValueError('transparent pixels require --reserve-zero')
        if colors is None:
            colors = palette(pixels, count, reserve_zero)
        if len(colors) < count:
            raise ValueError('indexed8 needs a 256-entry palette')
        match = matcher(colors[:count], int(reserve_zero))
        data = bytes(0 if c is None else match(c) for c in pixels)
        if count == 16:
            data = bytes((a<<4)|b for a,b in zip(data[::2],data[1::2]))
    if len(data) > VRAM:
        raise ValueError('image exceeds VRAM')
    return data, colors


LAYER_BITS = {'indexed8': 8, 'indexed4': 4, 'rgb565': 16}


def layer_bits(fmt, bank):
    if fmt not in LAYER_BITS or not 0 <= bank <= 15 or (bank and fmt != 'indexed4'):
        raise ValueError('palette banks 0..15 require indexed4')
    return LAYER_BITS[fmt]


def flip_row(row, bits):
    if bits == 4:
        return bytes((b >> 4) | ((b & 15) << 4) for b in reversed(row))
    if bits == 16:
        return b''.join(row[i:i+2] for i in range(len(row)-2, -1, -2))
    return row[::-1]


def tiles(raw, w, h, size, flips, fmt='indexed8', bank=0):
    bits = layer_bits(fmt, bank)
    if (size not in (8,16) or w % size or h % size or len(raw)*8 != w*h*bits
            or not 1 <= w//size <= 255 or not 1 <= h//size <= 255):
        raise ValueError('expected a whole 1..255 by 1..255 tile grid')
    stride, span = w*bits//8, size*bits//8
    atlas, entries, known = bytearray(), bytearray(), {}
    for y in range(0,h,size):
        for x in range(0,stride,span):
            rows = [raw[i*stride+x:i*stride+x+span] for i in range(y,y+size)]
            tile = b''.join(rows)
            if tile not in known:
                index = len(atlas)//(span*size)
                atlas.extend(tile)
                if len(atlas) + (w//size)*(h//size)*4 > VRAM:
                    raise ValueError('tile art and map exceed VRAM')
                for flags in ((0,2,4,6) if flips else (0,)):
                    variant = b''.join(flip_row(row,bits) if flags & 2 else row
                                       for row in (rows[::-1] if flags & 4 else rows))
                    known.setdefault(variant, (index,flags | bank<<4))
            entries.extend(pack('<HH', *known[tile]))
    return atlas, entries
