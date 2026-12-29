#!/usr/bin/env python3
"""Compile one freestanding C or C++ translation unit for Gemini-16."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from compiler.gemini import Module
from furyasm import assemble, regs
from boot import pack, version_option
from disk import build
from outputs import write_output


def main(language=None):
    parser = argparse.ArgumentParser(description=__doc__)
    version_option(parser)
    parser.add_argument('source',type=Path)
    parser.add_argument('-o',required=True,type=Path,help='output .asm, .exe or bootable .f32')
    parser.add_argument('-O',choices=['0','1'],default='1')
    parser.add_argument('--clang',default=os.environ.get('CLANG','clang'))
    args = parser.parse_args()
    lang = language or ('c' if args.source.suffix=='.c' else 'c++')
    include = Path(__file__).resolve().parent/'compiler'
    try:
        ext = args.o.suffix.lower()
        if ext not in ('.asm','.exe','.f32'):
            raise ValueError('choose .asm, .exe or .f32')
        cmd = [args.clang,'-target','msp430-none-elf','-x',lang,
               '-std=c17' if lang=='c' else '-std=c++17','-ffreestanding','-nostdinc',
               '-fno-exceptions','-fno-rtti','-fno-builtin','-fno-discard-value-names',
               '-fno-vectorize','-fno-slp-vectorize','-fno-unroll-loops','-O'+args.O,
               '-I',include,'-S','-emit-llvm',args.source.resolve(),'-o','-']
        with tempfile.TemporaryDirectory() as temp:
            header = Path(temp)/'fm_registers.h'
            header.write_text(''.join(f'#define FM_{name} {address-regs["MODEL"]}u\n'
                                      for name,address in regs.items()
                                      if regs['MODEL']<=address<regs['MODEL']+1536))
            cmd[1:1] = ['-I',temp]
            ir = subprocess.run(cmd,stdout=subprocess.PIPE,text=True,check=True).stdout
            asm = Module(ir).emit()
            path = Path(temp)/'guest.asm'
            path.write_text(asm)
            sections,_ = assemble(path)
            exe = pack(sections, version=args.exe_version)
        inputs = {args.source.resolve(),(include/'fm16.h').resolve()}
        data = asm.encode() if ext=='.asm' else exe if ext=='.exe' else build(exe,[],inputs)
        write_output(args.o,data,inputs)
    except subprocess.CalledProcessError:
        sys.exit(1)
    except (OSError,ValueError,SyntaxError,KeyError,IndexError) as e:
        parser.error(str(e))


if __name__=='__main__':
    main()
