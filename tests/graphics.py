import struct
import sys
from pathlib import Path
import unittest
import zlib
from fractions import Fraction

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'sdk'))
from prism import bmp, convert, png, rgb565, tiles, words, palette
from furylut import table
from furysprite import sprites


def chunk(kind, data):
    return struct.pack('>I',len(data))+kind+data+struct.pack('>I',zlib.crc32(kind+data))


def fixture(raw, w=2, h=1):
    return (b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,6,0,0,0)) +
            chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b''))


class Graphics(unittest.TestCase):
    def test_formats(self):
        colors = [rgb565(255,0,0),rgb565(0,255,0),rgb565(0,0,255)]
        self.assertEqual(words(colors), bytes.fromhex('00f8e0071f00'))
        self.assertEqual(convert(2,1,colors[1:],'indexed4',colors+[0]*13)[0], b'\x12')
        raw = fixture(bytes.fromhex('00 FF0000FF 00000000'))
        w,h,pixels = png(raw)
        self.assertEqual(pixels,[0xf800,None])
        self.assertEqual(convert(w,h,pixels,'indexed8',None,True)[0],b'\x01\x00')
        for bad in (raw[:-1], raw[:30]+b'x'+raw[31:], fixture(bytes(10)), fixture(bytes(8)),
                    fixture(bytes([5])+bytes(8)), fixture(bytes(9), 65535,65535)):
            with self.assertRaises(ValueError):
                png(bad)
        for mode in range(5):
            raw = bytes([mode,10,40,100,255,0,0,0,128 if mode==3 else 0])
            pix = png(fixture(raw))[2]
            self.assertEqual(pix[0],rgb565(10,40,100))
            if mode in (1,4):
                self.assertEqual(pix[0],pix[1])
        with self.assertRaises(ValueError):
            bmp(b'BM')
        with self.assertRaises(ValueError):
            convert(1,1,[0],'indexed4')

    def test_quantization(self):
        colors = list(range(1024))
        self.assertEqual(palette(colors,16),palette(colors[::-1],16))
        self.assertEqual(len(palette(colors,16)),16)

    def test_flips(self):
        tile = bytes(range(64))
        image = b''.join(row+row[::-1] for row in [tile[i:i+8] for i in range(0,64,8)])
        image += b''.join(image[i:i+16] for i in range(112,-1,-16))
        art, entries = tiles(image,16,16,8,True)
        self.assertEqual(art,tile)
        self.assertEqual(entries,words([0,0,0,2,0,4,0,6]))
        with self.assertRaises(ValueError):
            tiles(image,15,16,8,True)

    def test_sprites(self):
        source = bytes(range(128))
        art, records = sprites(source,16,8,8,0x20000,-2,3,2,7)
        self.assertEqual(art[:64],b''.join(source[i:i+8] for i in range(0,128,16)))
        self.assertEqual(struct.unpack_from('<HhhIHHH',records,16),(0x201,-2,3,0x20040,7,0,0))
        for invalid in (bytes(65*64),bytes(63)):
            with self.assertRaises(ValueError):
                sprites(invalid,8,8,8,0,0,0,0,0)
        with self.assertRaises(ValueError):
            sprites(source,16,8,8,1048500,0,0,0,0)

    def test_layer_formats(self):
        for fmt, left, right, bank in [
                ('indexed4',bytes.fromhex('12345678'),bytes.fromhex('87654321'),7),
                ('rgb565',words(list(range(8))),words(list(range(7,-1,-1))),0)]:
            sheet = (left+right)*8
            art, entries = tiles(sheet,16,8,8,True,fmt,bank)
            self.assertEqual(art,left*8)
            self.assertEqual(entries,words([0,bank<<4,0,(bank<<4)|2]))
            pixels, records = sprites(sheet,16,8,8,64,0,0,0,1,fmt,bank,0x40000,True)
            self.assertEqual(pixels,left*8+right*8)
            flags = 0x9081 if bank else 0xa081
            self.assertEqual(struct.unpack_from('<HhhIHI',records,16),
                             (flags,0,0,64+len(art),1|bank<<8,0x40000))
        for fmt, size, offset, bank, matrix in [('rgb565',128,1,0,None), ('indexed8',64,0,1,None),
                                                ('indexed4',32,0,4,0xffff0)]:
            with self.assertRaises(ValueError):
                sprites(bytes(size),8,8,8,offset,0,0,0,0,fmt,bank,matrix)

    def test_luts(self):
        for mode, expected in [('destination', bytes(range(256))*256),
                               ('source', b''.join(bytes([i])*256 for i in range(256))),
                               ('add', bytes(min(255,i//256+i%256) for i in range(65536))),
                               ('multiply',bytes(round((i//256)*(i%256)/255) for i in range(65536))),
                               ('xor',bytes((i//256)^(i%256) for i in range(65536)))]:
            self.assertEqual(table(mode), expected)
        pal = [0,0xffff,0x8410,0x8410]+[0]*252
        self.assertEqual(table('alpha',pal,Fraction(1,2))[256],2)
        self.assertEqual(table('add',pal,key=1)[256:512],bytes(range(256)))


if __name__ == '__main__':
    unittest.main()
