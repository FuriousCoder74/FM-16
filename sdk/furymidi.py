"""Convert MIDI format 0/1 with one monophonic part per channel 1–4 to Clover."""
import argparse
from fractions import Fraction
from pathlib import Path
from struct import unpack_from

from furyaudio import RATE
from cloverseq import Score, pitch
from outputs import write_output


def events(track, number):
    pos = 0
    tick = 0
    running = None

    def byte():
        nonlocal pos
        if pos >= len(track):
            raise ValueError(f'track {number}: truncated event')
        pos += 1
        return track[pos-1]

    def variable():
        value = 0
        for _ in range(4):
            b = byte()
            value = value*128 + (b & 127)
            if b < 128:
                return value
        raise ValueError('invalid MIDI variable-length integer')

    while pos < len(track):
        tick += variable()
        status = byte()
        if status < 128:
            if running is None:
                raise ValueError('missing MIDI running status')
            pos -= 1
            status = running
        if status == 255:
            running = None
            kind = byte()
            size = variable()
            if pos+size > len(track):
                raise ValueError('truncated MIDI metadata')
            value = track[pos:pos+size]
            pos += size
            if kind == 0x2f:
                if size or pos != len(track):
                    raise ValueError('malformed end of track')
                yield tick, number, pos, 'end', 0, 0
                return
            if kind == 0x51:
                tempo = int.from_bytes(value,'big')
                if size != 3 or not tempo:
                    raise ValueError('invalid tempo')
                yield tick, number, pos, 'tempo', tempo, 0
            continue
        if status >> 4 not in (8,9):
            raise ValueError(f'unsupported MIDI message {status:#x} at tick {tick}')
        running = status
        voice = status & 15
        key, velocity = byte(), byte()
        if voice >= 4 or key >= 128 or velocity >= 128:
            raise ValueError('expected MIDI channels 1–4 and 7-bit data')
        on = status >> 4 == 9 and velocity != 0
        yield tick, number, pos, 'on' if on else 'off', voice, key
    raise ValueError('missing end of track')


def sequence(data):
    if len(data)<14 or data[:4]!=b'MThd':
        raise ValueError('missing MIDI header')
    length, fmt, count, ppqn = unpack_from('>IHHH', data,4)
    if length != 6 or fmt not in (0,1) or not count or (not fmt and count!=1) or not 0 < ppqn < 32768:
        raise ValueError('expected MIDI format 0 or 1 with positive PPQN')
    pos = 14
    timeline = []
    for i in range(count):
        if data[pos:pos+4]!=b'MTrk' or len(data)-pos<8:
            raise ValueError('missing MIDI track')
        n = unpack_from('>I',data,pos+4)[0]
        pos += 8
        if pos+n > len(data):
            raise ValueError('truncated MIDI track')
        timeline.extend(events(data[pos:pos+n],i))
        pos += n
    if pos != len(data):
        raise ValueError('trailing MIDI bytes')
    tempo = 500000
    last_tick = elapsed = 0
    active = {}
    score = Score()

    def emit(op, voice, frequency):
        sample = round(Fraction(elapsed*RATE,ppqn*1000000))
        score.emit(sample,op,voice,frequency)

    for tick, _, _, kind, a, b in sorted(timeline):
        elapsed += (tick-last_tick)*tempo
        last_tick = tick
        if kind == 'tempo':
            tempo = a
        elif kind == 'on':
            if a in active:
                raise ValueError(f'overlapping notes on MIDI channel {a+1}')
            active[a] = b
            emit(1,a,pitch(b))
        elif kind == 'off':
            if active.pop(a,None) != b:
                raise ValueError(f'unmatched note-off on MIDI channel {a+1}')
            emit(2,a,0)
    if active:
        raise ValueError('unterminated MIDI notes')
    emit(0,0,0)
    return score.data


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('source', type=Path)
    p.add_argument('-o','--output', required=True, type=Path)
    args = p.parse_args()
    try:
        with args.source.open('rb') as f:
            raw = f.read(4*1024*1024+1)
        if len(raw)>4*1024*1024:
            p.error('MIDI input exceeds 4 MiB')
        seq = sequence(raw)
        write_output(args.output,seq,{args.source.resolve()})
        print(f'{len(seq)//8} events, {len(seq)} ARAM bytes')
    except (OSError,ValueError) as error:
        p.error(str(error))


if __name__ == '__main__':
    main()
