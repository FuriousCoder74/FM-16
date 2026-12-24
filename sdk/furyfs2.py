"""Canonical HD-256 media. All host edits produce a separate checked image."""
from pathlib import Path
import disk as floppy
import io
import os
import re
import struct
import tempfile

from disk import LINK, RECORD, END, resource_name

SIZE = 256 << 20
CLUSTER = 8192
LIMIT = 32761
HEADER = struct.pack('<8sHHIHHI', b'FURYFS2', 2, 512, 524288, 16, 2, 1)
HEADER += struct.pack('<IIII', 128, 144, 32759, 0)


def label(text):
    name = text.upper()
    if (not text.isascii() or not re.fullmatch('[A-Z][A-Z0-9_-]{0,11}', name)
            or name in ('DISK','LINK1','LINK2','LINK3','LINK4','SYS','BOOT','SAVE','HOME')):
        raise ValueError('invalid or reserved volume name')
    return name.encode().ljust(12, b'\0')


def offset(cluster):
    return 144*512 + (cluster-2)*CLUSTER


def tree(data, details=False):
    if len(data)!=SIZE or data[:40]!=HEADER or any(data[56:512]) or any(data[129*512:144*512]):
        raise ValueError('bad FuryFS2 geometry or reserved bytes')
    field = data[40:52]
    if label(field.rstrip(b'\0').decode('ascii'))!=field:
        raise ValueError('invalid volume label')
    fat = struct.unpack_from('<32768H', data, 512)
    if fat[:2]!=(65534,65534) or any(fat[LIMIT:]):
        raise ValueError('bad reserved FAT entries')
    used = set()
    def chain(c):
        blocks = []
        while c!=END:
            if not 2<=c<LIMIT or c in used:
                raise ValueError('invalid, shared or cyclic chain')
            blocks.append(c)
            used.add(c)
            c=fat[c]
        if not blocks:
            raise ValueError('empty chain')
        return blocks

    rows = {}
    root = chain(2)
    pending = [('', root, None)]
    while pending:
        prefix, blocks, parent = pending.pop()
        for c in blocks:
            for pos in range(offset(c),offset(c)+CLUSTER,32):
                raw=data[pos:pos+32]
                name,flags,pad,head,size=RECORD.unpack(raw)
                if flags&~7 or pad or any(raw[24:]):
                    raise ValueError('invalid record')
                if parent and pos==offset(blocks[0]):
                    if (name,flags,head,size)!=(b'..'.ljust(12,b'\0'),1,parent,CLUSTER):
                        raise ValueError('bad parent link')
                    continue
                if not any(raw):
                    continue
                component=name.rstrip(b'\0').decode('ascii')
                path=prefix+component
                if resource_name(component)!=component or path in rows or len(path)>127:
                    raise ValueError('invalid or duplicate name')
                children=chain(head)
                if flags&1:
                    if size!=CLUSTER:
                        raise ValueError('invalid directory length')
                    pending.append((path+'/',children,blocks[0]))
                elif not size or (size+CLUSTER-1)//CLUSTER!=len(children):
                    raise ValueError('invalid file length')
                rows[path]=dict(name=path,flags=flags,bytes=size,clusters=children,
                                timestamp=int.from_bytes(raw[20:24],'little'))
                if details:
                    rows[path]['pos']=pos
    if any(fat[c] and c not in used for c in range(2,LIMIT)):
        raise ValueError('lost cluster')
    return (rows,root) if details else rows


def contents(data,row):
    return b''.join(data[offset(c):offset(c)+CLUSTER] for c in row['clusters'])[:row['bytes']]


def publish(output, populate, size=SIZE, check=tree):
    import mmap
    with tempfile.NamedTemporaryFile(dir=output.parent,delete=False) as f:
        tmp=Path(f.name)
    try:
        with tmp.open('r+b') as f:
            f.truncate(size)
            with mmap.mmap(f.fileno(), size) as data:
                populate(data)
                check(data)
                data.flush()
            os.fsync(f.fileno())
        os.link(tmp,output)  # exclusive publication, including dangling symlinks
    finally:
        tmp.unlink()


