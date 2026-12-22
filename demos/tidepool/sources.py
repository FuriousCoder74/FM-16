"""Original deterministic art and music source fixtures. No emulator dependencies."""
from pathlib import Path
from struct import pack
import sys
import wave

out = Path(sys.argv[1])
out.mkdir(parents=True,exist_ok=True)
colors = [bytes.fromhex(c) for c in (
    '000000 10132f 201b45 392655 643468 a5456c e46268 ff9966 ffd27f fff2c4 '
    '10223f 17375a 235177 297189 45a698 97ddad 993a56 502747 191f39 fffbe0 '
    'ee7760 af4051 2a2145 3e2853 774069 43305e 26375e'
).split()]
out.joinpath('sea.pal').write_bytes(b''.join(pack('<H',(r>>3)<<11|(g>>2)<<5|(b>>3))
                                             for r,g,b in colors).ljust(512,b'\0'))


def bitmap(name, rows):
    w,h = len(rows[0]),len(rows)
    raw = b''.join(colors[p][::-1] for row in reversed(rows) for p in row)
    assert w%4 == 0 and len(raw) == w*h*3
    header = pack('<2sI4xIIiiHHI20x',b'BM',len(raw)+54,54,40,w,h,1,24,0)
    out.joinpath(name+'.bmp').write_bytes(header+raw)


seed = 196
def rand(n):
    global seed
    seed = (seed*1664525+1013904223) & 0xffffffff
    return (seed>>8)%n


def line(rows,x,y,length,color):
    for i in range(max(0,x),min(len(rows[0]),x+length)):
        rows[y][i] = color


sky = [[(2,3,4,5,6,7,8)[min(6,y//15)] if y<103 else (13,12,11,10)[min(3,(y-103)//24)]
        for x in range(320)] for y in range(200)]
for i in range(80):
    x,y = rand(320),rand(42)
    sky[y][x] = 9 if i%6==0 else 24
for i in range(100):
    x,y = rand(320),25+rand(70)
    line(sky,x,y,2+rand(42),min(8,3+y//15))
for y in range(40,103):
    for x in range(320):
        if (x-207)**2+(y-77)**2 <= 32**2 and y not in (81,89,90,96,97,98):
            sky[y][x] = 9 if y<76 else 8
for ridge, shade in enumerate((24,23,22)):
    for x in range(320):
        height = max(0,abs(x-190)//(3+ridge)-5-ridge*5)
        height += abs((x+ridge*39)%78-39)//3 + rand(2)
        if 155+ridge*12 < x < 252-ridge*8:
            height = max(0,height-22)
        for y in range(103-height,103):
            sky[y][x] = shade
for y in range(103,200):
    for i in range(26):
        line(sky,rand(320),y,rand(13)+1,11+rand(4))
    for i in range(2):
        x = 207+rand(28+(y-103)//3)-21
        line(sky,x,y,rand(23)+3, (8,7,6,5)[min(3,(y-103)//23)])
for i in range(3):
    x,y = 64+i*14,42-(i%2)*7
    for j in range(-4,5):
        sky[y-abs(j)//2][x+j] = 2
bitmap('sunset',sky)

# Transparent pixels use the first palette entry.
boat = [[0]*32 for _ in range(32)]
for y in range(3,25):
    boat[y][16] = 1
    if y < 22:
        line(boat,15-(y-3)*2//3,y,(y-3)*2//3,19 if y<18 else 8)
        line(boat,18,y,(y-3)//2,20)
for y in range(23,29):
    line(boat,1+(y-23)*2,y,30-(y-23)*4,1 if y!=24 else 21)
line(boat,12,3,4,21)
bitmap('boat',boat)
foam = [[0]*336 for _ in range(8)]
for i in range(42):
    for x in range(8):
        u = 7-x if i%2 else x
        foam[2+u//3][8*i+x] = 14
        if u<3:
            foam[3+u//3][8*i+x] = 15
bitmap('foam',foam)
glow = [[0]*64 for _ in range(32)]
for y in range(32):
    for _ in range(3):
        line(glow,8+rand(32)+(y%3)*4,y,rand(12)+3,8 if y<18 else 7)
bitmap('glow',glow)

# A short decaying triangle pluck and an eight-note score at 150 BPM.
with wave.open(str(out/'pluck.wav'),'wb') as f:
    f.setparams((1,2,44100,0,'NONE',''))
    f.writeframes(b''.join(pack('<h', (abs(i%100-50)-25)*1200*(8820-i)//8820)
                           for i in range(8820)))
track = bytearray.fromhex('00 ff 51 03 06 1a 80')
for note in (62,69,72,76,74,69,65,67):
    track.extend([0,0x91,note,90,72,0x81,note,0,24,0xff,1,0])
track.extend([0,0xff,0x2f,0])
out.joinpath('tide.mid').write_bytes(pack('>4sIHHH4sI',b'MThd',6,0,1,96,b'MTrk',len(track))+track)
