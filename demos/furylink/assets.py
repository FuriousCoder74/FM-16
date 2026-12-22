"""Build RGB565 control panels and empty, fixed-size FuryFS capture slots."""
from pathlib import Path
from struct import pack
from array import array
import sys

root = Path(__file__).resolve().parents[2]
rows = (root/'firmware/assets.inc').read_text().split('font:\n')[1].splitlines()[:128]
font = b''.join(pack('<H', int(v)) for line in rows for v in line.split()[1].split(','))

def rect(x,y,w,h,c):
    for j in range(y,y+h):
        start = j*320+x
        surface[start:start+w] = array('H',[c])*w

def text(x,y,s,c=0xf7df):
    for ch in s:
        start = (ord(ch)-32)*64
        for i,b in enumerate(font[start:start+64]):
            if b:
                surface[320*(y+i//8)+x+i%8] = c
        x+=8

for camera in (True,False):
    surface = array('H',[0x0907])*64000
    rect(0,0,320,25,0x11ca)
    text(13,9,'FURY / CAMERA' if camera else 'FURY / SCANNER',0x7fdb)
    text(188,9,'160 X 100  10FPS' if camera else '640 X 800  RGB')
    rect(78,34,164,104,0x4470)
    rect(80,36,160,100,0)
    if camera:
        text(12,52,'LIVE')
        text(12,77,'REC')
        text(12,102,'AUDIO')
        text(254,52,'TAKE')
        text(254,77,'SAVED')
        text(254,102,'ERROR')
        text(12,151,'R RECORD  SPACE STILL  P PLAY  S SAVE')
        text(12,166,'L LOAD CLIP  V LIVE  ESC EXIT',0x7fdb)
        text(12,181,'S REPLACES CLIP / NEW PHOTO',0xffac)
    else:
        text(12,52,'SCAN')
        text(254,77,'SAVED')
        text(254,102,'ERROR')
        text(12,151,'P PREVIEW   S SCAN AND SAVE')
        text(12,166,'S REPLACES SCAN.FIM',0xffac)
        text(12,181,'ESC CANCEL OR EXIT',0x7fdb)
    if sys.byteorder!='little':
        surface.byteswap()
    Path('camera.img' if camera else 'scanner.img').write_bytes(surface.tobytes())
Path('clip.fcl').write_bytes(bytes(684612))
Path('scan.fim').write_bytes(bytes(1024512))
