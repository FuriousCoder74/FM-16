"""Compile a FuryStudio CloverTracker project with the existing guest preview path."""
import argparse
import base64
import furyaudio
from fractions import Fraction
import json
import struct
import disk
from pathlib import Path
from tempfile import TemporaryDirectory

import cloverpatch
import cloverplay
from cloverseq import Score, pitch
from furyaudio import RATE, ARAM
from outputs import write_output
from validation import require, unique

TIE = 1  # Continue the preceding note on this channel for another row.
RANGES = dict(a=4, b=4, mix=255, pan=255, attack=4410, decay=11025, sustain=2047,
              release=11025, filter=255, drive=64, gate=100)


EXTRA = dict(resonance=255, crush=11, hold=255, fx=4, paramA=255, paramB=255, wet=255, extra=255)
DEFAULTS = dict(resonance=0, crush=0, hold=0, fx=0, paramA=128, paramB=120,
                wet=90, extra=64, pcm='', loop=False)


def upgrade(song):
    if song['version'] == 1:
        for v in song['voices']:
            v.update(DEFAULTS)
        song['version'] = 2


CONTROL_KEYS = [k[2:].lower() for k in cloverpatch.INDEXED]
MOD_DEFAULTS = dict(zip(CONTROL_KEYS,cloverpatch.DEFAULT.values()),loopStart=0,loopEnd=0)


def upgrade_controls(song):
    upgrade(song)
    if song['version']==2:
        for v in song['voices']:
            v.update(MOD_DEFAULTS)
        song['version']=3


def workspace(v):
    return 2*(v.get('fx_words') or 4096) if 1<=v.get('fx',0)<=3 else 0


def sample(v):
    raw = base64.b64decode(v.get('pcm',''), validate=True)
    require(base64.b64encode(raw).decode() == v.get('pcm',''), 'Noncanonical PCM data')
    return raw


def bank(song):
    return b''.join(sample(v) for v in song['voices'])


def pcm_rate(note):
    return round(4096 * 2 ** ((note-60)/12))


def budget(song, seq):
    return len(seq)+len(bank(song))+sum(workspace(v) for v in song['voices'])


