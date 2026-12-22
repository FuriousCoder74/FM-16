"""Cross-compile, repack and boot both languages through the public SDK."""
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SDK = ROOT/'sdk'
sys.path.insert(0,str(SDK))
import boot
import disk
from furyasm import assemble

machine,clang = sys.argv[1:]


def check(driver,source,opt):
    cmd = [sys.executable,SDK/driver,source,'--clang',clang,opt,'-o']
    image = tmp/'guest.f32'
    asm = tmp/'guest.asm'
    exe = tmp/'guest.exe'
    for dest in (asm,exe,image):
        subprocess.run(cmd+[dest],check=True)
    payload = exe.read_bytes()
    assert boot.pack(assemble(asm)[0])==payload
    assert disk.build(payload,[],set())==image.read_bytes()
    if source.suffix=='.cpp':
        for opcode in ('send r0','recv r0','coreid r0','CORE_CTL-MODEL'):
            assert opcode in asm.read_text()
    result = subprocess.check_output([machine,'furyos.bin','60000000','--disk',image,
                                      '--require','pram'],text=True)
    assert result.count('fault 0 ')==2 and result.split(' regs ')[1].split()[7]=='600d', result
    assert ' pc f0' in result.splitlines()[1],result


with tempfile.TemporaryDirectory(dir='.') as directory:
    tmp = Path(directory)
    for opt in ('-O0','-O1'):
        check('furycc.py',ROOT/'demos/compiler/hello.c',opt)
        check('furyc++.py',ROOT/'demos/compiler/pipe.cpp',opt)
    # Check every displayed scanline, away from the cursor and disk light.
    bands,frame = tmp/'bands.f32',tmp/'frame.ppm'
    subprocess.run([sys.executable,SDK/'furycc.py','--clang',clang,
                    ROOT/'demos/compiler/bands.c','-o',bands],check=True)
    output = subprocess.check_output([machine,'furyos.bin','110000000','--disk',bands,
                                      '--require','pram','--frame',frame],text=True)
    assert output.count('fault 0 ')==2,output
    pixels = frame.read_bytes().split(b'\n',3)[3]
    for y in range(400):
        for x in range(32,600,7):
            k = ((x//2+y//2)>>3)&31
            pos = (y*640+x)*3
            assert pixels[pos:pos+3]==bytes([k*255//31,(31-k)*2*255//63,k*255//31])
    # Last byte in the static data budget.
    boundary = tmp/'boundary.c'
    boundary.write_text('''#include "fm16.h"
volatile fm_byte bytes[31744];
int main(void) {
    fm_word index = fm_core() + 31743;
    bytes[index] = 241;
    fm_write(0x400, 4);
    return bytes[index] == 241 && bytes[0] == 0 ? 0x600d : 9;
}
''')
    check('furycc.py',boundary,'-O0')
    for bad in ('volatile unsigned char b[31745]; int fm_main(void){return b[0];}',
                'volatile float f; int fm_main(void){return f+7.0f;}',
                'extern int other(void); int fm_main(void){return other();}'):
        boundary.write_text(bad)
        dest = tmp/'rejected.f32'
        proc = subprocess.run([sys.executable,SDK/'furycc.py','--clang',clang,boundary,'-o',dest],
                              capture_output=True,text=True)
        assert proc.returncode and 'error:' in proc.stderr and not dest.exists(),proc
