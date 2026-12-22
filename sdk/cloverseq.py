"""Shared Clover score encoding. Times are absolute 22,050 Hz sample positions."""
from struct import pack
from furyasm import regions


def pitch(key):
    frequency = round(7040 * 2 ** ((key - 69) / 12))
    if not 0 < frequency <= 65535:
        raise ValueError('pitch outside Clover range')
    return frequency


class Score:
    def __init__(self):
        self.data = bytearray()
        self.last = 0
        self.ended = False

    def emit(self, sample, opcode, voice=0, frequency=0):
        delta = sample - self.last
        if (self.ended or not 0 <= delta <= 0xffffffff or not 0 <= voice < (256 if opcode in (9,10) else 4)
                or opcode not in range(11) or not 0 <= frequency <= 65535
                or len(self.data) + 8 > regions['ARAM'][1]):
            raise ValueError('invalid event, timing or ARAM overflow')
        self.data.extend(pack('<IBBH', delta, opcode, voice, frequency))
        self.ended = opcode == 0
        self.last = sample
