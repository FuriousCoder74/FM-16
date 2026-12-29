"""Cold boot tests on disposable images, including two HDs with the same label."""
from pathlib import Path
import mmap
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'sdk'))
import boot
import disk
import furyasm
import furyfs2


def make_hd(path, marker=0, damage=None):
    furyfs2.create(path, 'SYSTEM')
    if not marker:
        return
    # Verify BOOT:/ against a different length on each drive, then return to
    # the monitor with a marker in R7 so the harness can also exercise RUN.
    source = path.with_suffix('.asm')
    source.write_text(f'''ldi r7,0xbad
ldi r0,9
ldi r2,0
ldi r3,16
int 3
test r0,r0
jnz done
ldi r0,{marker}
cmp r1,r0
jnz done
mov r7,r1
done: int 1
.section DRAM
.string "BOOT:/MARK\\0"
''')
    exe = boot.pack(furyasm.assemble(source)[0], version=2)
    with path.open('r+b') as f, mmap.mmap(f.fileno(), 0) as image:
        root = furyfs2.offset(2)
        for i, (name, payload) in enumerate([(b'BOOT.EXE', exe), (b'MARK', bytes(marker))]):
            cluster = 3 + i
            disk.RECORD.pack_into(image, root + i*32, name, 0, 0, cluster, len(payload))
            disk.LINK.pack_into(image, 512 + 2*cluster, disk.END)
            pos = furyfs2.offset(cluster)
            image[pos:pos+len(payload)] = payload
        furyfs2.tree(image)
        if damage == 'header':
            image[0] ^= 1
        if damage == 'fat':
            image[512] ^= 1
        if damage == 'exe':
            image[furyfs2.offset(3)] ^= 1


with TemporaryDirectory() as tmp:
    root = Path(tmp)
    make_hd(root/'one', 101)
    make_hd(root/'two', 102)
    make_hd(root/'empty')
    make_hd(root/'badfs', 103, 'header')
    make_hd(root/'badexe', 104, 'exe')
    make_hd(root/'badfat', 105, 'fat')
    subprocess.run([sys.argv[1], root], check=True)
    cli = [sys.argv[2], 'furyos.bin', '58000000', '--link2', root/'two', '--boot']
    recording = root/'startup.events'
    startup = cli + ['internal,link2', '--require', 'pram']
    output = subprocess.check_output(startup + ['--record', recording], text=True)
    header = recording.read_text()
    assert '--boot internal,link2' in header and '# link2 card 9 ro fnv1a64 ' in header
    assert ' serial ' in header and str(root) not in header
    assert subprocess.check_output(startup + ['--replay', recording], text=True) == output
    assert output.split(' regs ')[1].split()[7] == '66', output
    for order in ('', 'link0', 'internal,', 'link2,link2', 'ready,link1', 'SYSTEM'):
        result = subprocess.run(cli + [order], capture_output=True, text=True)
        assert result.returncode and 'expected ready' in result.stderr, result
