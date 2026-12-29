"""Run INT 3 management requests in PRAM. Validate both resulting volumes offline."""
import mmap
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'sdk'))
import boot
import disk
import furyasm
import furyfs2

# Generate the DRAM blocks and an assembly assertion for every expected word.
# R7 identifies the failing call even if the firmware abandons the app stack.
code = ['.section PRAM', 'ldi r7,0xa000', 'ldi r8,0x7312']
data = ['.section DRAM']
steps = []
blocks = {}


def request(op, path='', other='', *, status=0, flags=0, version=1, words=None, offset=0, bank=16, address=None):
    key = (path, other, flags, version)
    if key not in blocks:
        block = len(blocks)*544
        blocks[key] = block
        data.extend([f'.org {0x100000+block}', f'.word {version},{flags}',
                     f'.org {0x100010+block}', f'.string "{path}\\0"',
                     f'.org {0x100090+block}', f'.string "{other}"',
                     f'.org {0x100210+block}', '.word 0x55aa'])
    block = blocks[key]
    steps.append((op, path, other, status, words))
    code.extend(['inc r7', f'ldi r0,{op}', f'ldi r2,{block+offset if address is None else address}', f'ldi r3,{bank}',
                 'int 3', f'ldi r1,{status}', 'cmp r0,r1', 'jnz failed',
                 'ldi r1,0x7312', 'cmp r8,r1', 'jnz failed',
                 f'ldi r2,{block}', 'ldi r3,16'])
    for pos, expected in {528: 0x55aa, **(words or {})}.items():
        code.extend([f'ld r0,[r2],{pos}', f'ldi r1,{expected}', 'cmp r0,r1', 'jnz failed'])


payload = bytes(range(251))*283
root = 'link2:/'
source = root+'data'
request(13, source, version=2, status=1)
request(13, offset=1, status=1)
request(13, bank=17, status=1)
request(13, address=0xfdf2, status=1)
request(13, 'A'*127, status=1)
request(17, source, 'A'*128, status=1)
request(13, source, words={8: 1, 272: 0x4144, 284: 0, 288: len(payload)&65535, 290: 1, 292: 0x4567})
request(9, source, offset=16)
request(15, root+'busy', status=2)
request(8, status=0)
request(4)
request(14, root, words={8: 8, 10: 0, 272: 0x4144})
request(14, root, words={4: 0, 6: 0, 8: 2, 10: 1, 272: 0x3846})
request(14, root, words={8: 8, 10: 0})
request(15, root+'docs')
request(14, root, status=1)
request(15, root+'docs', status=1)
request(15, root+'absent/sub', status=1)
request(17, source, 'disk:/copy')
request(17, source, 'disk:/copy', status=1)
request(16, 'disk:/copy', 'dir/new', status=1)
request(16, 'disk:/copy', 'renamed')
request(17, 'disk:/renamed', root+'docs/back')
request(17, root+'docs/back', root+'docs/temp')
request(16, root+'docs/temp', 'back', status=1)
request(13, root+'docs', words={284: 1})
request(14, root+'docs', words={8: 3, 10: 1, 272: 0x2e2e})
request(18, root+'docs/temp', status=1)
request(18, root+'docs/temp', flags=1)
request(13, root+'docs/temp', status=1)
for path in ('disk:/boot.exe', root+'boot.exe', root+'docs', root+'f1'):
    request(18, path, flags=1, status=1)
request(14, 'LINK2:/', words={8: 8, 10: 0})
code.extend(['ldi r2,L1_ID&65535', 'ldi r3,241', 'ldi r0,7', 'st r0,[r2],L1_CMD-L1_ID'])
request(14, 'LINK2:/', status=1)
request(13, 'disk:/renamed', words={288: len(payload)&65535, 290: 1})
code.extend(['ldi r7,0x600d', 'failed: halt'])

with tempfile.TemporaryDirectory() as temp:
    folder = Path(temp)
    asm, hd, f32, saved = [folder/name for name in ('test.asm','hd','internal','saved')]
    asm.write_text('\n'.join(code + data))
    exe = boot.pack(furyasm.assemble(asm)[0], version=2)
    f32.write_bytes(disk.build(exe, [], set()))
    furyfs2.create(hd, 'TEST')
    with hd.open('r+b') as f, mmap.mmap(f.fileno(), 0) as image:
        # A fragmented source and a second directory cluster after 248 holes.
        chain = [3, 32760] + list(range(4, 11))
        for i, cluster in enumerate(chain):
            link = chain[i+1] if i+1 < len(chain) else disk.END
            disk.LINK.pack_into(image, 512+2*cluster, link)
            pos = furyfs2.offset(cluster)
            chunk = payload[i*8192:(i+1)*8192]
            image[pos:pos+len(chunk)] = chunk
        start = furyfs2.offset(2)
        disk.RECORD.pack_into(image, start, b'DATA', 0, 0, 3, len(payload))
        disk.LINK.pack_into(image, start+20, 0x4567)
        disk.LINK.pack_into(image, 516, 42)
        disk.LINK.pack_into(image, 512+2*42, disk.END)
        for i in range(1, 10):
            name = b'BOOT.EXE' if i == 9 else f'F{i}'.encode()
            pos = start+32*i if i < 8 else furyfs2.offset(42)+32*(i-8)
            disk.RECORD.pack_into(image, pos, name, 2 if i==1 else 0, 0, 10+i, 1)
            disk.LINK.pack_into(image, 512+2*(10+i), disk.END)
        furyfs2.tree(image)

    # A second app expects the source to disappear after the first write.
    asm.write_text(r'''ldi r7,0xbad
ldi r0,17
ldi r2,0
ldi r3,16
int 3
dec r0
jnz failed
ldi r0,13
ldi r2,0
ldi r3,16
int 3
test r0,r0
jnz failed
ldi r7,0x600d
failed: halt
.section DRAM
.word 1,0
.org 0x100010
.string "LINK2:/DATA\0"
.org 0x100090
.string "DISK:/PARTIAL\0"
''')
    interrupted = folder/'interrupt.f32'
    interrupted.write_bytes(disk.build(boot.pack(furyasm.assemble(asm)[0]), [], set()))
    subprocess.run([sys.argv[2], interrupted, hd], check=True)

    output = subprocess.check_output([sys.argv[1], 'furyos.bin', '340000000', '--disk', f32,
                                      '--save-copy', saved, '--link2-rw', hd, '--require', 'pram'], text=True)
    marker = int(output.split('regs ')[1].split()[7], 16)
    if marker != 0x600d or output.count('fault 0') != 2:
        raise AssertionError((steps[marker-0xa001] if 0xa000 < marker <= 0xa000+len(steps) else '', output))
    image = saved.read_bytes()
    rows = disk.tree(image)
    assert set(rows) == {'BOOT.EXE','RENAMED'}
    row = rows['RENAMED']
    assert disk.contents(image, row['clusters'], row['bytes']) == payload
    with hd.open('rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as image:
        rows = furyfs2.tree(image)
        assert len(rows) == 12 and rows['F1']['flags'] == 2 and 'BOOT.EXE' in rows
        assert furyfs2.contents(image, rows['DOCS/BACK']) == payload
        assert rows['DOCS/BACK']['timestamp'] == row['timestamp']
