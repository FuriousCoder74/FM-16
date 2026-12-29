"""FuryStudio's local SDK worker. One JSON request and reply per line."""
import io
import json
from struct import Struct
import subprocess
import sys
import wave
from fractions import Fraction
from pathlib import Path

import boot
import clovertracker
import disk
import furyaudio
import furydisk
import furylut
import furysprite
import prism
from furyasm import regions, ops


def checked(condition, message):
    if not condition:
        raise ValueError(message)


def publish(path, data):
    # A panel chooses a new file. Never truncate a source or an existing export.
    with path.open('xb') as stream:
        try:
            stream.write(data)
            stream.flush()
        except OSError:
            path.unlink(missing_ok=True)
            raise
    return dict(name=path.name, size=len(data))


def artwork(source, palette=None, locks=()):
    w,h,pixels = prism.image(source)
    checked(w*h <= 320*240, 'Choose an image up to 76,800 pixels.')
    reserve = None in pixels
    if palette is None:
        palette = prism.palette(pixels,256,reserve)
    else:
        palette = list(palette)
        if locks:
            generated = prism.palette(pixels,256,reserve)
            for i in range(256):
                if i not in locks:
                    palette[i] = generated[i]
    data,_ = prism.convert(w,h,pixels,'indexed8',palette,reserve)
    return dict(width=w,height=h,pixels=list(data),palette=palette)


PAINT_INFO = Struct('<4sHH')


def paint_surface(width, height):
    checked(type(width) is int and type(height) is int and 1 <= width <= 640 and 1 <= height <= 400,
            'Expected a PrismPaint canvas up to 640 by 400')
    if width <= 320 and height <= 200:
        return 'CANVAS.IMG', 64000
    return 'LARGE.IMG', 256000


def assets(kind, q):
    if kind == 'palette':
        checked(len(q['colors'])==256, 'Expected 256 colors')
        return prism.words(q['colors'])
    if kind == 'image':
        return bytes(q['pixels'])
    if kind == 'lut':
        checked(len(q['values'])==65536, 'Expected a 256 by 256 LUT')
        return bytes(q['values'])
    if kind in ('art','sprite'):
        size = q['size']
        data = b''.join(bytes(f) for f in q['frames'])
        art,records = furysprite.sprites(data,size,size,size,q['offset'],
            q['x']-q['hotX'],q['y']-q['hotY'],q['priority'],q['key'])
        return art if kind=='art' else records
    if kind in ('tiles','map0','map1'):
        # Run both planes through one deduplication pass to share tile numbers.
        size,w,h = q['size'],q['width'],q['height']
        atlas = [bytes(t) for t in q['atlas']]
        raw = bytearray()
        for plane in q['planes']:
            checked(len(plane)==w*h, 'Map dimensions do not match')
            for row in range(h):
                for y in range(size):
                    for i in plane[row*w:(row+1)*w]:
                        raw.extend(atlas[i][y*size:(y+1)*size])
        tiles,entries = prism.tiles(raw,w*size,h*2*size,size,q['flips'])
        if kind=='tiles':
            return tiles
        half = len(entries)//2
        return entries[:half] if kind=='map0' else entries[half:]
    if kind in ('pcm','wav'):
        data = bytes(q['pcm'])
        checked(0<len(data)<=furyaudio.ARAM,'Clip must fit in ARAM')
        if kind=='pcm':
            return data
        out = io.BytesIO()
        with wave.open(out,'wb') as stream:
            stream.setparams((1,1,furyaudio.RATE,0,'NONE',''))
            stream.writeframes(bytes(b^128 for b in data))
        return out.getvalue()
    if kind=='project':
        return json.dumps(q,sort_keys=True,separators=(',',':')).encode()
    raise ValueError('Unknown export')


def volume(image):
    rows = disk.tree(image)
    try:
        files = disk.catalog(image)
    except ValueError:
        files = None
    entry = rows.get('BOOT.EXE')
    segments = []
    if entry:
        exe = disk.contents(image,entry['clusters'],entry['bytes'])
        segments = boot.inspect_exe(exe)['segments']
    return rows,files,segments


