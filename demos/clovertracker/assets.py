"""CloverTracker disk art and immutable lookup tables. Run in the build directory."""
import json
from pathlib import Path
from struct import pack
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'sdk'))
from clovertracker import editor_file, FIELDS, RANGES, EXTRA, TIE, pcm_rate
from cloverseq import pitch
from cloverpatch import LIMITS
from furyaudio import RATE


def words(values):
    return b''.join(pack('<H', v) for v in values)


song = json.loads((root / 'studio/Moonrise.clover').read_text())
Path('song.dat').write_bytes(editor_file(song))
steps = (1, 1, 8, 8, 55, 110, 64, 110, 8, 1, 5, 1)
Path('limits.bin').write_bytes(b''.join(pack('<HHH',5 if k == 'gate' else 0,
    RANGES.get(k, 1), inc) for k, inc in zip(FIELDS, steps)))
with Path('limits.bin').open('ab') as limits:
    for hi,inc in zip([*EXTRA.values(),1], [8,1,1,1,8,8,8,8,1]):
        limits.write(pack('<HHH',0,hi,inc))
    increments=(8,8,8,8,16,16,1,1,55,110,64,110,8,1,1,10,4)
    for (lo,hi),inc in zip(LIMITS,increments):
        limits.write(pack('<hHH',lo,hi,inc))
Path('rates.bin').write_bytes(words(pcm_rate(n) for n in range(96)))
Path('pitches.bin').write_bytes(words(pitch(n) for n in range(96)))
Path('steps.bin').write_bytes(words(round(RATE*15/bpm) for bpm in range(50,241)))
names = 'C- CS D- DS E- F- FS G- GS A- AS B-'.split()
cells = [b'...\0'] * 24
cells[TIE] = b'TIE\0'
Path('notes.bin').write_bytes(b''.join(cells) + b''.join(
    f'{names[n%12]}{n//12-1}\0'.encode() for n in range(24,96)))
Path('numbers.bin').write_bytes(b''.join(f'{n:4}\0'.encode() for n in range(2048)))

# Use the checked-in FuryOS glyphs for static labels, matching INT 0.
rows = (root / 'firmware/assets.inc').read_text().split('font:\n')[1].splitlines()[:128]
font = words(int(v) for line in rows for v in line.split()[1].split(','))
assert len(font) == 4096
pixels = bytearray(640*400)
colors = [0x171b26,0xf1f6ff,0x62ecba,0xaf98ff,0xffba73,0xff819a,0x99a7bc,0x0b0f18,
          0x293042,0xd7e0eb,0x233848,0x304557] + [0]*4
black = (1,3,6,8,10)
colors += [colors[8 if k in black else 9] for k in range(12)] + [0]*4
colors += [colors[8]]*64 + [colors[0]]*16 + [colors[8]]*12
Path('colors.pal').write_bytes(words(((n>>19)<<11) | (((n>>10)&63)<<5) | ((n>>3)&31) for n in colors))


def box(x,y,w,h,c):
    for j in range(y,y+h):
        i = j*640+x
        pixels[i:i+w] = bytes([c])*w


def text(x,y,s,c=1,scale=1):
    for ch in s:
        start = (ord(ch)-32)*64
        for i,b in enumerate(font[start:start+64]):
            if b:
                box(x+i%8*scale,y+i//8*scale,scale,scale,c)
        x += scale*8


box(0,0,640,400,7)
text(14,12,'CLOVER',2,2)
text(110,12,'TRACKER',1,2)
text(244,16,'PAT',6)
text(328,16,'BPM',6)
box(448,8,92,24,0)
box(548,8,80,24,0)
box(12,42,392,246,0)
box(416,42,212,246,0)
text(24,53,'ROW',6)
for v,name in enumerate(('CH 01','CH 02','CH 03','CH 04')):
    text(80+86*v,53,name,2+v)
for r in range(16):
    y = 72+13*r
    text(28,y,f'{r+1:02}',2 if r%4 == 0 else 6)
    box(18,y,4,7,96+r)
    for v in range(4):
        x = 52+86*v
        box(x,y-2,83,11,32+r*4+v)
        box(x+25,y-2,33,11,0)
text(430,53,'VOICE',2)
basic = ('OSC A','OSC B','MIX B','PAN','ATTACK MS','DECAY MS','SUSTAIN','RELEASE MS','FILTER','DRIVE','GATE PCT','MUTE')
labels = list(basic)
for a,b,extra in [('A','B','EXTRA'),('TIME','FEEDBACK','-'),('SIZE','DECAY','DAMPING'),
                  ('RATE','DEPTH','-'),('RATE','DEPTH','FEEDBACK')]:
    labels += ['RESONANCE','DROP BITS','HOLD ADD','EFFECT',a,b,'WET MIX',extra,'LOOP PCM','','','']
labels += ['WIDTH A','WIDTH B','GAIN A','GAIN B','TUNE A Q12','TUNE B Q12','RING SYNC','FILTER TYPE','','','','']
labels += ['ATTACK SMP','DECAY SMP','SUSTAIN','RELEASE SMP','ENV AMOUNT','LFO WAVE','LFO TARGET','RATE X100','LFO DEPTH','','','']
Path('labels.bin').write_bytes(b''.join(f'{s:11}\0'.encode() for s in labels))
for i in range(12):
    y = 74+i*16
    box(422,y,4,7,112+i)
    text(520,y,'-',2)
    text(610,y,'>',2)
text(429,271,'W/E FIELD   R/T ADJUST',2)
box(12,298,128,64,0)
text(23,310,'TAB',6)
text(23,338,'OCTAVE',6)
keymap = bytearray(476*2)
for layer in (False,True):
    white = 0
    for k,ch in enumerate('ZSXDCVGBHNJM'):
        dark = k in black
        x = white*68 - (20 if dark else 0)
        if not dark:
            white += 1
        if dark != layer:
            continue
        w,h = (38,36) if dark else (66,64)
        box(152+x,298,w,h,16+k)
        text(152+x+w//2-4,298+h-14,ch,1 if dark else 7)
        for line in range(1 if dark else 2):
            offset = x+line*476
            keymap[offset:offset+w] = bytes([k+1])*w
text(15,371,'SPACE PATTERN  RETURN SONG  1-8 SELECT  O/P BPM  K SAVE  L TIE  DEL REST',6)
text(15,386,'ARROWS MOVE     -/= OCTAVE    TAB AUDITION/WRITE     ESC STOP   F PAGES',6)
assert len(pixels) == 256000
Path('panel.img').write_bytes(pixels)
Path('keys.bin').write_bytes(keymap)
