from pathlib import Path
from struct import pack, iter_unpack
import sys
import unittest
import math

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'sdk'))
from furyaudio import decode, convert, RATE, ARAM
from furymidi import sequence


def wav(data, channels=1, bits=8, rate=22050):
    stride = channels*bits//8
    return (pack('<4sI4s4sIHHIIHH4sI',b'RIFF',36+len(data),b'WAVE',b'fmt ',16,1,channels,
                 rate,rate*stride,stride,bits,b'data',len(data))+data)


def midi(track):
    data = track+b'\0\xff\x2f\0'
    return pack('>4sIHHH4sI',b'MThd',6,0,1,96,b'MTrk',len(data))+data


class Audio(unittest.TestCase):
    def test_pcm(self):
        raw = bytes([0,127,128,255])
        expected = bytes([128,255,0,127])
        self.assertEqual(convert(*decode(wav(raw))),expected)
        aiff = (pack('>4sI4s4sIHIHHQ4sIII',b'FORM',50,b'AIFF',b'COMM',18,1,4,8,
                     16383+14,22050<<49,b'SSND',12,0,0)+expected)
        self.assertEqual(convert(*decode(aiff)),expected)
        stereo = pack('<6h',-32768,32767,32767,32767,-32768,-32768)
        self.assertEqual(convert(*decode(wav(stereo,2,16))),bytes([0,127,128]))
        for bad in (aiff[:-1],wav(b''),wav(b'1',2),wav(raw,1,8,0)):
            with self.assertRaises(ValueError):
                decode(bad)
        with self.assertRaises(ValueError):
            convert(bytes(ARAM+1),RATE)
        self.assertEqual(len(convert(bytes(ARAM+1),RATE,True)),ARAM+1)

    def test_filter(self):
        for rate in (11025,44100,48000):
            self.assertEqual(convert([77]*(rate//100),rate),bytes([77])*(220 if rate==11025 else 221))
        high = [127*math.cos(2*math.pi*18000*i/44100) for i in range(4410)]
        filtered = convert(high,44100)
        self.assertEqual(set(filtered[40:-40]),{0})
        self.assertEqual(filtered,convert(high,44100))

    def test_midi(self):
        raw = midi(bytes.fromhex('00 90 45 40 60 45 00 00 ff 51 03 03 d0 90 00 91 39 40 60 81 39 00'))
        self.assertEqual(list(iter_unpack('<IBBH', sequence(raw))),
                         [(0,1,0,7040),(11025,2,0,0),(0,1,1,3520),(5513,2,1,0),(0,0,0,0)])
        for bad in (raw[:-1],midi(b'\0\x94\x40\x40'),midi(b'\0\x90\x40\x40'),
                    midi(bytes.fromhex('00 90 45 40 01 46 40')),midi(b'\0\xb0\x01\x02')):
            with self.assertRaises(ValueError):
                sequence(bad)


if __name__ == '__main__':
    unittest.main()
