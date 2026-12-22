"""Build the sampler's immutable panel and reserve one raw take on the disk."""
from pathlib import Path
from struct import pack

root = Path(__file__).resolve().parents[2]
rows = (root/'firmware/assets.inc').read_text().split('font:\n')[1].splitlines()[:128]
font = b''.join(pack('<H', int(v)) for line in rows for v in line.split()[1].split(','))
pixels = bytearray(640*400)

def box(x,y,w,h,c):
    for j in range(y,y+h):
        start = j*640+x
        pixels[start:start+w] = bytes([c])*w

def text(x,y,label,c=1,scale=1):
    for ch in label:
        start = (ord(ch)-32)*64
        for i,b in enumerate(font[start:start+64]):
            if b:
                box(x+i%8*scale,y+i//8*scale,scale,scale,c)
        x += scale*8

text(24,20,'CLOVER',2,2)
text(120,20,'SAMPLER',1,2)
text(474,24,'FURYLINK   /   ADC',3)
box(24,56,592,232,4)
text(40,72,'TAKE 01',2)
text(124,72,'GOLD = SELECTION',3)
for i in range(175):
    box(58+3*i,200,3,4,64+i)
text(292,72,'MONO    8 BIT    22050 HZ    2.00 SEC',3)
box(40,104,560,96,5)
box(58,152,525,1,2)
for i in range(5):
    text(42+131*i,212,('%1.2f'%(i/2)),3)
box(40,240,560,32,0)
text(28,304,'INPUT',7)
for i in range(32):
    box(88+14*i,301,12,13,16+i)
text(552,304,'CLIP',8)
text(28,340,'M INPUT    R RECORD    SPACE FINISH    ESC CANCEL    P PLAY    S SAVE',1)
text(28,368,'Q/W  START       A/D  END       U  RESET       S SAVE AS .PCM',3)
Path('panel.img').write_bytes(pixels)
Path('capture.pcm').write_bytes(bytes(44100))
Path('take.len').write_bytes(pack('<H',44100))
