"""Exercise the assembled ROM against sparse media, then check it offline."""
import mmap
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'sdk'))
import disk
import furyfs2

tool=Path(disk.__file__).with_name('furydisk.py')
def cli(*args):
    subprocess.run([sys.executable,tool,*args],check=True)


with tempfile.TemporaryDirectory() as temp:
    root=Path(temp)
    hd=root/'hd.f256'
    floppy=root/'backup.f32'
    src=root/'source.f256'
    data=root/'data'
    payload=bytes(range(251))*283
    data.write_bytes(payload)
    floppy.write_bytes(disk.EMPTY_PREFIX)
    with floppy.open('r+b') as f:
        f.truncate(33554432)
    cli('create-hd',src,'--label','ARCHIVE')
    cli('add',src,'ORIGINAL',data,hd)
    with hd.open('r+b') as f, mmap.mmap(f.fileno(),0) as image:
        # Force a fragmented final cluster at the highest address.
        row=furyfs2.tree(image)['ORIGINAL']
        last=row['clusters'][-1]
        start=furyfs2.offset(last)
        image[-8192:]=image[start:start+8192]
        image[start:start+8192]=bytes(8192)
        struct.pack_into('<H',image,512+2*last,0)
        struct.pack_into('<H',image,512+2*(last-1),32760)
        struct.pack_into('<H',image,512+2*32760,65535)
        furyfs2.tree(image)
        for pos in (8,36,56,129*512,512+2*32761,512+2*32760):
            image[pos]^=1
            try:
                furyfs2.tree(image)
                raise AssertionError(f'corrupt field {pos} accepted')
            except ValueError:
                pass
            image[pos]^=1
    script=root/'events'
    tick=45000000
    with script.open('w') as out:
        for command,delay in [
                ('VOLUMES',6000000),('LABEL LINK1 BACKUP',3000000),
                ('COPY ARCHIVE:/ORIGINAL BACKUP:/COPY.BIN',65000000),
                ('MD ARCHIVE:/FILES',10000000),('ASSIGN SAVE ARCHIVE:/FILES',6000000),
                ('COPY LINK1:/COPY.BIN SAVE:/ROUND',65000000),
                ('COPY DISK:/BOOT.EXE ARCHIVE:/TEST.EXE',16000000),
                ('RUN ARCHIVE:/TEST.EXE',16000000),
                ('LABEL LINK2 WORKSHOP',8000000),('EJECT BACKUP',5000000)]:
            for ch in command+'\r':
                for edge in (1,0):
                    print(tick,'key',ord(ch),edge,file=out)
                tick+=16000
            tick+=delay
    output=subprocess.check_output([sys.argv[1],'furyos.bin',str(tick),'--disk','Diagnostics.f32',
        '--link1-rw',floppy,'--link2-rw',hd,'--replay',script,'--require','pram'],text=True)
    assert output.count('fault 0')==2,output
    raw=floppy.read_bytes()
    row=disk.tree(raw)['COPY.BIN']
    assert disk.contents(raw,row['clusters'],row['bytes'])==payload
    with hd.open('rb') as f, mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as image:
        rows=furyfs2.tree(image)
        assert image[40:52].rstrip(b'\0')==b'WORKSHOP', rows
        assert furyfs2.contents(image,rows['FILES/ROUND'])==payload
        assert furyfs2.contents(image,rows['TEST.EXE'])==disk.read_boot(Path('Diagnostics.f32'))
    exported=root/'output.f32'
    cli('copy',hd,'FILES/ROUND',floppy,'ARCHIVED',exported)
    raw=exported.read_bytes()
    row=disk.tree(raw)['ARCHIVED']
    assert disk.contents(raw,row['clusters'],row['bytes'])==payload
    boot=root/'abi.f32'
    subprocess.run([sys.executable,tool.with_name('disk.py'),Path(__file__).with_name('drive_api.asm'),boot],check=True)
    output=subprocess.check_output([sys.argv[1],'furyos.bin','95000000','--disk',boot,
                                    '--link2-rw',src,'--require','pram'],text=True)
    assert ' 600d ' in output and output.count('fault 0')==2,output
    with src.open('rb') as f, mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as image:
        row=furyfs2.tree(image)['ABI.DAT']
        assert row['bytes']==66048 and furyfs2.contents(image,row)[65536:65540]==b'OKAY'
