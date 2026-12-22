"""FuryDisk profile checks and an Orbit guest-write / host-read round trip."""
import filecmp
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

SDK = Path(__file__).resolve().parents[1]/'sdk'
sys.path.insert(0, str(SDK))
from disk import catalog, read_disk
from furydisk import allocate, report
from sdk_cli import cli

EMULATOR = sys.argv.pop(1)
ORBIT = Path('Orbit.f32')


class Storage(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)

    def test_record(self):
        events=self.root/'events'
        events.write_text('0 clock 1 2\n5 mouse -1 3 2\n7 joy 1 4\n10 key 65 1\n11 key 65 0\n12 link 2 1\n')
        replay=self.root/'recorded'
        cmd=[EMULATOR,'basic.bin','2000','--replay']
        first=subprocess.check_output(cmd+[events,'--record',replay])
        self.assertEqual(events.read_bytes(),replay.read_bytes())
        self.assertEqual(first,subprocess.check_output(cmd+[replay]))
        self.assertNotEqual(subprocess.run(cmd+[events,'--record',replay],capture_output=True).returncode,0)

    def test_native_tree(self):
        events=self.root/'native.events'
        with events.open('w') as stream:
            for i,command in enumerate(('MD TEST','CD TEST','COPY MISSING BAD','CD /','COPY BOOT.EXE OK')):
                for key in command+'\r':
                    for down in (1,0):
                        print(51000000+14000000*i,'key',ord(key),down,file=stream)
        saved=self.root/'native.f32'
        subprocess.run([EMULATOR,'furyos.bin','123000000','--disk','Diagnostics.f32',
                        '--replay',events,'--save-copy',saved],check=True,capture_output=True)
        self.assertIn('TEST',cli('furydisk.py','list','--tree',saved))
        dest=self.root/'ok.exe'
        cli('furydisk.py','extract','--tree',saved,'OK',dest)
        self.assertEqual(dest.read_bytes()[:4],b'FM16')
        with saved.open('r+b') as stream:
            stream.seek(512+70)
            stream.write(bytes([35,0]))
        cli('furydisk.py','check','--tree',saved,fails=True)

    def test_guest_save(self):
        events = self.root/'mouse.events'
        events.write_text('46000000 mouse 244 200 1\n')
        saved = self.root/'saved.f32'
        score = self.root/'score.dat'
        merged = self.root/'merged.f32'
        command = [EMULATOR, 'furyos.bin', '49500000', '--disk', ORBIT, '--replay', events,
                   '--save-copy', saved]
        subprocess.run(command, check=True, capture_output=True)
        self.assertNotEqual(subprocess.run(command, capture_output=True).returncode, 0)
        cli('furydisk.py', 'extract', saved, 'score.dat', score)
        self.assertEqual(score.read_bytes(), b'ORBT\x01\x00'+bytes(506))
        cli('furydisk.py', 'replace', ORBIT, 'SCORE.DAT', score, merged)
        self.assertTrue(filecmp.cmp(merged, saved, shallow=False))
        self.assertFalse(filecmp.cmp(ORBIT, saved, shallow=False))
        cli('furydisk.py', 'delete', ORBIT, 'BOOT.EXE', self.root/'no.f32', fails=True)
        cli('furydisk.py', 'replace', ORBIT, 'SCORE.DAT', events, self.root/'no.f32', fails=True)
        self.assertFalse((self.root/'no.f32').exists())

    def test_resources(self):
        source = self.root/'resource'
        source.write_bytes(bytes(range(256))*256)
        added = self.root/'added.f32'
        deleted = self.root/'deleted.f32'
        cli('furydisk.py', 'add', ORBIT, 'TEST.LUT', source, added)
        disk, files = read_disk(added)
        self.assertEqual(files['TEST.LUT'].cluster, 38)
        self.assertEqual(len(files['TEST.LUT'].clusters), 32)
        self.assertEqual(files['SCORE.DAT'].start, 208*512)
        self.assertEqual(report(files)['free_slots'], 59)
        cli('furydisk.py', 'delete', added, 'TEST.LUT', deleted)
        self.assertTrue(filecmp.cmp(ORBIT, deleted, shallow=False))
        for offset, value in [(512+76,38), (512+78,65535), (512+140,65535),
                              (68*512+4*32+14,37), (68*512+4*32+14,16368),
                              (68*512+32+20,1), (68*512+32,0)]:
            old = disk[offset:offset+2]
            struct.pack_into('<H', disk, offset, value)
            with self.assertRaises(ValueError):
                catalog(disk)
            disk[offset:offset+2] = old
        with self.assertRaises(ValueError):
            allocate(files, 'HUGE', len(disk))


if __name__ == '__main__':
    unittest.main()
