"""Measure the native benchmark after ROM handoff, including time spent waiting."""
import json
import subprocess
import sys
import unittest

DBG = sys.argv.pop(1)


def run_guest():
    rows = subprocess.check_output([DBG,'furyos.bin','--disk','benchmark/disk.f32',
                                    '--map','benchmark/BOOT.map'],text=True,
                                   input='until 0 BENCHMARK_START 48000000\nprofile 28000000\nstate\n')
    return [json.loads(row) for row in rows.splitlines()]


class Benchmark(unittest.TestCase):
    def test_activity(self):
        start, profile, end = run_guest()
        self.assertEqual(start['reason'],'until')
        self.assertEqual([start,profile,end],run_guest())
        self.assertGreater(profile['dma_busy_ticks'][3],131072)
        self.assertGreater(profile['gpu_busy_ticks'],64000)
        self.assertGreater(profile['disk_busy_ticks'],3000000)
        self.assertGreater(profile['cpu'][1]['retired'],4096*4)
        self.assertGreater(profile['cpu'][0]['blocked_ticks'],0)
        self.assertEqual(end['video']['error'] | end['audio']['error'] | end['disk']['error'],0)
        for core in end['cpu']:
            self.assertEqual((core['fault'],core['outgoing']),(0,[]))
        self.assertEqual(end['cpu'][1]['stage'],0)
        self.assertTrue(end['cpu'][0]['blocked'])
        self.assertGreaterEqual(end['cpu'][0]['pc'],0xf00000)
        registers = end['cpu'][0]['regs']
        self.assertEqual(registers[7],0x600d)
        self.assertEqual(registers[14:],[0,20])
        self.assertTrue(all(v>0 for v in registers[1:7]))
        self.assertLessEqual(abs(registers[2]-2205),2)
        self.assertLessEqual(abs(registers[6]-round(.155*22050)),2)


if __name__ == '__main__':
    unittest.main()