def compile_song(song):
    require(type(song) is dict and set(song) == {'version','bpm','voices','patterns'}
            and type(song['version']) is int and song['version'] in (1,2,3), 'Expected CloverTracker v1, v2 or v3')
    bpm, voices, patterns = song['bpm'], song['voices'], song['patterns']
    require(type(bpm) is int and 50 <= bpm <= 240, 'Tempo must be 50–240 BPM')
    require(type(voices) is list and len(voices) == 4, 'Expected four Clover voices')
    patches = []
    for i, v in enumerate(voices):
        require(type(v) is dict and set(v) == set(RANGES) | {'mute','name'} | (set(DEFAULTS) if song['version']>=2 else set()) | (set(MOD_DEFAULTS) if song['version']==3 else set())
                and type(v['mute']) is bool and isinstance(v['name'],str)
                and 1 <= len(v['name']) <= 14 and v['name'].isprintable(), f'Invalid voice {i+1}')
        for k, limit in RANGES.items():
            require(type(v[k]) is int and (5 if k == 'gate' else 0) <= v[k] <= limit,
                    f'Voice {i+1} {k} out of range')
        if song['version'] >= 2:
            for k, limit in EXTRA.items():
                require(type(v[k]) is int and 0 <= v[k] <= limit, f'Voice {i+1} {k} out of range')
            require(isinstance(v['pcm'],str) and type(v['loop']) is bool and (v['pcm'] or not v['loop']),
                    'Expected base64 PCM and a loop flag')
        if song['version']==3:
            start,end=v['loopStart'],v['loopEnd']
            require(type(start) is int and type(end) is int and
                    ((start==end==0) or 0<=start<(end or len(sample(v)))<=len(sample(v))),
                    'Invalid sample loop points')
            require(type(v['fx_words']) is int and 0<=v['fx_words']<=65535, 'Invalid effect size')
    require(type(patterns) is list and 1 <= len(patterns) <= 8, 'Expected 1–8 patterns')
    step = Fraction(RATE * 15, bpm)
    rows = []
    for pattern in patterns:
        require(type(pattern) is list and len(pattern) == 16, 'Expected 16 rows per pattern')
        for row in pattern:
            require(type(row) is list and len(row) == 4, 'Expected four notes per row')
            for key in row:
                require(type(key) is int and (key in (0, TIE) or 24 <= key <= 95),
                        'Expected a rest, tie or C1–B6')
            rows.append(row)
    events = []
    for r, row in enumerate(rows):
        for k, key in enumerate(row):
            if key in (0, TIE) or voices[k]['mute']:
                continue
            # Look across pattern boundaries, but never wrap to the first row.
            last = r
            while last + 1 < len(rows) and rows[last + 1][k] == TIE:
                last += 1
            events.append((round(step * r), 1, k, pcm_rate(key) if voices[k].get('pcm') else pitch(key)))
            events.append((round(step * last + step * voices[k]['gate']/100), 2, k, 0))
    score = Score()
    # Stable time sort keeps a 100% gate's release before the following note-on.
    for event in sorted(events, key=lambda event:event[0]):
        score.emit(*event)
    frames = round(len(patterns) * 16 * step)
    score.emit(frames, 0)
    cursor, top = len(score.data), ARAM
    for v in voices:
        fields = {key.upper(): v[key] for key in RANGES if key not in ('a','b','gate')}
        fields['WAVES'] = v['a'] | v['b'] << 4
        if song['version'] >= 2:
            if song['version']==3:
                fields.update(('X_'+k.upper(),v[k]) for k in CONTROL_KEYS)
            fields['FILTER'] |= v['resonance'] << 8
            fields['CRUSH'] = v['crush'] | v['hold'] << 8
            fields['FX'] = v['fx']
            fields['FX_PARAMS'] = v['paramA'] | v['paramB'] << 8
            fields['FX_MIX'] = v['wet'] | v['extra'] << 8
            if 1 <= v['fx'] <= 3:
                top -= workspace(v)
                require(top>=cursor,'Effect workspace exceeds ARAM')
                fields['FX_BASE'] = top//2
            if v['pcm']:
                end = cursor+len(sample(v))
                require(end <= top, 'Sequence, samples and effects exceed 128 KiB ARAM')
                loop=cursor+v.get('loopStart',0)
                limit=cursor+v['loopEnd'] if v['loop'] and v.get('loopEnd') else end
                for key, address in [('START',cursor),('END',limit),('LOOP',loop)]:
                    fields[key], fields[key+'_H'] = address & 65535, address >> 16
                fields['RATE'] = 4096
                fields['FX'] |= 256 | (512 if v['loop'] else 0)
                cursor = end
        patches.append(cloverpatch.encode(json.dumps(dict(version=song['version'],registers=fields))))
    require(cursor <= top, 'Sequence, samples and effects exceed 128 KiB ARAM')
    return score.data, patches, frames


# CT02 stores the extended voice fields after the CT01 voice names.
FIELDS = ('a','b','mix','pan','attack','decay','sustain','release','filter','drive','gate','mute')


def encode_editor(song):
    compile_song(song)
    patterns = song['patterns']
    data = struct.pack('<4sHH', f"CT0{song['version']}".encode(), song['bpm'], len(patterns))
    data += bytes(n for p in patterns for row in p for n in row).ljust(512, b'\0')
    for v in song['voices']:
        data += struct.pack('<12H', *(v[k] for k in FIELDS))
    for v in song['voices']:
        data += v['name'].encode('utf-8').ljust(56, b'\0')
    if song['version'] >= 2:
        cursor = 0
        for v in song['voices']:
            end = cursor+len(sample(v))
            data += struct.pack('<8HIIH',*(v[k] for k in EXTRA),cursor,end,v['loop'])
            cursor = end
        require(cursor <= 98304, 'Native editor reserves 32 KiB for live effects. Use at most 96 KiB of PCM.')
    data=data.ljust(1024,b'\0')
    if song['version']==3:
        require(sum(workspace(v) for v in song['voices'])<=32768,'Live editor effects exceed 32 KiB')
        for v in song['voices']:
            data += struct.pack('<18HII',*(v[k]&65535 for k in CONTROL_KEYS),v['loopStart'],v['loopEnd'])
        data=data.ljust(1536,b'\0')
    return data


