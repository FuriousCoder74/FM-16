import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'sdk'))
from furyasm import *
for code,(name,f) in enumerate(ops.items()):
    for mode in range(1+(f in ('math','mem'))):
        asm,n=decode(code<<10|mode,3,0)
        assert asm.split()[0].split('.')[0]==name
        assert n==1+(f in ('imm','cas','rel','signal','trap','mask') or f=='mem' and mode==1)
for op,args in [('LD',['R1','[R3]']),('INT',['240']),('JMP',['1']),('JMP',['0x20000']),('LDI',['R16','1'])]:
    try:encode(op,args,0,lambda x:int(x,0))
    except ValueError:continue
    raise AssertionError(op)