def edit(image, files, action, name, data):
    checked(files is not None,'Editing requires a flat SDK image')
    result = bytearray(image)
    if action=='boot':
        boot.inspect_exe(data)
        end = disk.first_resource(len(data))
        checked(all(e.cluster >= end for e in files.values() if e.slot),
                'Larger boot file would overlap resources. Build a new disk instead.')
        end = max(end, disk.first_resource(files['BOOT.EXE'].size))
        area = disk.cluster_offset(end)-disk.BOOT
        result[disk.BOOT:disk.BOOT+area]=bytes(area)
        for i in range(3,end):
            disk.LINK.pack_into(result,disk.SECTOR+i*2,0)
        disk.Entry('BOOT.EXE',0,3,len(data)).write(result,data)
    elif action=='add':
        name = disk.resource_name(name)
        checked(name not in files,'Name already in use')
        furydisk.allocate(files,name,len(data)).write(result,data)
    else:
        raise ValueError('Unknown disk edit')
    disk.catalog(result)
    return result


class Session:
    def __init__(self, root, debugger):
        self.root = root
        self.debugger = debugger
        self.task = self.image = self.source = None
        self.symbols = {}

    def stop(self):
        if self.task:
            self.task.stdin.close()
            self.task.wait()
            self.task.stdout.close()
            self.task = None

    def mount(self, path):
        checked(path.stat().st_size==33554432,'Choose a 32 MiB FuryDisk')
        image = path.read_bytes()
        rows,files,segments = volume(image)
        self.stop()
        self.source,self.image,self.rows,self.files = path,image,rows,files
        self.symbols = {}
        return dict(name=path.name,rows=list(rows.values()),editable=files is not None,
                    segments=segments,capacity={k:n for k,(_,n) in regions.items() if k!='ROM'})

    def query(self, command):
        self.task.stdin.write(command+'\n')
        self.task.stdin.flush()
        line = self.task.stdout.readline()
        if not line.startswith('{'):
            self.stop()
            raise ValueError(line.strip() or 'Debugger stopped. Reset the session.')
        return json.loads(line)

    def debug(self,q):
        checked(self.source is not None,'Open a disk first')
        op = q['command']
        if op=='reset':
            self.stop()
        if not self.task:
            checked(self.source.stat().st_size==len(self.image) and self.source.read_bytes()==self.image,
                    'Disk changed. Open it again before debugging.')
            self.task = subprocess.Popen([self.debugger,self.root/'furyos.bin','--disk',self.source],
                text=True,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
        ticks,core,addr = int(q['ticks']),int(q['core']),int(q['addr'])
        checked(0<ticks<=100000000 and core in (0,1),'Choose 1 to 100 million ticks and core 0 or 1.')
        checked(any(start<=addr<=start+size-128 for start,size in regions.values()),
                'Choose 128 bytes in a single memory region outside I/O.')
        target = q['target']
        if op=='until':
            pc = self.symbols[target] if target in self.symbols else int(target,16)
            checked(pc%2==0 and (0<=pc<262144 or 0xf00000<=pc<0xf08000),'Choose an even PRAM or ROM address')
            result = self.query(f'until {core} {pc} {ticks}')
        elif op=='step':
            result = self.query(f'step {core} {ticks}')
        elif op in ('profile','run'):
            result = self.query(f'{op} {ticks}')
        else:
            checked(op in ('reset','state'),'Unknown debugger action')
        state = result if op in ('run','step','until') else self.query('state')
        if op=='profile':
            state['profile']=result
        state['memory']=self.query(f'peek {addr} 128')
        state['ops']=list(ops)
        return state

    def request(self, q):
        action = q['action']
        source = Path(q['input']) if 'input' in q else None
        output = Path(q['output']) if 'output' in q else None
        if source:
            checked(source.is_file() and source.stat().st_size<=33554432,'Choose a file of at most 32 MiB')
        if action=='demo':
            base = self.root
            pal = prism.read_palette(base/'sea.pal')
            demo = self.mount(base/'Tidepool.f32')
            symbols = self.request(dict(action='symbols',input=str(base/'tide.map')))
            return dict(paintColors=prism.read_palette(base/'paint.pal'),image=artwork(base/'sunset.bmp',pal),sprite=artwork(base/'boat.bmp',pal),
                        tiles=artwork(base/'foam.bmp',pal),pcm=list(clovertracker.load_sample(base/'pluck.wav')),
                        disk=demo,symbols=symbols)
        if action=='painting':
            image = source.read_bytes()
            files = disk.tree(image)
            def read(name,size):
                entry = files.get(name)
                checked(entry and entry['bytes']==size and not entry['flags']&1,
                        f'Expected a PrismPaint disk with {name}')
                return disk.contents(image,entry['clusters'],size)
            pal = read('ART.PAL',512)
            w,h = 320,200  # Disks made before variable-size canvases.
            if 'CANVAS.INF' in files:
                magic,w,h = PAINT_INFO.unpack(read('CANVAS.INF',PAINT_INFO.size))
                checked(magic == b'PP01','Unknown PrismPaint canvas format')
            name,size = paint_surface(w,h)
            result = dict(width=w,height=h,pixels=list(read(name,size)[:w*h]),
                          palette=[int.from_bytes(pal[i:i+2],'little') for i in range(0,512,2)])
            if q.get('suite'):
                art = read('FRAMES.ART',1024)
                scene = read('SCENE.MAP',576)
                cells = [int.from_bytes(scene[i:i+4],'little') for i in range(0,576,4)]
                checked(max(cells)<4,'Expected four tiles without flags')
                result.update(frames=[list(art[i:i+256]) for i in range(0,1024,256)],
                              cells=cells,lut=list(read('MIX.LUT',65536)))
            return result
        if action=='export' and q['kind']=='paintdisk':
            image,files = disk.read_disk(self.root/'PrismPaint.f32')
            data = q['data']
            w,h = data.get('width',320),data.get('height',200)
            name,size = paint_surface(w,h)
            pixels = assets('image',data)
            checked(len(pixels)==w*h,'Pixel count does not match canvas dimensions')
            files[name].write(image,pixels.ljust(size,b'\0'))
            files['CANVAS.INF'].write(image,PAINT_INFO.pack(b'PP01',w,h))
            files['ART.PAL'].write(image,assets('palette',data))
            if 'frames' in data:
                frames,cells = data['frames'],data['cells']
                checked(len(frames)==4 and all(len(f)==256 for f in frames),'Use four 16 by 16 frames')
                checked(len(cells)==144 and all(0<=i<4 for i in cells),'Use tile indices 0 to 3')
                files['FRAMES.ART'].write(image,b''.join(bytes(f) for f in frames))
                files['SCENE.MAP'].write(image,b''.join(i.to_bytes(4,'little') for i in cells))
                files['MIX.LUT'].write(image,assets('lut',dict(values=data['lut'])))
            return publish(output,image)
        if action=='verify':
            checked(self.source.stat().st_size==len(self.image) and self.source.read_bytes()==self.image,
                    'Disk contents have changed. Reopen it to verify the new contents.')
            volume(self.image)
            return True
        if action=='openDisk':
            return self.mount(source)
        if action=='extract':
            row = self.rows[q['name']]
            checked(not row['flags']&1,'Select a file')
            return publish(output,disk.contents(self.image,row['clusters'],row['bytes']))
        if action in ('add','boot'):
            return publish(output,edit(self.image,self.files,action,q.get('name'),source.read_bytes()))
        if action=='symbols':
            names = {}
            checked(source.stat().st_size<=1048576,'Symbol map too large')
            for line in source.read_text().splitlines():
                value,name = line.split()
                checked(name not in names,'Duplicate symbol')
                names[name]=int(value,16)
            self.symbols=names
            return names
        if action=='debug':
            return self.debug(q)
        if action=='project':
            return json.loads(source.read_bytes())
        if action=='palette':
            colors = prism.read_palette(source)
            checked(len(colors)==256,'Choose a 512-byte RGB565 palette.')
            return colors
        if action=='image':
            return artwork(source,q.get('palette'),q.get('locks'))
        if action=='pcm':
            data = source.read_bytes() if source.suffix.lower()=='.pcm' else clovertracker.load_sample(source,q.get('take'))
            checked(0<len(data)<=furyaudio.ARAM,'Choose a nonempty clip that fits ARAM.')
            return list(data)
        if action=='lut':
            raw = source.read_bytes()
            checked(len(raw)==65536,'Choose a 65,536-byte LUT.')
            return list(raw)
        if action=='generate':
            return list(furylut.table(q['op'],q.get('colors'),Fraction(q['alpha'],100),q.get('key')))
        if action=='export':
            return publish(output,assets(q['kind'],q['data']))
        raise ValueError('Unknown Studio operation')


if __name__=='__main__':
    session=Session(Path(sys.argv[1]),Path(sys.argv[2]))
    try:
        for line in sys.stdin:
            try:
                result={'value':session.request(json.loads(line))}
            except Exception as error:
                result={'error':str(error) or 'Invalid input'}
            print(json.dumps(result,separators=(',',':')),flush=True)
    finally:
        session.stop()
