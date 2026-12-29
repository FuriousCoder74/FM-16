import filecmp
import json
from pathlib import Path
import sys
import tempfile
import unittest
from sdk_cli import cli, ROOT

EMULATOR = sys.argv.pop(1)


class Project(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.output = self.root/'out'
        self.disk = self.output/'disk.f32'
        self.manifest = self.root/'project.json'

    def test_orbit(self):
        args = ('furybuild.py','build',ROOT/'demos/orbit.json','-o',self.output)
        cli(*args)
        self.assertTrue(filecmp.cmp(self.disk,'Orbit.f32',shallow=False))
        stamp = self.disk.stat().st_mtime_ns
        cli(*args)
        self.assertEqual(self.disk.stat().st_mtime_ns,stamp)
        with self.disk.open('r+b') as f:
            f.seek(208*512+4)
            f.write(b'\x03')
        cli(*args,fails=True)
        with self.disk.open('rb') as f:
            f.seek(208*512+4)
            self.assertEqual(f.read(1),b'\x03')

    def test_exe_version(self):
        (self.root/'main.asm').write_text('halt\n.org 0x10000\n')
        project = dict(version=1, source='main.asm', exe_version=2)
        self.manifest.write_text(json.dumps(project))
        args = ('furybuild.py','build',self.manifest,'-o',self.output)
        result = json.loads(cli(*args))
        self.assertEqual(result['executable']['version'], 2)
        project['exe_version'] = True
        self.manifest.write_text(json.dumps(project))
        cli(*args, fails=True)

    def test_modules(self):
        (self.root/'main.asm').write_text('.extern value\n.global start\nstart: call value\nhalt\n')
        (self.root/'value.asm').write_text('.global value\nvalue: ldi r0,1234\nret\n')
        (self.root/'raw').write_bytes(bytes(2049))
        project = dict(version=1,modules=['main.asm','value.asm'],entry='start',
                       resources=[dict(name='DATA',kind='raw',path='raw',lba=200)],
                       test=dict(ticks=48000000,registers={'R0':1234}))
        self.manifest.write_text(json.dumps(project))
        args = ('furybuild.py','test',self.manifest,'-o',self.output,
                '--emulator',EMULATOR,'--rom','furyos.bin')
        result = json.loads(cli(*args))
        self.assertEqual(result['passed'],project['test'])
        self.assertEqual(result['disk']['files'][1]['clusters'],2)
        before = self.disk.read_bytes()
        project['test']['registers']['R0'] = 123
        self.manifest.write_text(json.dumps(project))
        cli(*args,fails=True)
        self.assertEqual(self.disk.read_bytes(),before)
        project['resources'][0]['lba'] = 201
        self.manifest.write_text(json.dumps(project))
        cli('furybuild.py','build',self.manifest,'-o',self.output,fails=True)
        self.assertEqual(self.disk.read_bytes(),before)


if __name__ == '__main__':
    unittest.main()
