"""Compare deterministic native rendering, raw audio capture and preload reports."""
from pathlib import Path
import json
import struct
import subprocess
import sys
import tempfile
import unittest
import wave
from sdk_cli import cli

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'sdk'))
from cloverpatch import decode, encode

EMULATOR = sys.argv.pop(1)
ASSETS = Path('demos/tidepool')


class Preview(unittest.TestCase):
    def test_patch(self):
        patch = (ASSETS/'lead.patch').read_bytes()
        self.assertEqual(len(patch),38)
        self.assertEqual(encode(json.dumps(decode(patch))),patch)
        for bad in ({'WAVES':0x55},{'PAN':256},{'GATE':1},{'MIX':True},{'START':4,'END':4}):
            with self.assertRaises(ValueError):
                encode(json.dumps(dict(version=1,registers=bad)))

    def test_reports(self):
        report = json.loads(cli('furypack.py','inspect','--disk','--json','--budget','-d',
                                '--map',ASSETS/'tide.map','Tidepool.f32'))
        self.assertEqual(report['disk']['files'][1]['lba'],200)
        self.assertEqual(report['disk']['files'][2]['lba'],328)
        self.assertEqual(report['preload'][4]['loaded'],0)
        self.assertEqual(report['listing'][0]['text'],'LDI R12, 0')
        address = report['symbols']['FRAME']
        self.assertIn('FRAME',next(row['symbols'] for row in report['listing'] if row['address']==address))

    def test_native_preview(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            output = root/'lead.wav'
            image = root/'lead.f32'
            capture = root/'full.wav'
            cli('cloverplay.py','--emulator',EMULATOR,'--rom','furyos.bin',
                '--sequence',ASSETS/'tide.seq','--patch',ASSETS/'lead.patch',
                '--frames','4096','--disk-out',image,'-o',output)
            subprocess.check_output([EMULATOR,'furyos.bin','72000000','--disk',image,'--audio',capture])
            with wave.open(str(capture),'rb') as full, wave.open(str(output),'rb') as preview:
                full.setpos(60000)
                self.assertEqual(preview.getnframes(),4096)
                data = preview.readframes(4096)
                self.assertEqual(data,full.readframes(4096))
                self.assertGreater(len(set(data)),30)
            sample = root/'max.pcm'
            sample.write_bytes(bytes([120,136])*65536)
            cli('cloverplay.py','--emulator',EMULATOR,'--rom','furyos.bin',
                '--pcm',sample,'--frames','32','--disk-out',image,'-o',output)
            with wave.open(str(output),'rb') as wav:
                filtered = struct.unpack('<64h',wav.readframes(32))
                # Nyquist alternation is attenuated after the filter settles.
                self.assertLessEqual(max(map(abs,filtered[-24:])),512)
            subprocess.check_output([EMULATOR,'furyos.bin','72000000','--disk',image,
                                     '--output-filter','off','--audio',capture])
            with wave.open(str(capture),'rb') as wav:
                wav.setpos(60000)
                raw = struct.unpack('<64h',wav.readframes(32))
                self.assertTrue(all(v%16==0 for v in raw))
                self.assertTrue(any(v%256 for v in raw))
                self.assertTrue(all(v>3072 for v in raw[::4]))
                self.assertTrue(all(v<-3328 for v in raw[2::4]))
            sample.write_bytes(bytes(16))
            cli('cloverplay.py','--sequence',sample,'-o',output,fails=True)

    def test_capture(self):
        with tempfile.TemporaryDirectory() as folder:
            command = [EMULATOR,'furyos.bin','72000000','--disk','Tidepool.f32']
            control = subprocess.check_output(command)
            wav = Path(folder)/'test.wav'
            samples = []
            for _ in range(2):
                self.assertEqual(subprocess.check_output([*command,'--audio',wav]),control)
                with wave.open(str(wav),'rb') as stream:
                    self.assertEqual(stream.getparams()[:4],(2,2,22050,66150))
                    samples.append(stream.readframes(66150))
            self.assertEqual(samples[0],samples[1])
            self.assertEqual(len(samples[0]),264600)
            self.assertGreater(len(set(samples[0][-22050:])),20)
            self.assertNotEqual(subprocess.run([*command,'--audio','Tidepool.f32'],
                                               capture_output=True).returncode,0)


if __name__ == '__main__':
    unittest.main()
