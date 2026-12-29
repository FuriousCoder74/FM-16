"""Cross-compile, repack and boot both languages through the public SDK."""
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SDK = ROOT/'sdk'
sys.path[:0] = [str(SDK),str(SDK/'compiler')]
import boot
import disk
import gemini
from furyasm import assemble

machine,clang = sys.argv[1:]


def check_integer(bits):
    # Feed the backend IR directly: the widths Clang chooses vary by release.
    t = f'i{bits}'
    mask = (1 << bits) - 1
    sign = 1 << (bits-1)
    size = (bits+7)//8
    align = 1 if size==1 else 2
    unit = f'i{size*8}'
    ir = f"""@cells = global [3 x {t}] [{t} 1, {t} -1, {t} 2], align {align}
define {t} @wrap({t} %x) {{
entry:
  %y = add {t} %x, 1
  ret {t} %y
}}
define i16 @fm_main() {{
entry:
  %mid = getelementptr {t}, ptr @cells, i16 1
  %end = getelementptr {t}, ptr %mid, i16 1
  %raw = load {unit}, ptr %mid, align {align}
  store {unit} -1, ptr %mid, align {align}
  %max = load {t}, ptr %mid, align {align}
  %zero = call {t} @wrap({t} %max)
  %min = trunc i32 {sign*3} to {t}
  %diff = sub {t} %zero, 1
  %prod = mul {t} %diff, %diff
  %left = shl {t} %min, 1
  %right = lshr {t} %min, 1
  %signed = ashr {t} %min, 1
  %quot = sdiv {t} %min, 2
  %rem = srem {t} %max, 2
  %unsigned = udiv {t} %max, 2
  %negative = icmp slt {t} %min, 0
  %greater = icmp ugt {t} %min, 1
  %same = icmp eq {t} %max, -1
  %wide = sext {t} %min to i32
  %positive = zext {t} -1 to i16
  %narrow = trunc {t} %max to i1
  br i1 %negative, label %yes, label %no
yes:
  br label %join
no:
  br label %join
join:
  %phi = phi {t} [ -1, %yes ], [ 0, %no ]
  %selected = select i1 %greater, {t} %phi, {t} 0
  store {t} %selected, ptr %mid, align {align}
  %stored = load {unit}, ptr %mid, align {align}
  %guard = load {t}, ptr %end, align {align}
  %back = getelementptr {t}, ptr %mid, {t} %phi
  %first = load {t}, ptr %back, align {align}
"""
    checks = [
        (unit,'raw',mask), (t,'zero',0), (t,'min',sign), (t,'prod',1),
        (t,'left',0), (t,'right',sign//2), (t,'signed',-sign//2),
        (t,'quot',-sign//2), (t,'rem',-1), (t,'unsigned',sign-1),
        ('i1','negative',1), ('i1','greater',1), ('i1','same',1),
        ('i32','wide',-sign), ('i16','positive',mask), ('i1','narrow',1),
        (unit,'stored',mask), (t,'guard',2), (t,'first',1),
    ]
    if bits==7:
        # Clang 22's title-mode lookup in Hostile System's draw().
        ir += """  %switch.cast = trunc i16 5 to i7
  %switch.downshift = lshr i7 -31, %switch.cast
  %switch.masked = trunc i7 %switch.downshift to i1
"""
        checks.extend([('i7','switch.downshift',3), ('i1','switch.masked',1)])
    module = check_ir(t,ir,checks)
    assert module.size(f'[3 x {t}]') == 3*size


def check_pair():
    # A three-byte store must preserve byte four, even though GEP skips it.
    ir = """%record = type { i3, [2 x i7], i12, i15 }
@cells = global [2 x i24] zeroinitializer, align 2
define i16 @fm_main() {
entry:
  %pad = getelementptr i8, ptr @cells, i16 3
  %next = getelementptr i24, ptr @cells, i16 1
  store i8 45, ptr %pad, align 1
  store i24 -1, ptr @cells, align 2
  %value = load i24, ptr @cells, align 2
  %sum = add i24 %value, 1
  %narrow = trunc i24 %value to i17
  %signed = sext i17 %narrow to i31
  %wide = sext i31 %signed to i32
  %unsigned = zext i17 %narrow to i32
  %guard = load i8, ptr %pad, align 1
  %distance = ptrtoint ptr %next to i16
  %base = ptrtoint ptr @cells to i16
  %stride = sub i16 %distance, %base
"""
    module = check_ir('pair',ir,[('i24','sum',0), ('i32','wide',-1),
                                 ('i32','unsigned',131071), ('i8','guard',45),
                                 ('i16','stride',4)])
    assert module.layout('%record')==(8,[0,1,4,6])


def check_ir(case,ir,checks):
    # Report the first failed check in R7 instead of matching assembly text.
    for i,(ty,name,value) in enumerate(checks,1):
        ir += f"""  %ok{i} = icmp eq {ty} %{name}, {value}
  br i1 %ok{i}, label %next{i}, label %fail{i}
fail{i}:
  ret i16 {i}
next{i}:
"""
    ir += '  ret i16 24589\n}\n'
    module = gemini.Module(ir)
    asm = tmp/'width.asm'
    asm.write_text(module.emit())
    image = tmp/'width.f32'
    image.write_bytes(disk.build(boot.pack(assemble(asm)[0]),[],set()))
    result = subprocess.check_output([machine,'furyos.bin','60000000','--disk',image,
                                      '--require','pram'],text=True)
    assert result.count('fault 0 ')==2, result
    code = int(result.split(' regs ')[1].split()[7],16)
    assert code==0x600d, (case,checks[code-1] if 1<=code<=len(checks) else code,result)
    return module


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
    for bits in (3,7,12,15):
        check_integer(bits)
    check_pair()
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
    v2 = tmp/'v2.f32'
    subprocess.run([sys.executable,SDK/'furycc.py','--clang',clang,boundary,
                    '-O0','--exe-version','2','-o',v2],check=True)
    assert disk.inspect_disk(v2)['version']==2
    output = subprocess.check_output([machine,'furyos.bin','60000000','--disk',v2,
                                      '--require','pram'],text=True)
    assert output.count('fault 0 ')==2 and output.split(' regs ')[1].split()[7]=='600d',output
    for bad in ('volatile unsigned char b[31745]; int fm_main(void){return b[0];}',
                'volatile float f; int fm_main(void){return f+7.0f;}',
                'extern int other(void); int fm_main(void){return other();}'):
        boundary.write_text(bad)
        dest = tmp/'rejected.f32'
        proc = subprocess.run([sys.executable,SDK/'furycc.py','--clang',clang,boundary,'-o',dest],
                              capture_output=True,text=True)
        assert proc.returncode and 'error:' in proc.stderr and not dest.exists(),proc
