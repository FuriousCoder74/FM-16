"""CloverTracker projects, exact score placement and native disk interoperability."""
from copy import deepcopy
import json
import base64
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
import wave
from sdk_cli import ROOT, cli

sys.path.insert(0, str(ROOT/'sdk'))
from clovertracker import compile_song, encode_editor, decode_editor, upgrade, bank, budget, read_editor
from cloverplay import START, score_length
from cloverpatch import decode
import disk
from disk import read_disk

EMULATOR = sys.argv.pop(1)
PROJECT = ROOT/'studio/Moonrise.clover'


class Tracker(unittest.TestCase):
    def setUp(self):
        self.song = json.loads(PROJECT.read_text())

    def test_timing(self):
        self.song['bpm'] = 120
        self.song['patterns'] = [[[69, 0, 60, 0] for _ in range(16)]]
        self.song['voices'][0]['gate'] = 100
        self.song['voices'][2]['mute'] = True
        seq, patches, frames = compile_song(self.song)
        self.assertEqual(frames,44100)
        self.assertEqual(frames,score_length(seq))
        events = list(struct.iter_unpack('<IBBH',seq))
        self.assertEqual(events[:3],[(0,1,0,7040),(2756,2,0,0),(0,1,0,7040)])
        self.assertEqual(len(events),33)
        self.assertEqual(len(set(patches)),4)
        for patch, voice in zip(patches,self.song['voices']):
            values = decode(patch)['registers']
            self.assertEqual(values['PAN'],voice['pan'])
            self.assertEqual(values['WAVES'],voice['a']+16*voice['b'])
        self.song['voices'][0]['mute'] = True
        self.assertEqual(compile_song(self.song)[0],struct.pack('<IBBH',44100,0,0,0))

    def test_ties(self):
        song = self.song
        song['bpm'] = 120
        song['voices'][0]['gate'] = 50
        rows = [[0]*4 for _ in range(32)]
        song['patterns'] = [rows[:16], rows[16:]]
        rows[0][0] = rows[10][0] = 1  # No preceding note.
        rows[14][0] = rows[17][0] = 69
        rows[15][0] = rows[16][0] = 1
        rows[31][0] = 1
        seq, _, frames = compile_song(song)
        self.assertEqual(frames, 88200)
        # One attack at row 14, release halfway through row 16, then reattack.
        self.assertEqual(list(struct.iter_unpack('<IBBH',seq)), [
            (38588,1,0,7040), (6890,2,0,0), (1378,1,0,7040),
            (1378,2,0,0), (39966,0,0,0)])
        self.assertEqual(decode_editor(encode_editor(song)), song)
        song['voices'][0]['gate'] = 100
        for r in range(18,32):
            rows[r][0] = 1
        events = list(struct.iter_unpack('<IBBH',compile_song(song)[0]))
        self.assertEqual(events[-3:], [(0,1,0,7040),(41344,2,0,0),(0,0,0,0)])
        song['voices'][0]['mute'] = True
        self.assertEqual(compile_song(song)[0],struct.pack('<IBBH',frames,0,0,0))

    def test_tied_sample(self):
        # Two tied rows must sound exactly like one at half tempo, including
        # the attack, loop position, filter history and release.
        song = json.loads((ROOT/'studio/Firefly.clover').read_text())
        song['voices'][0]['gate'] = 100
        song['patterns'] = [[[60,0,0,0]] + [[0]*4 for _ in range(15)]]
        captures = []
        with TemporaryDirectory() as directory:
            root = Path(directory)
            for bpm, continuation in [(120,1), (60,0)]:
                song['bpm'] = bpm
                song['patterns'][0][1][0] = continuation
                (root/'hold.clover').write_text(json.dumps(song))
                cli('clovertracker.py',root/'hold.clover','wav','--emulator',EMULATOR,
                    '--rom','furyos.bin','-o',root/'hold.wav')
                with wave.open(str(root/'hold.wav')) as wav:
                    captures.append(wav.readframes(8000))
        self.assertGreater(len(set(captures[0][12000:20000])),10)
        self.assertEqual(captures[0],captures[1])

    def test_invalid_projects(self):
        for field, value in [('version',2),('bpm',49),('bpm',True),('voices',[]),
                             ('patterns',[[[0,0,0,128]]*16]),('patterns',[[[0,0,0,2]]*16]),
                             ('patterns',[[[0,0,0,True]]*16]),('patterns',[]),
                             ('patterns',self.song['patterns']*3)]:
            with self.subTest(field=field), self.assertRaises(ValueError):
                compile_song({**self.song,field:value})
        for field,value in [('a',5),('pan',256),('gate',0),('mute',1),('name','')]:
            song=deepcopy(self.song)
            song['voices'][0][field]=value
            with self.assertRaises(ValueError):
                compile_song(song)

    def test_editor_disk(self):
        with TemporaryDirectory() as directory:
            root=Path(directory)
            image=root/'editor.f32'
            saved=root/'saved.f32'
            project=root/'saved.clover'
            assets=Path('demos/clovertracker')
            cli('clovertracker.py',PROJECT,'editor','--assets',assets,'-o',image)
            self.assertEqual(image.read_bytes(),Path('CloverTracker.f32').read_bytes())
            disk,files=read_disk(image)
            self.assertEqual([(e.start//512,e.size) for e in (files['SONG.DAT'],files['PANEL.IMG'])],
                             [(200,1536),(204,256000)])
            events=root/'input.events'
            events.write_text('64000000 key 9 1\n64500000 key 9 0\n65000000 key 90 1\n'
                              '66500000 key 90 0\n67000000 key 84 1\n68000000 key 84 0\n'
                              '69000000 key 75 1\n70000000 key 75 0\n')
            subprocess.run([EMULATOR,'furyos.bin','74000000','--disk',image,'--replay',events,
                            '--save-copy',saved],check=True,capture_output=True)
            cli('clovertracker.py',saved,'import','-o',project)
            self.song['voices'][0]['a'] += 1
            self.song['patterns'][0][0][0] = 60
            self.assertEqual(json.loads(project.read_text()),self.song)
            cli('clovertracker.py',project,'editor','--assets',assets,'-o',image)
            self.assertEqual(image.read_bytes(),saved.read_bytes())
            disk[200*512+8]=96
            image.write_bytes(disk)
            cli('clovertracker.py',image,'import','-o',project,fails=True)
            self.assertEqual(json.loads(project.read_text()),self.song)

    def test_editor_limits(self):
        self.song['voices'][1]['name']='🎵'*14
        self.song['patterns'] *= 2
        data=encode_editor(self.song)
        self.assertEqual(decode_editor(data),self.song)
        for index,value in [(0,0),(6,9),(520,5),(542,2),(1023,1)]:
            bad=bytearray(data)
            bad[index]=value
            with self.assertRaises(ValueError):
                decode_editor(bad)

    def test_sampler_and_fx(self):
        with TemporaryDirectory() as directory:
            root=Path(directory)
            project=root/'voice.clover'
            assets=Path('demos/clovertracker')
            source=Path('demos/tidepool/pluck.wav')
            cli('clovertracker.py',PROJECT,'sample','--sample',source,'-o',project)
            song=json.loads(project.read_text())
            self.assertEqual(bank(song),source.with_suffix('.pcm').read_bytes())
            for i,v in enumerate(song['voices']):
                v.update(fx=i+1,wet=180,resonance=211,crush=2,hold=1)
            song['voices'][0]['loop']=True
            song['patterns']=[[[60,0,0,0]]+[[0,0,0,0] for _ in range(15)]]
            project.write_text(json.dumps(song))
            seq,patches,_=compile_song(song)
            self.assertEqual(struct.unpack_from('<H',seq,6)[0],4096)
            self.assertEqual(len(seq),24)
            for i,p in enumerate(patches):
                self.assertEqual(len(p),46)
                registers=decode(p)['registers']
                self.assertEqual(registers['FX']&255,i+1)
                self.assertEqual(registers['FILTER']>>8,211)
                if i<3:
                    self.assertEqual(registers['FX_BASE'],61440-i*4096)
            self.assertEqual(decode(patches[0])['registers']['START'],len(seq))
            image=root/'editor.f32'
            cli('clovertracker.py',project,'editor','--assets',assets,'-o',image)
            data,files=read_disk(image)
            self.assertEqual(files['SAMPLE.PCM'].start,704*512)
            self.assertEqual(read_editor(data),song)
            # F opens the guest FX page, T raises resonance. Audition and save.
            events=root/'controls'
            events.write_text('67000000 key 70 1\n68000000 key 70 0\n69000000 key 84 1\n'
                              '70000000 key 84 0\n71000000 key 90 1\n79000000 key 90 0\n'
                              '80000000 key 75 1\n81000000 key 75 0\n')
            subprocess.run([EMULATOR,'furyos.bin','84000000','--replay',events,'--disk',image,
                            '--save-copy',root/'saved.f32','--audio',root/'live.wav'],check=True,capture_output=True)
            song['voices'][0]['resonance']+=8
            self.assertEqual(read_editor((root/'saved.f32').read_bytes()),song)
            with wave.open(str(root/'live.wav')) as wav:
                wav.setpos(70500)
                self.assertGreater(len(set(wav.readframes(1000))),6)
            # Isolate the sample in the sequencer: a silent bank must be silent.
            for silent in (False,True):
                if silent:
                    song['voices'][0]['pcm']=base64.b64encode(bytes(len(bank(song)))).decode()
                    project.write_text(json.dumps(song))
                cli('clovertracker.py',project,'wav','--emulator',EMULATOR,'--rom','furyos.bin',
                    '-o',root/'render.wav')
                with wave.open(str(root/'render.wav')) as wav:
                    pcm=wav.readframes(9000)
                    self.assertEqual(max(map(abs,struct.unpack('<18000h',pcm)))>768,not silent)

    def test_effect_budget_and_validation(self):
        upgrade(self.song)
        v=self.song['voices'][0]
        for field,value in [('resonance',256),('fx',5),('crush',12),('hold',-1),('pcm','@@@'),('loop',True)]:
            old=v[field]
            v[field]=value
            with self.assertRaises(ValueError):
                compile_song(self.song)
            v[field]=old
        v['fx']=2
        length=131072-budget(self.song,compile_song(self.song)[0])
        v['pcm']=base64.b64encode(bytes(length)).decode()
        compile_song(self.song)
        with self.assertRaises(ValueError):
            encode_editor(self.song)
        v['pcm']=base64.b64encode(bytes(length+1)).decode()
        with self.assertRaises(ValueError):
            compile_song(self.song)

    def test_sampler_disk(self):
        with TemporaryDirectory() as folder:
            root=Path(folder)
            data,files=read_disk(Path('CloverSampler.f32'))
            take=files['CAPTURE.PCM']
            self.assertEqual((take.start,take.size),(200*512,44100))
            self.assertEqual(files['PANEL.IMG'].start,288*512)
            raw=bytes(i%256 for i in range(take.size))
            data[take.start:take.start+take.size]=raw
            image=root/'take.f32'
            image.write_bytes(data)
            cli('clovertracker.py',image,'pcm','-o',root/'take.pcm')
            self.assertEqual((root/'take.pcm').read_bytes(),raw)
            cli('clovertracker.py',PROJECT,'sample','--sample',image,'--voice','2','-o',root/'take.clover')
            imported=json.loads((root/'take.clover').read_text())
            self.assertEqual(base64.b64decode(imported['voices'][1]['pcm']),raw)
            size=files['TAKE.LEN']
            self.assertEqual((size.start,size.size),(788*512,2))
            struct.pack_into('<H',data,size.start,10522)
            image.write_bytes(data)
            cli('clovertracker.py',image,'pcm','-o',root/'short.pcm')
            self.assertEqual((root/'short.pcm').read_bytes(),raw[:10522])
            refreshed = root/'refreshed.f32'
            cli('cloversampler.py',image,refreshed,'--template','CloverSampler.f32')
            cli('cloversampler.py',image,refreshed,'--template','CloverSampler.f32',fails=True)
            self.assertEqual(image.read_bytes(),data)
            cli('clovertracker.py',refreshed,'pcm','-o',root/'updated.pcm')
            self.assertEqual((root/'updated.pcm').read_bytes(),raw[:10522])

    def test_named_takes(self):
        with TemporaryDirectory() as folder:
            root=Path(folder)
            image=root/'samples.f32'
            data=bytearray(disk.EMPTY_PREFIX.ljust(disk.SECTORS*disk.SECTOR,b'\0'))
            # A plain data disk with one fragmented take and no BOOT.EXE.
            for cluster,link in [(35,37),(36,disk.END),(37,disk.END)]:
                disk.LINK.pack_into(data,disk.SECTOR+2*cluster,link)
            disk.RECORD.pack_into(data,disk.ROOT,b'KICK.PCM',0,0,35,2052)
            disk.RECORD.pack_into(data,disk.ROOT+32,b'CAPTURE.PCM',0,0,36,4)
            data[disk.cluster_offset(36):disk.cluster_offset(36)+4]=b'ABCD'
            data[disk.cluster_offset(37):disk.cluster_offset(37)+4]=b'EFGH'
            image.write_bytes(data)
            cli('clovertracker.py',image,'takes','-o',root/'names.json')
            self.assertEqual(json.loads((root/'names.json').read_text()),['CAPTURE.PCM','KICK.PCM'])
            cli('clovertracker.py',image,'pcm','-o',root/'take.pcm',fails=True)
            cli('clovertracker.py',image,'pcm','--take','kick.pcm','-o',root/'take.pcm')
            self.assertEqual((root/'take.pcm').read_bytes(),bytes(2048)+b'EFGH')
            cli('clovertracker.py',PROJECT,'sample','--sample',image,'--take','CAPTURE.PCM',
                '-o',root/'sample.clover')
            song=json.loads((root/'sample.clover').read_text())
            self.assertEqual(base64.b64decode(song['voices'][0]['pcm']),b'ABCD')

    def test_firefly(self):
        project=ROOT/'studio/Firefly.clover'
        song=json.loads(project.read_text())
        seq,patches,frames=compile_song(song)
        self.assertEqual((frames,budget(song,seq)),(176400,38594))
        self.assertEqual([len(p) for p in patches],[82]*4)
        with TemporaryDirectory() as directory:
            root=Path(directory)
            image=root/'editor.f32'
            cli('clovertracker.py',project,'editor','--assets','demos/clovertracker','-o',image)
            events=root/'controls'
            # Select the bass, advance to Osc, raise pulse width and save.
            with events.open('w') as replay:
                for i,key in enumerate((335,70,70,84,75)):
                    tick=65000000+i*2000000
                    replay.write(f'{tick} key {key} 1\n{tick+1000000} key {key} 0\n')
            subprocess.run([EMULATOR,'furyos.bin','78000000','--replay',events,'--disk',image,
                            '--save-copy',root/'saved.f32'],check=True,capture_output=True)
            song['voices'][1]['pw_a']+=8
            self.assertEqual(read_editor((root/'saved.f32').read_bytes()),song)
        for field,value in [('loopEnd',4411),('loopStart',2100),('f_depth',-256),('fx_words',3)]:
            broken=deepcopy(song)
            broken['voices'][0][field]=value
            with self.assertRaises(ValueError):
                compile_song(broken)

    def test_sequence_extensions(self):
        def event(op,arg=0,dt=0):
            return struct.pack('<IBBH',dt,op,0,arg)
        self.assertEqual(score_length(event(4,512)+event(7,3)+event(6,32<<8,100)+event(8)+event(0)),150)
        for invalid in (event(7,2)*2,event(8),event(7),event(7,1),event(5,128),event(6,38<<8)):
            with self.assertRaises(ValueError):
                score_length(invalid+event(0))

    def test_export(self):
        with TemporaryDirectory() as directory:
            root=Path(directory)
            seq, patches, frames = compile_song(self.song)
            for fmt in ('seq','wav','patch','f32'):
                cli('clovertracker.py',PROJECT,fmt,'--voice','3','-o',root/fmt,
                    '--emulator',EMULATOR,'--rom','furyos.bin')
            self.assertEqual((root/'seq').read_bytes(),seq)
            self.assertEqual((root/'patch').read_bytes(),patches[2])
            disk, files = read_disk(root/'f32')
            pos = files['AUDIO.BIN'].start
            self.assertEqual(disk[pos:pos+len(seq)],seq)
            boot = files['BOOT.EXE']
            self.assertIn(b''.join(patches),disk[boot.start:boot.start+boot.size])
            # Independent cold boot of the exported media, including the original fanfare.
            ticks = ((START+frames)*24000000+22049)//22050
            subprocess.run([EMULATOR,'furyos.bin',str(ticks),'--disk',root/'f32',
                            '--audio',root/'native.wav'],check=True,capture_output=True)
            with wave.open(str(root/'native.wav')) as native, wave.open(str(root/'wav')) as preview:
                native.setpos(START)
                samples=preview.readframes(frames)
                self.assertEqual(preview.getparams()[:4],(2,2,22050,frames))
                self.assertEqual(native.readframes(frames),samples)
                self.assertGreater(len(set(samples)),80)
                channels=struct.unpack(f'<{2*frames}h',samples)
                self.assertNotEqual(channels[::2],channels[1::2])


if __name__ == '__main__':
    unittest.main()