def editor_file(song):
    # Reserve space for an in-place upgrade when a guest edits extended controls.
    data=encode_editor(song)
    if len(data)==1024:
        data+=(cloverpatch.extension({})+bytes(8))*4
    return data.ljust(1536,b'\0')


def decode_editor(data, pcm=b""):
    require(len(data) in (1024,1536) and data[:4] in (b'CT01',b'CT02',b'CT03'), 'Unknown tracker data')
    bpm, count = struct.unpack_from('<HH', data, 4)
    require(1 <= count <= 8, 'Invalid pattern count')
    voices = []
    for i in range(4):
        voice = dict(zip(FIELDS, struct.unpack_from('<12H',data,520+24*i)))
        require(voice['mute'] <= 1, 'Invalid mute flag')
        voice['mute'] = bool(voice['mute'])
        voice['name'] = data[616+56*i:672+56*i].rstrip(b'\0').decode('utf-8')
        voices.append(voice)
    patterns = [[list(data[i:i+4]) for i in range(p,p+64,4)] for p in range(8,8+64*count,64)]
    song = dict(version=1, bpm=bpm, voices=voices, patterns=patterns)
    if data[:4] != b'CT01':
        upgrade(song)
        for i,v in enumerate(voices):
            *params,first,end,loop = struct.unpack_from('<8HIIH',data,840+26*i)
            v.update(zip(EXTRA,params))
            v.update(pcm=base64.b64encode(pcm[first:end]).decode(),loop=bool(loop))
    if data[:4] == b'CT03':
        require(len(data)==1536,'Truncated CT03 record')
        upgrade_controls(song)
        for i,v in enumerate(voices):
            *controls,start,end=struct.unpack_from('<18HII',data,1024+i*44)
            v.update(zip(CONTROL_KEYS,controls))
            if v['f_depth']>=32768:
                v['f_depth']-=65536
            v.update(loopStart=start,loopEnd=end)
    require((editor_file(song) if len(data)==1536 else encode_editor(song)) == data and bank(song) == pcm, 'Noncanonical editor data')
    return song


def read_editor(image):
    files = disk.catalog(image)
    for name, lba, size in [('SONG.DAT',200,(1024,1536)), ('PANEL.IMG',204,(256000,))]:
        entry = files.get(name)
        require(entry and entry.start == lba*disk.SECTOR and entry.size in size,
                'Expected a CloverTracker editor disk')
    offset = files['SONG.DAT'].start
    pcm = b''
    if 'SAMPLE.PCM' in files:
        asset = files['SAMPLE.PCM']
        require(asset.start==704*disk.SECTOR and asset.size<=98304, 'Invalid native PCM placement')
        pcm = image[asset.start:asset.start+asset.size]
    return decode_editor(image[offset:offset+files['SONG.DAT'].size],pcm)


def editor_disk(song, assets, inputs):
    exe = assets/'BOOT.EXE'
    panel = assets/'panel.img'
    inputs.update([exe.resolve(), panel.resolve()])
    with TemporaryDirectory() as folder:
        path = Path(folder)/'song.dat'
        path.write_bytes(editor_file(song))
        resources = [f'SONG.DAT={path}', f'PANEL.IMG={panel}']
        if bank(song):
            samples = Path(folder)/'bank.pcm'
            samples.write_bytes(bank(song))
            resources.append(f'SAMPLE.PCM={samples}')
        image = disk.build(exe.read_bytes(), [], inputs, resources)
        require(read_editor(image) == song, 'Editor disk verification failed')
        return image


def sample_entries(source):
    rows = disk.tree(source)
    takes = {name: row for name, row in rows.items()
             if name.endswith('.PCM') and not row['flags'] & 1
             and 0 < row['bytes'] <= 2*RATE and row['bytes'] % 2 == 0}
    require(takes, 'No CloverSampler PCM files found')
    # Only the legacy boot slot has padding and an external byte count.
    if 'CAPTURE.PCM' in takes and 'PANEL.IMG' in rows and 'BOOT.EXE' in rows:
        take = takes['CAPTURE.PCM']
        if take['clusters'][0] == disk.FIRST_RESOURCE and 'TAKE.LEN' in rows:
            info = rows['TAKE.LEN']
            require(take['bytes'] == 2*RATE and info['bytes'] == 2 and
                    disk.cluster_offset(info['clusters'][0]) == 788*disk.SECTOR,
                    'Invalid sampler length file')
            length, = struct.unpack('<H', disk.contents(source,info['clusters'],2))
            require(0 < length <= take['bytes'] and length%2 == 0, 'Invalid sampler length')
            take['bytes'] = length
    return takes


