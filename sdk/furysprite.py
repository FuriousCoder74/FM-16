"""Slice a native sheet into Prism sprite art and 16-byte descriptors."""
import argparse
import json
from pathlib import Path
from struct import pack
from outputs import write_output, check_outputs
from prism import VRAM, layer_bits, LAYER_BITS

SIZES = (8,16,32,64)


def sprites(data, stride, w, h, offset, x, y, priority, key,
            fmt='indexed8', bank=0, matrix=None, wrap=False, opaque=False):
    bits = layer_bits(fmt, bank)
    pitch, span = stride*bits//8, w*bits//8
    if w not in SIZES or h not in SIZES or stride <= 0 or stride%w or not data or len(data)%(pitch*h):
        raise ValueError('expected a whole grid of 8, 16, 32 or 64 pixel sprites')
    count = len(data)//(span*h)
    if count > 64 or offset < 0 or offset+len(data)>VRAM or len(data)+16*count>VRAM:
        raise ValueError('sprite count or VRAM bounds exceeded')
    if not (0 <= priority < 16 and 0 <= key < 1<<bits and -32768 <= x <= 32767 and -32768 <= y <= 32767):
        raise ValueError('expected signed 16-bit position, 4-bit priority and key within pixel format')
    flags = 1 | SIZES.index(w)<<3 | SIZES.index(h)<<5 | priority<<8
    if bits == 16 and offset % 2:
        raise ValueError('RGB565 needs a word-aligned offset')
    flags |= {'indexed8':0, 'indexed4':0x1000, 'rgb565':0x2000}[fmt]
    if matrix is not None:
        if matrix % 4 or not 0 <= matrix <= VRAM-24:
            raise ValueError('expected aligned VRAM matrix offset')
        flags |= 128
    elif wrap:
        raise ValueError('wrap requires an affine matrix')
    flags |= (int(wrap)<<15) | (int(opaque)<<14)
    pixels, records = bytearray(), bytearray()
    for row in range(0,len(data),pitch*h):
        for col in range(0,pitch,span):
            records.extend(pack('<HhhIHI',flags,x,y,offset+len(pixels),key | bank<<8,matrix or 0))
            for i in range(row+col,row+col+h*pitch,pitch):
                pixels.extend(data[i:i+span])
    return pixels,records


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path)
    p.add_argument('--width',type=int,required=True,help='sheet width in pixels')
    p.add_argument('--size',nargs=2,type=int,metavar=('WIDTH','HEIGHT'),required=True)
    p.add_argument('--offset',type=lambda s:int(s,0),required=True,help='VRAM byte offset of first sprite')
    p.add_argument('--position',nargs=2,type=int,default=(0,0),metavar=('X','Y'))
    p.add_argument('--priority',type=int,default=0)
    p.add_argument('--key',type=lambda s:int(s,0),default=0)
    p.add_argument('--format',choices=LAYER_BITS,default='indexed8')
    p.add_argument('--bank',type=int,default=0)
    p.add_argument('--matrix',type=lambda s:int(s,0),help='shared inverse matrix VRAM offset')
    p.add_argument('--wrap',action='store_true')
    p.add_argument('--opaque',action='store_true')
    p.add_argument('--art',type=Path,required=True)
    p.add_argument('--descriptors',type=Path,required=True)
    args = p.parse_args()
    try:
        inputs = {args.source.resolve()}
        check_outputs([args.art,args.descriptors],inputs)
        with args.source.open('rb') as stream:
            raw = stream.read(64*64*64*2+1)
        art, records = sprites(raw,args.width,*args.size,args.offset,*args.position,args.priority,args.key,
                               args.format,args.bank,args.matrix,args.wrap,args.opaque)
        write_output(args.art,art,inputs)
        write_output(args.descriptors,records,inputs)
        print(json.dumps(dict(sprites=len(records)//16,vram_bytes=len(art)+len(records))))
    except (OSError,ValueError) as error:
        p.error(str(error))


if __name__ == '__main__':
    main()
