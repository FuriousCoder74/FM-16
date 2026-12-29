"""Generate ROM bitmap resources. Each glyph contains seven five-bit rows."""
from pathlib import Path
import sys,colorsys
glyphs={
'A':'0e11111f111111','B':'1e11111e11111e','C':'0f10101010100f','D':'1e11111111111e',
'E':'1f10101e10101f','F':'1f10101e101010','G':'0f10101711110f','H':'1111111f111111',
'I':'0e04040404040e','J':'0702020212120c','K':'11121418141211','L':'1010101010101f',
'M':'111b1515111111','N':'11191513111111','O':'0e11111111110e','P':'1e11111e101010',
'Q':'0e11111115120d','R':'1e11111e141211','S':'0f10100e01011e','T':'1f040404040404',
'U':'1111111111110e','V':'11111111110a04','W':'11111115151b11','X':'11110a040a1111',
'Y':'11110a04040404','Z':'1f01020408101f','0':'0e11131519110e','1':'040c040404040e',
'2':'0e11010204081f','3':'1e01010e01011e','4':'02060a121f0202','5':'1f10101e01011e',
'6':'0e10101e11110e','7':'1f010204080808','8':'0e11110e11110e','9':'0e11110f01010e',
'-':'0000001e000000','.':'00000000000606','>':'00100804081000','?':'0e110102040004',
'/':'01010204081010',':':'00040400040400','_':'0000000000001f','(':'02040808080402',')':'08040202020408'}
out=[]
def words(label,data):
    out.append(label+':')
    for i in range(0,len(data),16):out.append('.word '+','.join(map(str,data[i:i+16])))
palette=[0x0865,0xe71a,0x4f9f,0xfda8]
for i in range(61):
    r,g,b=colorsys.hsv_to_rgb(i/72,.82,1)
    palette.append(round(r*31)*2048+round(g*63)*32+round(b*31))
words('colors',palette)
bayer=[[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]]
bar=[]
for row in bayer:
    # Dither repeats every 32 pixels with a palette increment of three.
    for x in range(32):
        n=x*60
        bar.append(4+n//640+(n%640>row[x%4]*40))
words('spectrum',[a+256*b for a,b in zip(bar[::2],bar[1::2])])
cursor=[]
for y in range(16):
    for j in range(4):
        w=0
        for x in range(4*j,4*j+4):
            inside=x<=y//2 and (x<3 or y<=11)
            w=w*16+(2 if x==0 or x==y//2 or y==15 else 1) * inside
        cursor.append(w)
words('arrow',cursor)
font=[]
for i in range(32,96):
    for row in bytes.fromhex(glyphs.get(chr(i),'00'*7)+'00'):
        font.extend([0]+[(row>>j)&1 for j in reversed(range(5))]+[0,0])
out.append('.packrows 512')
words('font',[a+256*b for a,b in zip(font[::2],font[1::2])])
# Pack the white artwork into 1 bit/pixel. Only regenerating assets.inc
# needs ImageMagick. The six solid stripe segments use separate palette slots.
import subprocess
source = Path(__file__).resolve().parents[1] / 'docs/branding/FM-16 retro startup wordmark-3.png'
mask = subprocess.check_output([
    'magick', str(source), '-crop', '2063x378+64+158', '+repage',
    '-resize', '112x20!', '-colorspace', 'gray', '-threshold', '50%',
    '-depth', '1', 'gray:-'])
assert len(mask) == 20*14
words('machine_title', [256*a+b for a,b in zip(mask[::2],mask[1::2])])
words('logo_colors', [0xffff,0xf800,0xfc80,0xffe0,0x07e0,0x07ff,0x001f])
stripe = [66 + x*6//112 for x in range(112)]
words('logo_stripe', [a+256*b for a,b in zip(stripe[::2],stripe[1::2])])
words('nibbles', [65*((n>>bit)&1)+65*256*((n>>(bit-1))&1)
                  for n in range(16) for bit in (3,1)])
from indicators import indicators
out.append('.org 0xf04000')
icons = bytes(indicators())
assert len(icons) == 15*512
words('indicators', [a+256*b for a,b in zip(icons[::2],icons[1::2])])
Path(sys.argv[1]).write_text('\n'.join(out)+'\n')
