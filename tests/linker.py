"""Cross-module code and data references, through ROM loading and CALL/RET."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

SDK = Path(__file__).resolve().parents[1] / 'sdk'
sys.path.insert(0, str(SDK))
from furyld import link
from objects import load
from boot import pack
from furyasm import assemble

EMULATOR = sys.argv.pop(1)
MAIN = """
.global start
.extern compute, number
start:
ldi r4,number&65535
ldi r5,number>>16
call compute
local: halt
.section DRAM
.byte 0
"""
OTHER = """
.global compute, number
.extern start
compute:
ld r0,[r4]
jmp local
halt
local:
inc r0
ret
.word start,number&0xffff,number>>16
.section DRAM
number: .word 0x600c
"""


class Linking(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)
        self.a = self.module('a', MAIN)
        self.b = self.module('b', OTHER)

    def module(self, name, text):
        source = self.folder / (name+'.asm')
        source.write_text(text)
        obj = source.with_suffix('.fmo')
        subprocess.run([sys.executable, SDK/'furyasm.py', '-c', source, obj], check=True)
        return obj

    def test_native(self):
        exe = self.folder / 'prog.exe'
        disk = self.folder / 'test.f32'
        subprocess.run([sys.executable, SDK/'furyld.py', self.a, self.b, '--entry', 'start',
                        '-o', exe], check=True)
        self.assertEqual(link([self.a,self.b])[0], exe.read_bytes())
        self.assertIn('100002 NUMBER', exe.with_suffix('.map').read_text())
        self.assertEqual(exe.read_bytes()[1024:1028], bytes.fromhex('0000 0c60'))
        subprocess.run([sys.executable, SDK/'disk.py', '--exe', exe, disk], check=True)
        result = subprocess.check_output([EMULATOR, 'furyos.bin', '48000000', '--disk', disk], text=True)
        self.assertIn('fault 0 regs 600d ', result)
        self.assertEqual(self.module('z', MAIN).read_bytes(), self.a.read_bytes())

    def test_far_call(self):
        main = MAIN.replace('call compute', 'ldi r2,compute&65535\nldi r3,compute>>16\ncallr [r2]')
        # An intervening module puts COMPUTE beyond PC16 reach.
        pad = self.module('pad', '.string "' + 'x'*65536 + '"\n')
        with self.assertRaisesRegex(ValueError, 'branch out of range'):
            link([self.a, pad, self.b], version=2)
        far = self.module('far', main)
        exe = self.folder / 'large.exe'
        subprocess.run([sys.executable, SDK/'furyld.py', far, pad, self.b, '--exe-version', '2',
                        '--entry', 'start', '-o', exe], check=True)
        disk = self.folder / 'large.f32'
        subprocess.run([sys.executable, SDK/'disk.py', '--exe', exe, disk], check=True)
        result = subprocess.check_output([EMULATOR, 'furyos.bin', '60000000', '--disk', disk], text=True)
        self.assertIn('fault 0 regs 600d ', result)

    def test_diagnostic_equivalence(self):
        source = SDK.parent / 'demos/diagnostic.asm'
        obj = self.module('diag', source.read_text())
        self.assertEqual(link([obj])[0], pack(assemble(source)[0]))

    def test_reject(self):
        for paths in ([self.a], [self.a,self.b,self.b], [self.b,self.a]):
            with self.assertRaises(ValueError):
                link(paths, 'start')
        for code in ('call number', 'ldi r0,number', 'jmp odd\n.byte 0\nodd: .byte 0'):
            with self.assertRaises(ValueError):
                link([self.module('bad', MAIN.replace('call compute', code)), self.b])
        original = json.loads(self.a.read_bytes())
        for key, value in [('version', 2), ('labels', {'START':['PRAM',1000]}),
                           ('sections', {'ROM':'0000'}), ('imports', ['???']),
                           ('relocations', [['PRAM',0,'PC16','START']]),
                           ('relocations', original['relocations']*2)]:
            self.a.write_text(json.dumps({**original, key:value}))
            with self.assertRaises(ValueError):
                load(self.a)


if __name__ == '__main__':
    unittest.main()
