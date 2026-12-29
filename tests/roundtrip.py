"""Exhaustive first words, edge extensions and mixed code/data via the public tools."""
from pathlib import Path
from struct import pack
import subprocess
import sys
import tempfile
import unittest

SDK = Path(__file__).resolve().parents[1] / 'sdk'
sys.path.insert(0, str(SDK))
from furyasm import assemble, decode, disassemble, ops


def legal_words():
    # Generate operands from each registered form independently of the decoder.
    for opcode, (name, form) in enumerate(ops.items()):
        for a in range(16) if form in ('reg','rr','math','imm','mem','cas') else (0,):
            b_values = {'rr': range(16), 'math': range(16), 'signal': range(2),
                        'ptr': range(0,16,2), 'cas': range(0,16,2), 'mem': range(0,16,2)}
            for b in b_values.get(form, (0,)):
                for mode in range(2 if form in ('math','mem') else 1):
                    count = 1 + int(form in ('imm','rel','trap','mask','signal','cas')
                                    or (form == 'mem' and mode == 1))
                    yield opcode << 10 | a << 6 | b << 2 | mode, (name, count)


class RoundTrip(unittest.TestCase):
    def test_first_words(self):
        legal = dict(legal_words())
        binary = bytearray()
        for word in range(65536):
            if word not in legal:
                with self.assertRaises(ValueError):
                    decode(word, 3, 0)
                continue
            name, count = legal[word]
            line, length = decode(word, 3, len(binary))
            self.assertEqual((line.split()[0].split('.')[0], length), (name, count))
            binary.extend(pack('<H', word))
            if length == 2:
                binary.extend(pack('<H', 3))
                with self.assertRaises(ValueError):
                    list(disassemble(pack('<H', word), strict=True))
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / 'all.asm'
            path.write_text('\n'.join(line for _, line in disassemble(binary, strict=True)))
            self.assertEqual(assemble(path)[0]['PRAM'], binary)

    def test_edges(self):
        for op, ext in [('INT',240), ('CAS',16), ('JMP',0x8000)]:
            with self.assertRaises(ValueError):
                decode(list(ops).index(op) << 10, ext, 0)
        for ext in (0x8000, 0x7fff):
            decode(list(ops).index('JMP') << 10, ext, 0x10000)
        with self.assertRaises(ValueError):
            list(disassemble(b'x', strict=True))

    def test_pack_rows(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / 'rows.asm'
            path.write_text('.packrows 3\nrows:\n.word 1,2,3,4,5,6,7,8,1,2,3,4\n')
            self.assertEqual(assemble(path)[0]['PRAM'], bytes([0,8,0])+pack('<8H',*range(1,9)))
            for count in (1,4,0):
                path.write_text(f'.packrows {count}\nrows:\n.word 1,2,3,4,5,6,7,8\n')
                with self.assertRaises(ValueError):
                    assemble(path)

    def test_cli(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / 'src.asm'
            blob = path.with_suffix('.raw')
            out = path.with_suffix('.bin')
            blob.write_bytes(bytes.fromhex('ffff 0008 23'))
            for base, raw in ((0, blob.read_bytes()), (0xf00000, Path('furyos.bin').read_bytes())):
                blob.write_bytes(raw)
                command = [sys.executable, SDK / 'furydis.py', blob, hex(base), '--source']
                path.write_bytes(subprocess.check_output(command))
                subprocess.run([sys.executable, SDK / 'furyasm.py', path, out], check=True)
                self.assertEqual(out.read_bytes(), raw)
            path.write_text('.incbin "src.raw"\n')
            self.assertEqual(assemble(path)[0]['PRAM'], blob.read_bytes())
            result = subprocess.run([sys.executable, SDK / 'furyasm.py', path, blob], capture_output=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(blob.read_bytes(), raw)


if __name__ == '__main__':
    unittest.main()
