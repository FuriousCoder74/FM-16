"""Exercise the actual Mac bundle and the same requests made by the tools."""
from pathlib import Path
import json
import subprocess
import sys
import tempfile
import unittest

BUNDLE = Path(sys.argv.pop(1))
BUILD = BUNDLE.parent
RES = BUNDLE/'Contents/Resources'
TIDE = BUILD/'demos/tidepool'


class StudioTools(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        self.worker = subprocess.Popen([sys.executable,'-E','-B',RES/'sdk/studio.py',RES,
            BUNDLE/'Contents/MacOS/furydbg'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True)
        self.addCleanup(self.stop)
        self.demo = self.ask('demo')

    def stop(self):
        self.worker.stdin.close()
        self.assertEqual(self.worker.wait(timeout=10),0)
        self.worker.stdout.close()

    def ask(self, action, fails=False, **kw):
        self.worker.stdin.write(json.dumps(dict(action=action,**kw),default=str)+'\n')
        self.worker.stdin.flush()
        reply = json.loads(self.worker.stdout.readline())
        if fails:
            self.assertIn('error',reply)
            return
        self.assertNotIn('error',reply)
        return reply['value']

    def export(self, kind, data):
        path = self.folder/kind
        self.ask('export',kind=kind,data=data,output=path)
        return path.read_bytes()

    def test_paint(self):
        im = self.demo['image']
        im['pixels'][1111] ^= 42
        self.export('paintdisk',dict(colors=im['palette'],pixels=im['pixels']))
        self.assertEqual(self.ask('painting',input=self.folder/'paintdisk'),im)
        self.ask('painting',input=RES/'Tidepool.f32',fails=True)
        # Edit the actual export through guest mouse, palette and save commands.
        events = self.folder/'paint.events'
        events.write_text("""85000000 mouse -640 -400 1
87000000 mouse 0 0 0
89000000 key 66 1
90000000 key 66 0
92000000 key 83 1
93000000 key 83 0
""")
        saved = self.folder/'saved.f32'
        result = subprocess.check_output([BUNDLE/'Contents/MacOS/fm16',RES/'furyos.bin',
            '225000000','--disk',self.folder/'paintdisk','--require','pram',
            '--replay',events,'--save-copy',saved],text=True)
        self.assertEqual(result.count('fault 0 '),2)
        im['pixels'][0] = 7
        c = im['palette'][7]
        im['palette'][7] = (c & ~31) | ((c+1) & 31)
        self.assertEqual(self.ask('painting',input=saved),im)

    def test_paint_sizes(self):
        palette = self.demo['paintColors']
        for w,h in [(1,1),(217,150),(321,9),(640,400)]:
            pixels = [i%256 for i in range(w*h)]
            data = dict(width=w,height=h,pixels=pixels,colors=palette)
            path = self.folder/f'{w}x{h}.f32'
            self.ask('export',kind='paintdisk',data=data,output=path)
            self.assertEqual(self.ask('painting',input=path),
                             dict(width=w,height=h,pixels=pixels,palette=palette))
        for w,h in [(641,400),(320,401),(0,10),(2,2)]:
            self.ask('export',kind='paintdisk',fails=True,output=self.folder/'bad',
                     data=dict(data,width=w,height=h))

    def test_art_studio(self):
        art = self.ask('painting',input=RES/'PrismPaint.f32',suite=True)
        art['frames'][3][17] = 59
        art['cells'][32] = 3
        art['lut'][65535] = 84
        self.export('paintdisk',dict(art,colors=art['palette']))
        self.assertEqual(self.ask('painting',input=self.folder/'paintdisk',suite=True),art)

    def test_native_art(self):
        for key,name in [('sprite','boat'),('image','sunset'),('tiles','foam')]:
            self.assertEqual(bytes(self.demo[key]['pixels']),(TIDE/(name+'.img')).read_bytes())
        pal=self.demo['image']['palette']
        self.assertEqual(self.export('palette',dict(colors=pal)),(TIDE/'sea.pal').read_bytes())
        s=dict(size=32,frames=[self.demo['sprite']['pixels']],offset=2104,x=90,y=117,
               hotX=2,hotY=1,priority=1,key=0)
        for k in ('sprite','art'):
            self.assertEqual(self.export(k,s),(TIDE/('boat.'+k)).read_bytes())
        raw=self.demo['tiles']['pixels']
        atlas=[[raw[y*336+i*8+x] for y in range(8) for x in range(8)] for i in range(42)]
        plane=list(range(42))
        m=dict(size=8,width=42,height=1,atlas=atlas,planes=[plane,plane],flips=True)
        self.assertEqual(self.export('tiles',m),(TIDE/'foam.tiles').read_bytes())
        for k in ('map0','map1'):
            self.assertEqual(self.export(k,m),(TIDE/'waves.map').read_bytes())
        lut=self.ask('generate',op='alpha',colors=pal,alpha=50,key=0)
        self.assertEqual(self.export('lut',dict(values=lut)),(TIDE/'glow.lut').read_bytes())
        self.assertEqual(self.ask('lut',input=self.folder/'lut'),lut)
        self.ask('export',fails=True,kind='sprite',data=dict(s,offset=1048575),output=self.folder/'bad')
        self.assertFalse((self.folder/'bad').exists())

    def test_sound_and_disk(self):
        pcm=self.demo['pcm']
        self.assertEqual(self.export('pcm',dict(pcm=pcm)),(TIDE/'pluck.pcm').read_bytes())
        self.export('wav',dict(pcm=pcm))
        wav=self.folder/'wav'
        self.assertEqual(self.ask('pcm',input=wav),pcm)
        self.ask('export',fails=True,kind='pcm',data=dict(pcm=pcm),output=wav)
        self.assertEqual(self.ask('pcm',input=wav),pcm)
        dest=self.folder/'new.f32'
        self.ask('add',name='PLUCK.PCM',input=self.folder/'pcm',output=dest)
        info=self.ask('openDisk',input=dest)
        self.assertTrue(info['editable'])
        self.assertTrue(self.ask('verify'))
        self.ask('extract',name='PLUCK.PCM',output=self.folder/'sound')
        self.assertEqual((self.folder/'sound').read_bytes(),bytes(pcm))
        self.ask('boot',input=RES/'BOOT.EXE',output=self.folder/'boot.f32')
        self.ask('openDisk',input=self.folder/'boot.f32')
        self.ask('extract',name='BOOT.EXE',output=self.folder/'boot')
        self.assertEqual((self.folder/'boot').read_bytes(),(RES/'BOOT.EXE').read_bytes())
        self.ask('boot',fails=True,input=wav,output=self.folder/'bad')
        self.ask('add',fails=True,input=wav,name='BOOT.EXE',output=self.folder/'bad')
        self.assertFalse((self.folder/'bad').exists())
        self.assertEqual((RES/'Tidepool.f32').read_bytes(),(BUILD/'Tidepool.f32').read_bytes())

    def test_debugger(self):
        def debug(command,**kw):
            req=dict(ticks=60000000,core=0,target='FRAME',addr=0x100000)
            return self.ask('debug',command=command,**{**req,**kw})
        start=debug('until')
        self.assertEqual(start['reason'],'until')
        self.assertEqual(start['cpu'][0]['pc'],self.demo['symbols']['FRAME'])
        debug('state',fails=True,addr=0xf20000)
        self.assertEqual(debug('step')['cpu'][0]['retired'],start['cpu'][0]['retired']+1)
        result=debug('profile',ticks=400000)
        self.assertEqual(result['profile']['duration'],400000)
        self.assertEqual(len(result['memory']['bytes']),128)
        self.assertEqual(debug('reset')['ticks'],0)


if __name__=='__main__':
    unittest.main()
