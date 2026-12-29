"""Exercise the CLI and boot its maximum-sized output through the real ROM."""
from sdk_cli import cli
import filecmp
import json
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'sdk'))
from boot import inspect_exe, pack, pack_segments
import disk
import studio
from disk import inspect_disk

EMULATOR = sys.argv.pop(1)
DIAGNOSTIC = ROOT / 'demos/diagnostic.asm'


class Packaging(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)
        self.exe = self.folder / 'BOOT.EXE'
        self.disk = self.folder / 'test.f32'

    def test_compatible(self):
        cli('furypack.py', 'pack', DIAGNOSTIC, self.exe)
        cli('disk.py', '--exe', self.exe, self.disk)
        self.assertTrue(filecmp.cmp(self.disk, 'Diagnostics.f32', shallow=False))
        self.assertEqual(inspect_disk(self.disk), inspect_exe(self.exe.read_bytes()))
        for path in ('Orbit.f32', 'Indicators.f32'):
            inspect_disk(Path(path))

    def test_maximum_boot(self):
        source = self.folder / 'full.asm'
        source.write_text(f'.include "{DIAGNOSTIC.as_posix()}"\n.org 62464\n' +
                          ''.join(f'.section {bank}\n.byte 7\n'
                                  for bank in ('DRAM', 'VRAM', 'ARAM', 'LUT')))
        cli('furypack.py', 'pack', source, self.exe)
        original = self.exe.read_bytes()
        self.assertEqual(len(original), 65024)
        self.assertEqual(original[-512:], b'\x07' + bytes(511))
        cli('furypack.py', 'pack', source, self.exe)
        self.assertEqual(self.exe.read_bytes(), original)
        cli('disk.py', '--exe', self.exe, self.disk)
        self.assertEqual(self.disk.stat().st_size, 33554432)
        report = cli('furypack.py', 'inspect', '--json', self.exe)
        self.assertEqual(report, cli('furypack.py', 'inspect', '--disk', '--json', self.disk))
        segments = json.loads(report)['segments']
        self.assertEqual([s['address'] for s in segments], [0, 0x100000, 0x200000, 0x300000, 0x320000])
        self.assertEqual([s['file_offset'] for s in segments], [512, 62976, 63488, 64000, 64512])
        output = subprocess.check_output([EMULATOR, 'furyos.bin', '54400000', '--disk', self.disk],
                                         text=True)
        _, primary, worker = output.splitlines()
        for core in (primary, worker):
            self.assertIn(' fault 0 ', core)
        self.assertEqual(primary.split(' regs ')[1].split()[7], '600d')
        self.assertEqual(worker.split(' regs ')[1].split()[0], '0')  # EXIT resets the peer

    def test_v2_allocation(self):
        source = self.folder / 'large.asm'
        source.write_text('halt\n.org 0x10000\n')
        cli('furypack.py', 'pack', source, self.exe, fails=True)
        cli('furypack.py', 'pack', '--exe-version', '2', source, self.exe)
        exe = self.exe.read_bytes()
        self.assertEqual(len(exe), 66048)
        self.assertEqual(inspect_exe(exe)['version'], 2)
        bad = bytearray(exe)
        bad[4] = 1
        with self.assertRaises(ValueError):
            inspect_exe(bad)
        cli('disk.py', '--exe', self.exe, self.disk, '--raw', f'FIRST={source}')
        image, files = disk.read_disk(self.disk)
        self.assertEqual(files['FIRST'].cluster, 36)
        self.assertEqual(disk.report(files)['free_resource_bytes'],
                         (disk.CLUSTER_LIMIT-37)*disk.CLUSTER)
        self.assertEqual(disk.read_boot(self.disk), exe)
        self.assertEqual(len(disk.tree(image)['BOOT.EXE']['clusters']), 33)
        cli('furydisk.py', 'delete', self.disk, 'BOOT.EXE', self.folder/'bad', fails=True)
        added = self.folder/'with-data.f32'
        cli('furydisk.py', 'add', self.disk, 'SECOND', source, added)
        self.assertEqual(disk.read_disk(added)[1]['SECOND'].cluster, 37)
        self.assertEqual(disk.read_boot(added), exe)
        # Studio can shrink, then grow without moving an existing resource.
        small = pack({'PRAM': b'xx'})
        shrunk = studio.edit(image, files, 'boot', None, small)
        self.assertEqual(disk.catalog(shrunk)['FIRST'].cluster, 36)
        self.assertEqual(studio.edit(shrunk, disk.catalog(shrunk), 'boot', None, exe), image)
        fixed = disk.build(small, [], set(), [f'FIXED={source}'])
        with self.assertRaises(ValueError):
            studio.edit(fixed, disk.catalog(fixed), 'boot', None, exe)

    def test_v2_destinations(self):
        for name, size in [('PRAM', 262144), ('DRAM', 65536), ('VRAM', 1048576),
                           ('ARAM', 131072), ('LUT', 65536)]:
            with self.subTest(name=name), self.assertRaises(ValueError):
                pack_segments([('PRAM', 0, b'xx'), (name, size-1, b'xx')], version=2)

    def test_bad_executable(self):
        for sections in ({}, {'ROM': b'x'}, {'DRAM': b'x'}, {'PRAM': bytes(64513)}):
            with self.assertRaises(ValueError):
                pack(sections)
        good = pack({'PRAM': b'xx', 'LUT': b'y'})
        for offset, value in [(0, 0), (4, 3), (8, 512), (12, 1), (16, 6), (18, 1), (20, 64),
                              (24, 1024), (28, 1), (32, 1), (33, 1), (36, 2), (40, 0),
                              (44, 0), (48, 513), (52, 1), (56, 0), (56, 5), (64, 512)]:
            with self.subTest(offset=offset, value=value), self.assertRaises(ValueError):
                bad = good.copy()
                struct.pack_into('<H', bad, offset, value)
                inspect_exe(bad)
        self.exe.write_bytes(good[:-1])
        self.disk.write_bytes(b'preserve')
        cli('disk.py', '--exe', self.exe, self.disk, fails=True)
        self.assertEqual(self.disk.read_bytes(), b'preserve')

    def test_extended(self):
        image = pack_segments([('PRAM', 2, b'xx'), ('PRAM', 8, b'abcd'),
                               ('VRAM', 65535, 66000), ('LUT', 65535, b'z')], 10, 0x110000)
        self.assertEqual(inspect_exe(image)['segments'][-1]['address'], 0x32ffff)
        for part in [('PRAM', 1, 4), ('DRAM', 65535, 2), ('LUT', 65536, 1)]:
            with self.assertRaises(ValueError):
                pack_segments([('PRAM', 0, b'xx'), part])

    def test_bad_disk(self):
        cli('disk.py', ROOT / 'demos/disk.asm', self.disk)
        with self.disk.open('r+b', buffering=0) as stream:
            for offset in (0, 512 + 4, 512 + 6, 512 + 8, 68 * 512, 68 * 512 + 16, 72 * 512 + 8):
                stream.seek(offset)
                byte = stream.read(1)[0]
                stream.seek(offset)
                stream.write(bytes([byte ^ 1]))
                with self.subTest(offset=offset), self.assertRaises(ValueError):
                    inspect_disk(self.disk)
                stream.seek(offset)
                stream.write(bytes([byte]))
            stream.truncate(33554431)
        with self.assertRaises(ValueError):
            inspect_disk(self.disk)

    def test_protect_inputs(self):
        include = self.folder / 'data.inc'
        include.write_text('halt\n')
        source = self.folder / 'test.asm'
        source.write_text('.include "data.inc"\n')
        cli('furypack.py', 'pack', source, include, fails=True)
        self.assertEqual(include.read_text(), 'halt\n')
        cli('disk.py', source, self.disk, f'boot.exe={include}', fails=True)
        source.write_text('halt\n.section LUT\n.byte 1\n')
        cli('disk.py', DIAGNOSTIC, self.disk, f'X={source}', fails=True)
        self.assertFalse(self.disk.exists())


if __name__ == '__main__':
    unittest.main()