def create(output,name,serial=1):
    if not 1<=serial<=0xffffffff:
        raise ValueError('invalid serial')
    def format_hd(data):
        data[:56]=HEADER+label(name)+struct.pack('<I',serial)
        data[512:518]=struct.pack('<3H',65534,65534,END)
    publish(output,format_hd)


def edit(source,args,payload=None,metadata=None):
    hd=len(source)==SIZE
    check=tree if hd else floppy.tree
    address=offset if hd else floppy.cluster_offset
    cluster=CLUSTER if hd else floppy.CLUSTER
    limit=LIMIT if hd else floppy.CLUSTER_LIMIT
    minimum=3 if hd else floppy.FIRST_RESOURCE
    rows,root=check(source,True)
    def populate(data):
        for i in range(0,len(source),1<<20):
            part=source[i:i+(1<<20)]
            if part.count(0)!=len(part):
                data[i:i+len(part)]=part
        if args.command=='label':
            if not hd:
                raise ValueError('F32 labels last only for the FuryOS session')
            data[40:52]=label(args.name)
            return
        path=args.name.upper()
        parent,sep,base=path.rpartition('/')
        if not args.name.isascii() or (sep and not parent) or len(path)>127:
            raise ValueError('bad path')
        name=resource_name(base).encode()
        blocks=root
        if parent:
            folder=rows.get(parent)
            if not folder or not folder['flags']&1 or folder['flags']&2:
                raise ValueError('missing or read-only directory')
            blocks=folder['clusters']
        old=rows.get(path)
        if not hd and (path=='BOOT.EXE' or (old and min(old['clusters'])<minimum)):
            raise ValueError('protected F32 boot area')
        if args.command in ('rename','delete','replace'):
            if not old or old['flags']&2:
                raise ValueError('missing or read-only file')
            pos=old['pos']
            if args.command=='rename':
                new=resource_name(args.new)
                if (parent+sep+new) in rows:
                    raise ValueError('name exists')
                data[pos:pos+12]=new.encode().ljust(12,b'\0')
                return
            if old['flags']&1:
                raise ValueError('expected file')
            data[pos:pos+32]=bytes(32)
            for c in old['clusters']:
                LINK.pack_into(data,512+2*c,0)
            if args.command=='delete':
                return
        elif old:
            raise ValueError('name exists')
        free=iter(c for c in range(minimum,limit) if not LINK.unpack_from(data,512+c*2)[0])
        def allocate():
            c=next(free,None)
            if not c:
                raise ValueError('disk full')
            LINK.pack_into(data,512+2*c,END)
            data[address(c):address(c)+cluster]=bytes(cluster)
            return c
        pos=next((p for c in blocks for p in range(address(c),address(c)+cluster,32) if not data[p]),None)
        if pos is None:
            c=allocate()
            LINK.pack_into(data,512+2*blocks[-1],c)
            pos=address(c)
        first=allocate()
        directory=args.command=='mkdir'
        if directory:
            RECORD.pack_into(data,address(first),b'..',1,0,blocks[0],cluster)
            size=cluster
        else:
            size=len(payload) if payload is not None else args.file.stat().st_size
            if not 0<size<=len(source) or (payload is None and not args.file.is_file()):
                raise ValueError('invalid input file')
            with (io.BytesIO(payload) if payload is not None else args.file.open('rb')) as f:
                c=first
                for i in range(0,size,cluster):
                    if i:
                        n=allocate()
                        LINK.pack_into(data,512+2*c,n)
                        c=n
                    part=f.read(min(cluster,size-i))
                    data[address(c):address(c)+min(cluster,size-i)]=part
        flags=metadata['flags'] if metadata else int(directory)
        RECORD.pack_into(data,pos,name,flags,0,first,size)
        if metadata:
            struct.pack_into('<I',data,pos+20,metadata['timestamp'])
    publish(args.output,populate,len(source),check)
