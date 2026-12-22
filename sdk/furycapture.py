"""Export a native FuryLink shot, scan or clip from a FuryFS image."""
import argparse
import struct
import wave
import zlib
from pathlib import Path

from disk import contents, tree


def decode(data):
    if len(data) < 512:
        raise ValueError('truncated header')
    magic, w, h, fmt, frames, samples, rate, fps = struct.unpack_from('<4s7H', data)
    if fmt != 1:
        raise ValueError('expected RGB565')
    if magic == b'FCL1':
        if (w, h, frames, rate, fps) != (160, 100, 20, 22050, 10) or samples not in (0, 44100):
            raise ValueError('invalid clip metadata')
    elif magic == b'FIM1':
        if (w, h) not in ((160, 100), (640, 800)) or frames != 1 or samples:
            raise ValueError('invalid image metadata')
    else:
        raise ValueError('empty, incomplete or unsupported capture')
    size = w*h*2
    end = 512 + size*frames
    if len(data) < end+samples:
        raise ValueError('truncated capture')
    return w, h, [data[i:i+size] for i in range(512, end, size)], data[end:end+samples]


def png(w, h, frame):
    def chunk(tag, data):
        return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag+data))

    image = bytearray()
    for i, (pixel,) in enumerate(struct.iter_unpack('<H', frame)):
        if i % w == 0:
            image.append(0)
        image.extend(((pixel >> 11)*255//31, ((pixel >> 5) & 63)*255//63, (pixel & 31)*255//31))
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
            + chunk(b'IDAT', zlib.compress(image)) + chunk(b'IEND', b''))


def export(disk, name, folder):
    entry = tree(disk).get(name.upper())
    if not entry or entry['flags'] & 1:
        raise ValueError('capture file not found')
    w, h, frames, pcm = decode(contents(disk, entry['clusters'], entry['bytes']))
    folder.mkdir()
    for i, frame in enumerate(frames):
        (folder / f'{i:02}.png').write_bytes(png(w, h, frame))
    if pcm:
        with wave.open(str(folder / 'audio.wav'), 'wb') as out:
            out.setparams((1, 1, 22050, len(pcm), 'NONE', 'not compressed'))
            out.writeframes(bytes(b ^ 128 for b in pcm))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('disk', type=Path)
    parser.add_argument('name')
    parser.add_argument('new_folder', type=Path)
    args = parser.parse_args()
    try:
        export(args.disk.read_bytes(), args.name, args.new_folder)
    except (ValueError, OSError) as exc:
        parser.error(str(exc))