def load_sample(path, name=None):
    source = path.read_bytes()
    if source.startswith(disk.SUPER):
        takes = sample_entries(source)
        require(name or len(takes)==1, 'Multiple recordings found. Select one with --take NAME.PCM')
        key = name.upper() if name else next(iter(takes))
        require(key in takes, 'Recording not found')
        row = takes[key]
        return disk.contents(source,row['clusters'],row['bytes'])
    require(not name, '--take requires a FuryDisk')
    return furyaudio.convert(*furyaudio.decode(source))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('project', type=Path)
    p.add_argument('format', choices=['check','seq','patch','wav','f32','editor','import','sample','pcm','takes','bank'])
    p.add_argument('-o','--output', type=Path)
    p.add_argument('--take',help='PCM filename on a recording disk')
    p.add_argument('--sample',type=Path,help='WAV, AIFF or CloverSampler disk to load on the selected voice')
    p.add_argument('--assets', type=Path, default=Path('build/demos/clovertracker'),
                   help='Directory with the native tracker BOOT.EXE and panel.img')
    p.add_argument('--voice', type=int, choices=range(1,5), default=1)
    p.add_argument('--emulator', type=Path, default=Path('build/fm16'))
    p.add_argument('--rom', type=Path, default=Path('build/furyos.bin'))
    args = p.parse_args()
    try:
        inputs = {x.resolve() for x in (args.project,args.emulator,args.rom)}
        if args.format == 'takes':
            require(args.output and args.project.stat().st_size == disk.SECTORS*disk.SECTOR,
                    'Choose a disk and an output file')
            names = sorted(sample_entries(args.project.read_bytes()))
            write_output(args.output,json.dumps(names).encode(),inputs)
            return
        if args.format == 'pcm':
            require(args.output and args.project.stat().st_size<=64*1024*1024,'Choose an output and audio up to 64 MiB')
            write_output(args.output,load_sample(args.project,args.take),inputs)
            return
        if args.format == 'import':
            require(args.project.stat().st_size == disk.SECTORS*disk.SECTOR, 'Expected a 32 MiB disk')
            song = read_editor(args.project.read_bytes())
        else:
            if args.project.stat().st_size > 262144:
                p.error('Project exceeds 256 KiB')
            song = json.loads(args.project.read_text(), object_pairs_hook=unique)
        seq, patches, frames = compile_song(song)
        if args.format == 'sample':
            require(args.sample and args.sample.stat().st_size<=64*1024*1024,'Choose --sample up to 64 MiB')
            inputs.add(args.sample.resolve())
            upgrade(song)
            pcm = load_sample(args.sample,args.take)
            song['voices'][args.voice-1].update(pcm=base64.b64encode(pcm).decode(),loop=False)
            if song['version']==3:
                song['voices'][args.voice-1].update(loopStart=0,loopEnd=0)
            seq, patches, frames = compile_song(song)
        if args.format != 'check':
            if not args.output:
                p.error('Choose an output file')
            if args.format == 'editor':
                output = editor_disk(song,args.assets,inputs)
            elif args.format in ('import','sample'):
                output = (json.dumps(song,indent=2)+'\n').encode()
            elif args.format == 'bank':
                output = bank(song)
                require(output, 'No samples in project')
            elif args.format == 'seq':
                output = seq
            elif args.format == 'patch':
                output = patches[args.voice-1]
            else:
                with TemporaryDirectory() as folder:
                    tmp = Path(folder)
                    output = cloverplay.preview_disk(tmp,seq+bank(song),False,patches)
                    if args.format == 'wav':
                        output = cloverplay.render(args,tmp,output,frames)
            write_output(args.output,output,inputs)
        print(json.dumps(dict(frames=frames,aram=budget(song,seq),capacity=ARAM)))
    except (OSError,ValueError,RecursionError) as error:
        p.error(str(error))


if __name__ == '__main__':
    main()
