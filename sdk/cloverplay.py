"""Render a PCM sample or Clover sequence by booting a native preview disk."""
import argparse
from io import BytesIO
from pathlib import Path
from struct import iter_unpack, pack as binary
import subprocess
from tempfile import TemporaryDirectory
import wave

from boot import pack, SECTOR
from cloverpatch import decode, encode, extension, INDEXED
from disk import build, catalog
from furyasm import assemble
from furyaudio import RATE, ARAM
from outputs import check_outputs, write_output

START = 60000
DEFAULT = '{"version":1,"registers":{"PAN":128,"SUSTAIN":2047,"RATE":4096,"WAVES":1}}'


def score_length(data):
    if not data or len(data) % 8:
        raise ValueError('expected complete eight-byte sequence events')
    elapsed, tempo, loop, batch = 0, 256, None, 0
    events = list(iter_unpack('<IBBH',data))
    i = steps = 0
    while i<len(events):
        delta,op,voice,arg = events[i]
        steps += 1
        batch = 1 if delta else batch+1
        if (steps>1000000 or batch>128 or (voice>=4 and op not in (9,10)) or op>10 or
                (op==0)!=(i+1==len(events)) or (op==5 and arg>=128) or
                (op==6 and arg>>8>=len(INDEXED) and arg>>8 not in range(32,38))):
            raise ValueError(f'invalid sequence at byte {i*8}')
        elapsed += max(1,delta*256//tempo) if delta else 0
        i += 1
        if op==4:
            tempo=arg or 256
        elif op==7:
            if loop or not arg:
                raise ValueError('invalid loop count or nesting')
            loop=(i,arg)
        elif op==8:
            if not loop:
                raise ValueError('unmatched loop end')
            start,left=loop
            if left>1:
                i,loop=start,(start,left-1)
            else:
                loop=None
    if loop:
        raise ValueError('unclosed loop')
    return elapsed

def preview_disk(tmp, data, pcm, patch):
    sectors = (len(data)+SECTOR-1)//SECTOR
    source = tmp/'preview.asm'
    constants = (f'.equ PREVIEW_LENGTH,{len(data)}\n.equ PREVIEW_SECTORS,{sectors}\n'
                 f'.equ PREVIEW_PCM,{int(pcm)}\n.equ PREVIEW_START,{START}\n')
    source.write_text(constants+Path(__file__).with_suffix('.asm').read_text())
    patches = patch if isinstance(patch, list) else [patch] * 4
    if not isinstance(patch,list):
        mode = decode(patch)['registers'].get('FX',0)
        if mode & 256:
            raise ValueError('Sampled patches need the project sample bank. Render with clovertracker.py.')
        if 1 <= mode <= 3:
            size = decode(patch)['registers'].get('X_FX_WORDS') or 4096
            if 8*size+len(data)>ARAM:
                raise ValueError('replicated patch workspaces exceed ARAM')
            patches = [patch[:44]+binary('<H',65536-size*(i+1))+patch[46:] for i in range(4)]
    if len(patches) != 4:
        raise ValueError('expected four voice tables')
    workspaces = []
    for table in patches:
        registers = decode(table)['registers']
        if 1 <= registers.get('FX',0)&255 <= 3:
            base = 2*registers['FX_BASE']
            end=base+2*(registers.get('X_FX_WORDS') or 4096)
            if base < len(data) or any(base<hi and end>lo for lo,hi in workspaces):
                raise ValueError('Effect workspace overlaps audio data or another effect')
            workspaces.append((base,end))
    if not 0 < len(data) <= ARAM:
        raise ValueError('preview data must fit in ARAM')
    (tmp/'voice.patch').write_bytes(b''.join(p[:38] for p in patches))
    (tmp/'extras.bin').write_bytes(b''.join(p[38:46].ljust(8,b'\0') for p in patches))
    (tmp/'indexed.bin').write_bytes(b''.join(extension(decode(p)['registers']) for p in patches))
    asset = tmp/'asset'
    asset.write_bytes(data)
    exe = pack(assemble(source)[0])
    disk = build(exe,[],set(),[f'AUDIO.BIN={asset}'])
    if catalog(disk)['AUDIO.BIN'].start != 200*SECTOR:
        raise ValueError('unexpected preview file placement')
    return disk


def render(args, tmp, image, count):
    path = tmp/'preview.f32'
    path.write_bytes(image)
    wav = tmp/'capture.wav'
    ticks = ((START+count)*24000000+RATE-1)//RATE
    result = subprocess.run([args.emulator.resolve(),args.rom,str(ticks),'--disk',path,'--audio',wav],
                            capture_output=True,text=True)
    if result.returncode or ' fault 0 regs ' not in result.stdout:
        raise ValueError(result.stderr or 'emulator failed')
    primary = result.stdout.splitlines()[1]
    if ' fault 0 regs ' not in primary or primary.split(' regs ')[1].split()[7] != '600d':
        raise ValueError('guest did not start audio at the requested boundary')
    output = BytesIO()
    with wave.open(str(wav),'rb') as src, wave.open(output,'wb') as dest:
        if src.getparams()[:4] != (2,2,RATE,START+count):
            raise ValueError('incorrect emulator stream size')
        src.setpos(START)
        dest.setparams((2,2,RATE,count,'NONE',''))
        dest.writeframes(src.readframes(count))
    return output.getvalue()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    source = p.add_mutually_exclusive_group(required=True)
    source.add_argument('--pcm',type=Path)
    source.add_argument('--sequence',type=Path)
    p.add_argument('--patch',type=Path,help='apply a raw voice table to all sequence voices')
    p.add_argument('--frames',type=int,help='override preview length, 1 frame to 10 minutes')
    p.add_argument('--emulator',type=Path,default=Path('build/fm16'))
    p.add_argument('--rom',type=Path,default=Path('build/furyos.bin'))
    p.add_argument('--disk-out',type=Path,help='also keep the preview disk')
    p.add_argument('-o','--output',type=Path,required=True)
    args = p.parse_args()
    try:
        path = args.pcm or args.sequence
        inputs = {item.resolve() for item in (path,args.rom,args.emulator,Path(__file__).with_suffix('.asm'))}
        with path.open('rb') as stream:
            data = stream.read(ARAM+1)
        if not 0<len(data)<=ARAM:
            p.error('expected nonempty input fitting in ARAM')
        patch = encode(DEFAULT)
        if args.patch:
            if args.pcm:
                p.error('--patch applies to sequences')
            inputs.add(args.patch.resolve())
            patch = args.patch.read_bytes()
        settings = decode(patch)['registers']
        if args.sequence and len(data)%8==0 and any(
                op==5 and slot>=4 for _,op,_,slot in iter_unpack('<IBBH',data)):
            p.error('the preview guest initializes only program slots 0 through 3')
        count = len(data) if args.pcm else score_length(data)+settings['RELEASE']+1
        if args.frames is not None:
            count = args.frames
        if not 1 <= count <= RATE*600:
            p.error('choose --frames from 1 frame to 10 minutes')
        check_outputs([args.output]+([args.disk_out] if args.disk_out else []),inputs)
        with TemporaryDirectory() as folder:
            tmp = Path(folder)
            image = preview_disk(tmp,data,bool(args.pcm),patch)
            result = render(args,tmp,image,count)
        if args.disk_out:
            write_output(args.disk_out,image,inputs)
        write_output(args.output,result,inputs)
        print(f'{count} stereo frames at {RATE} Hz')
    except (ValueError,OSError,wave.Error) as error:
        p.error(str(error))


if __name__ == '__main__':
    main()
