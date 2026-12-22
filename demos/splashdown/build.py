"""Build a self-contained, fixed-layout Splashdown disk from supplied assets."""
from pathlib import Path
import sys
import zlib
from struct import unpack_from, pack

here = Path(__file__).resolve().parent
sys.path.insert(0,str(here.parents[1]/'sdk'))
from furyasm import assemble, symbol_bytes
from boot import pack as executable
from disk import build, catalog, RECORD, ROOT, CLUSTER, SECTOR
from outputs import write_output

out = Path(sys.argv[1]).resolve()
out.mkdir(exist_ok=True,parents=True)
story = (here/'Splashdown.z5').read_bytes()
pdf = (here/'Splashdown.pdf').read_bytes()
def check(ok):
    if not ok:
        raise ValueError('unexpected Splashdown revision or resource layout')
def word(n):
    return unpack_from('>H',story,n)[0]
check(len(story)==287*512 and story[0]==5 and word(14)<=24576 and
      sum(story[64:word(26)*4])&65535==word(28)==0xbf86)
assets = here/'pages.zlib'
if '--refresh' in sys.argv:
    data = b''.join((out/f'{name}.img').read_bytes() for name in ['font','menu','manual'])
    assets.write_bytes(pack('<I',zlib.crc32(pdf))+zlib.compress(data,9))
raw = assets.read_bytes()
check(unpack_from('<I',raw)[0]==zlib.crc32(pdf))
data = zlib.decompress(raw[4:])
check(len(data)==65536+1536000+23552000)
sources = [('SPLASH.Z5',here/'Splashdown.z5',200)]
layout = bytearray()
for name,start,size in [('SAVE1.DAT',488,64),('SAVE2.DAT',552,64),('SAVE3.DAT',616,64),
                        ('SAVE4.DAT',680,64),('SCRIPT.TXT',744,128)]:
    (out/name).write_bytes(bytes(512*size))
    sources.append((name,out/name,start))
for name,start,end in [('FONT.IMG',872,1000),('TITLE.IMG',1000,4000),('PAGES.IMG',4000,50000)]:
    (out/name).write_bytes(data[(start-872)*512:(end-872)*512])
    sources.append((name,out/name,start))
sources.append(('ORIGINAL.PDF',here/'Splashdown.pdf',50000))
for name,path,lba in sources[:6]:
    layout.extend(RECORD.pack(name.encode(),0,0,2+(lba*SECTOR-ROOT)//CLUSTER,path.stat().st_size))
def words(label,data):
    return label+':\n'+''.join('.word '+','.join(map(str,data[i:i+16]))+'\n' for i in range(0,len(data),16))
palette = [(i<<11)|(round(i*63/31)<<5)|i for i in range(32)]
palette.extend((round(r*31/5)<<11)|(round(g*63/5)<<5)|round(b*31/5)
               for r in range(6) for g in range(6) for b in range(6))
text = ''.join(f'.equ {name},{word(n)}\n' for name,n in [('objects',10),('globals',12),('dictionary',8),('abbrevs',24)])
text += f'.equ story_end,{word(26)*4-131072}\n'
text += words('layout',list(unpack_from('<96H',layout)))+words('manual_pal',palette)
text += words('ink_pal',[(1+i*24//31)<<11 | (3+i*51//31)<<5 | (5+i*25//31) for i in range(32)])
(out/'assets.inc').write_text(text)
for name in ('main.asm','vm.inc','text.inc','objects.inc','input.inc','save.inc'):
    (out/name).write_bytes((here/name).read_bytes())
parts,symbols = assemble(out/'main.asm')
(out/'game.map').write_bytes(symbol_bytes(symbols))
image = build(executable(parts),[],set(),[f'{n}={p}' for n,p,lba in sources])
files = catalog(image)
check(all(files[n].start==lba*512 for n,p,lba in sources))
write_output(out.parent/'Splashdown.f32',image,{here/'Splashdown.pdf',here/'Splashdown.z5'})
