import json
import tempfile
from pathlib import Path
import subprocess
import sys
import unittest

DBG = sys.argv.pop(1)


def debug(rom, commands, *options):
    result = subprocess.run([DBG, rom, *options], input=commands, text=True, capture_output=True,
                            check=True)
    return [json.loads(row) for row in result.stdout.splitlines()]


class Debugger(unittest.TestCase):
    def test_persistent_state(self):
        with tempfile.TemporaryDirectory() as root:
            path=Path(root)/"checkpoint.fmstate"
            for rom, ticks in [('transfer.bin', 1000), ('interrupt.bin', 240), ('dual.bin', 500)]:
                prefix=f'run {ticks}\nsave {path}\n'
                first=debug(rom,prefix+'run 50000\nhash\nstate\n')
                second=debug(rom,f'restore {path}\nrun 50000\nhash\nstate\n')
                self.assertEqual(first[-3:],second[-3:])
                with self.assertRaises(subprocess.CalledProcessError):
                    debug('basic.bin',f'restore {path}\n')
                with path.open('r+b') as stream:
                    stream.truncate(128)
                with self.assertRaises(subprocess.CalledProcessError):
                    debug(rom,f'restore {path}\n')
                path.unlink()
        result=debug('basic.bin','when 0 8 0xbeef 2000\n')[0]
        self.assertEqual(result['reason'],'when')

    def test_step(self):
        commands = 'until 0 PRODUCE 200\nstep 0 100\nwatch 0x100000 500\npeek 0x100000 2\nstate\n'
        stop, step, watch, peek, state = debug('dual.bin',commands,'--map','dual.map')
        self.assertEqual(stop['reason'],'until')
        self.assertEqual(step['cpu'][0]['retired'],stop['cpu'][0]['retired']+1)
        self.assertEqual(watch['reason'],'watch')
        self.assertEqual(peek['bytes'],[255,15])
        self.assertGreater(state['cpu'][1]['retired'],stop['cpu'][1]['retired'])
        del state['reason'],watch['reason']
        self.assertEqual(state,watch)
        for address in ('0xf20304','0x13ffff','0x1000000'):
            with self.assertRaises(subprocess.CalledProcessError):
                debug('dual.bin',f'peek {address} 2\n')

    def test_profile(self):
        first = debug('interrupt.bin','profile 5000\nstate\n')
        self.assertEqual(first,debug('interrupt.bin','profile 5000\nstate\n'))
        self.assertEqual(len(first[0]['buses']),10)
        self.assertGreater(first[0]['buses'][1]['grants'],0)
        self.assertGreater(first[0]['cpu'][0]['full_pipe_ticks'],0)
        self.assertGreater(first[0]['cpu'][1]['retired'],0)
        self.assertEqual(first[1],debug('interrupt.bin','run 5000\nstate\n')[1])
        self.assertEqual(debug('dual.bin','step 1 2\n')[0]['reason'],'limit')

    def test_two_core_frames(self):
        start, profile, end = debug('furyos.bin','until 0 FRAME 60000000\nprofile 2400000\nstate\n',
                                    '--disk','Tidepool.f32','--map','demos/tidepool/tide.map')
        self.assertEqual(start['reason'],'until')
        self.assertEqual(profile['samples'],2205)
        self.assertGreater(profile['dma_busy_ticks'][2],0)
        for cpu in profile['cpu']:
            self.assertGreater(cpu['retired'],0)
            self.assertGreater(cpu['blocked_ticks'],0)
        self.assertEqual(end['cpu'][0]['fault'] | end['cpu'][1]['fault'],0)
        self.assertEqual(end['cpu'][0]['regs'][6],end['cpu'][1]['regs'][6])

    def test_boot(self):
        stop, peek, step, end = debug('furyos.bin',
            'until 0 0 48000000\npeek 0 4\nstep 0 12\nrun 3000000\n','--disk','Diagnostics.f32')
        self.assertEqual(stop['reason'],'until')
        self.assertEqual(peek['bytes'],[0,11,0,0])
        self.assertEqual(step['cpu'][0]['pc'],4)
        self.assertEqual(end['cpu'][0]['regs'][7],0x600d)


if __name__ == '__main__':
    unittest.main()
