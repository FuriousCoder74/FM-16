"""Convert integer PCM WAV or AIFF to signed mono Clover samples at 22,050 Hz."""
import argparse
from array import array
from functools import lru_cache
import json
import math
from pathlib import Path
from struct import unpack_from

from furyasm import regions
from outputs import write_output

RATE = 22050
ARAM = regions['ARAM'][1]


def decode(data):
    wav = data[:4] == b'RIFF' and data[8:12] == b'WAVE'
    if not wav and not (data[:4] == b'FORM' and data[8:12] == b'AIFF'):
        raise ValueError('expected RIFF/WAVE or FORM/AIFF')
    endian = '<' if wav else '>'
    if unpack_from(endian+'I',data,4)[0]+8 != len(data):
        raise ValueError('incorrect container length')
    header, samples = (b'fmt ',b'data') if wav else (b'COMM',b'SSND')
    chunks = {}
    pos = 12
    while pos < len(data):
        if len(data)-pos < 8:
            raise ValueError('incomplete chunk header')
        kind, length = unpack_from(endian+'4sI',data,pos)
        pos += 8
        if pos+length > len(data) or kind in chunks:
            raise ValueError('duplicate or truncated PCM chunk')
        if kind in (header,samples):
            chunks[kind] = memoryview(data)[pos:pos+length]
        pos += length + (length & 1)
        if pos > len(data) and (not wav or pos != len(data)+1):
            raise ValueError('missing chunk padding')
    if header not in chunks or samples not in chunks:
        raise ValueError('missing PCM header or samples')
    fmt, raw = chunks[header], chunks[samples]
    if wav:
        if len(fmt) < 16:
            raise ValueError('short WAV format')
        code, channels, rate, byte_rate, frame, bits = unpack_from('<HHIIHH',fmt)
        if code != 1 or frame*8 != bits*channels or byte_rate != frame*rate:
            raise ValueError('expected uncompressed integer PCM with consistent stride and rate')
    else:
        if len(fmt) != 18 or len(raw) < 8:
            raise ValueError('invalid AIFF headers')
        channels, count, bits, exponent, mantissa = unpack_from('>HIHHQ',fmt)
        if not 16383 <= exponent <= 16401 or mantissa < (1<<63):
            raise ValueError('invalid AIFF sample rate')
        rate, remainder = divmod(mantissa, 1 << (16383+63-exponent))
        offset, block = unpack_from('>II',raw)
        if remainder or block or offset > len(raw)-8:
            raise ValueError('expected integer AIFF rate and contiguous frames')
        raw = raw[8+offset:]
        if len(raw)*8 != count*channels*bits:
            raise ValueError('AIFF frame count mismatch')
    if channels not in (1,2) or bits not in (8,16,24,32) or not 1000 <= rate <= 192000:
        raise ValueError('expected mono or stereo 8/16/24/32-bit PCM at 1–192 kHz')
    width = bits//8
    step = channels*width
    if not raw or len(raw) % step:
        raise ValueError('expected complete, nonempty PCM frames')
    unsigned = wav and bits == 8
    order = 'little' if wav else 'big'

    def sample(i):
        value = int.from_bytes(raw[i:i+width],order,signed=not unsigned)
        return value-128 if unsigned else value

    scale = 128 / (channels*(1 << (bits-1)))
    mono = array('d', ((sample(i)+(sample(i+width) if channels == 2 else 0))*scale
                       for i in range(0,len(raw),step)))
    return mono, rate


def convert(samples, rate, stream=False):
    count = (len(samples)*RATE + rate//2)//rate
    if not count:
        raise ValueError('input is shorter than one destination sample')
    if count > ARAM and not stream:
        raise ValueError(f'{count} bytes exceed ARAM, use --stream for a nonresident asset')
    if count > 33554432:
        raise ValueError('output exceeds an entire FuryDisk')
    if rate == RATE:
        return bytes(max(-128,min(127,round(x))) & 255 for x in samples)
    # Hann-windowed sinc, widened for downsampling. Edge samples extend constantly.
    cutoff = min(1.0, RATE/rate)*0.94
    radius = math.ceil(16/cutoff)

    @lru_cache(maxsize=4096)
    def weights(phase):
        coeff = []
        for j in range(1-radius,radius+1):
            x = j-phase/RATE
            angle = math.pi*cutoff*x
            sinc = math.sin(angle)/angle if angle else 1
            coeff.append(sinc*(1+math.cos(math.pi*x/radius)))
        total = sum(coeff)
        return [v/total for v in coeff]

    output = bytearray(count)
    for i in range(count):
        center, phase = divmod(i*rate,RATE)
        start = center-radius+1
        acc = 0.
        for j, weight in enumerate(weights(phase),start):
            acc += weight*samples[0 if j<0 else min(j,len(samples)-1)]
        output[i] = max(-128,min(127,round(acc))) & 255
    return bytes(output)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('source', type=Path)
    p.add_argument('-o','--output', type=Path, required=True)
    p.add_argument('--stream', action='store_true', help='permit output larger than ARAM')
    p.add_argument('--loop', nargs=2, type=int, metavar=('START','END'), help='report destination loop, end exclusive')
    args = p.parse_args()
    try:
        with args.source.open('rb') as f:
            raw = f.read(64*1024*1024+1)
        if len(raw) > 64*1024*1024:
            p.error('source exceeds 64 MiB')
        samples, rate = decode(raw)
        data = convert(samples, rate, args.stream)
        if args.loop and not 0 <= args.loop[0] < args.loop[1] <= len(data):
            p.error('invalid destination loop')
        write_output(args.output, data, {args.source.resolve()})
        print(json.dumps(dict(rate=RATE,bytes=len(data),seconds=len(data)/RATE,
                              aram_percent=100*len(data)/ARAM,loop=args.loop,
                              fits_aram=len(data)<=ARAM),sort_keys=True))
    except (OSError, ValueError) as error:
        p.error(str(error))


if __name__ == '__main__':
    main()
