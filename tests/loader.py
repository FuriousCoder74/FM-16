"""FM16 v2 boot, qualified RUN and malformed media, using temporary images."""
from pathlib import Path
import mmap
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'sdk'))
import boot
import disk
import furyasm
import furyfs2


def pattern(size):
    return (bytes(range(251)) * (size // 251 + 1))[:size]


def fragmented_hd(path, exe):
    furyfs2.create(path, 'SYSTEM')
    with path.open('r+b') as f, mmap.mmap(f.fileno(), 0) as image:
        size = furyfs2.CLUSTER
        blocks = list(range(3, 3 + (len(exe) + size - 1) // size))
        # Cross a FAT page and the high LBA boundary, then seek back.
        blocks[len(blocks)//2] = furyfs2.LIMIT - 1
        disk.RECORD.pack_into(image, furyfs2.offset(2), b'BOOT.EXE', 0, 0, 3, len(exe))
        for i, (current, link) in enumerate(zip(blocks, blocks[1:] + [disk.END])):
            disk.LINK.pack_into(image, 512 + 2 * current, link)
            data = exe[i*size:(i+1)*size]
            start = furyfs2.offset(current)
            image[start:start+len(data)] = data
        assert furyfs2.contents(image, furyfs2.tree(image)['BOOT.EXE']) == exe


with TemporaryDirectory() as tmp:
    folder = Path(tmp)
    floppy = folder / 'boot.f32'
    hd = folder / 'system.f256'
    source = folder / 'entry.asm'

    def run(mode, *args):
        subprocess.run([sys.argv[1], mode, floppy, *args], check=True)

    def mount(exe):
        floppy.write_bytes(disk.build(exe, [], set()))

    source.write_text('ldi r7,0x600d\nhalt\n')
    small = furyasm.assemble(source)[0]['PRAM']
    for length in (65024, 65536, 66048):
        exe = boot.pack({'PRAM': small.ljust(length - 512, b'!')}, version=2)
        mount(exe)
        run('boot')
        if length == 65536:
            with floppy.open('r+b') as f:
                f.seek(disk.BOOT + 4)
                f.write(b'\x01')
            run('reject')

    # Enter bank 2, call bank 0, return to bank 2 and halt with the success marker.
    source.write_text('ldi r7,0x600c\nret\n.org 0x20000\nldi r2,0\nldi r3,0\n'
                      'callr [r2]\ninc r7\nhalt\n')
    code = furyasm.assemble(source)[0]['PRAM']
    full = [(name, 0, pattern(boot.preload_limit(name))) for name in boot.BANKS]
    full[0] = ('PRAM', 0, code + pattern(262144 - len(code)))
    exe = boot.pack_segments(full, entry=0x20000, version=2)
    assert len(exe) == boot.MAX_V2
    mount(exe)
    run('full')
    run('interrupt')

    # The precise 560 KiB composite from the plan, plus a guarded zero fill.
    parts = [('PRAM', 0, code + pattern(192*1024 - len(code))),
             ('DRAM', 1, pattern(48*1024)),
             ('VRAM', 3, pattern(256*1024)),
             ('VRAM', 0xa0001, 65537), ('ARAM', 65536, pattern(65536))]
    exe = boot.pack_segments(parts, entry=0x20000, version=2)
    assert len(exe) == 560*1024 + 512
    mount(exe)
    run('diskload')
    fragmented_hd(hd, exe)
    run('hd', hd)
    run('cold', hd)

    # Move the source boundary by one byte to force both scratch edges.
    parts[1:3] = [('DRAM', 1, pattern(48*1024 - 1)), ('VRAM', 3, pattern(256*1024 + 1))]
    exe = boot.pack_segments(parts, entry=0x20000, version=2)
    mount(exe)
    run('boot')

    # Damage one field at a time without repacking the invalid input.
    for offset, value in [(8, 192*1024), (24, len(exe)-65536), (40, 0xfffffe00),
                          (44, 65536), (64, 512), (84, 0xc0000)]:
        bad = exe.copy()
        struct.pack_into('<I', bad, offset, value)
        try:
            boot.inspect_exe(bad)
        except ValueError:
            pass
        else:
            raise AssertionError(f'accepted bad field at {offset}')
        with floppy.open('r+b') as f:
            f.seek(disk.BOOT)
            f.write(bad[:512])
        run('reject')
    mount(exe)
    with floppy.open('r+b') as f:
        f.seek(disk.SECTOR + 2*36)
        f.write(b'\xff\xff')
    run('reject')
