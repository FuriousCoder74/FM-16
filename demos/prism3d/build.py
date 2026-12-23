"""Build a standalone disk with the stock SDK and Python standard library."""
from pathlib import Path
import argparse
import hashlib
import json
import sys
import assets

here=Path(__file__).resolve().parent
root=here.parents[1]
lib=root/"sdk/prism3d"
parser=argparse.ArgumentParser()
parser.add_argument("--output",type=Path,default=root/"build")
parser.add_argument("--single",action="store_true")
options=parser.parse_args()
out=options.output.resolve()/("prism3d-single" if options.single else "prism3d")
out.mkdir(parents=True,exist_ok=True)
sys.path[:0]=[str(root/"sdk"),str(lib)]
import boot, disk, furyasm, generate

generate.generate(out)
art,tags=assets.art()
dust,lab,waves=assets.fields()
resources=[
    ("ATLAS.IMG",35,art),("DUST.IMG",36,dust),("RELIEF.IMG",37,lab),
    ("WAVES.IMG",38,waves),("TUNE.SEQ",48,assets.score()),
    ("LIGHT.LUT",50,bytes(assets.light(s,d) for s in range(256) for d in range(256))),
    ("MEAN.LUT",50,bytes((s+d+1)//2 for s in range(256) for d in range(256)))]
# Only the two synchronized LUT loads may alias one another.
banks=[bank for _,bank,_ in resources if bank!=50]
assert len(banks)==len(set(banks)) and set(banks)=={35,36,37,38,48}
assert [n for n,b,_ in resources if b==50]==["LIGHT.LUT","MEAN.LUT"]
raw=[]
for name,bank,data in resources:
    path=out/name
    path.write_bytes(data+bytes(-len(data)%512))
    raw.append(f"{name}={path}")
# Ask the canonical allocator for addresses, then verify the final layout.
catalog=disk.catalog(disk.build(boot.pack_segments([("PRAM",0,bytes(512))]),[],set(),raw))
manifest={}
source=[".section PRAM",f".equ SOLO,{int(options.single)}",f'.include "{lib.as_posix()}/layout.asm"']
for name,bank,data in resources:
    entry=catalog[name]
    assert entry.size<=65536 and entry.start%512==0
    key=name.split(".")[0]
    manifest[name]=dict(lba=entry.start//512,sectors=entry.size//512,length=len(data),
                        target=bank<<16,alignment=65536,sha256=hashlib.sha256(data).hexdigest())
    source.extend([f".equ {key}_LBA,{entry.start//512}",f".equ {key}_SIZE,{entry.size//512}",
                   f".equ {key}_BANK,{bank}"])
for folder,files in [(here,["main","scenes"]),(lib,["math","geometry","raster","floor"])]:
    source.extend(f'.include "{folder.as_posix()}/{f}.asm"' for f in files)
source.extend(['.include "kernels.inc"',tags,*assets.models()])
for name,colors in (("aurora",(assets.aurora(i%160) for i in range(320))),("inks",assets.palette()),("rainbow",(assets.spectrum(i/256) for i in range(256)))):
    source.append(f"{name}:\n.word "+",".join(map(str,colors)))
path=out/"show.asm"
path.write_text("\n".join(source)+"\n")
sections,syms=furyasm.assemble(path)
code=sections["PRAM"]
exe=boot.pack_segments([("PRAM",0,code)])
image=disk.build(exe,[],set(),raw)
assert len(image)==33554432 and len(exe)<=127*512
assert all(disk.catalog(image)[name].start==catalog[name].start for name in manifest)
(out/"BOOT.EXE").write_bytes(exe)
(out/"symbols.json").write_text(json.dumps(syms,indent=2))
(out/"manifest.json").write_text(json.dumps(manifest,indent=2))
(out.parent/("Prism3D-single.f32" if options.single else "Prism3D.f32")).write_bytes(image)
print("PRAM",len(code),"boot sectors",len(exe)//512,"disk SHA256",hashlib.sha256(image).hexdigest())
