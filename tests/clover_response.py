"""Measure the FM-16 line output from a guest playing four PCM sine bursts."""
import math
import struct
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import wave

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'sdk'))
from cloverplay import DEFAULT, RATE, START, encode, preview_disk

def measure(build):
    frequencies=(1000,6000,8000,10000)
    length=RATE//5
    data=bytes(round(96*math.sin(2*math.pi*f*i/RATE))&255
               for f in frequencies for i in range(length))
    with TemporaryDirectory() as directory:
        tmp=Path(directory)
        disk=tmp/'sines.f32'
        disk.write_bytes(preview_disk(tmp,data,True,encode(DEFAULT)))
        print('cutoff',*frequencies,'Hz (dB relative to bypass)')
        for mode in ('off','6000','7000','8000','9000'):
            wav=tmp/'line.wav'
            subprocess.run([build/'fm16',build/'furyos.bin','96000000','--disk',disk,
                            '--audio',wav,'--output-filter',mode],check=True,stdout=subprocess.DEVNULL)
            with wave.open(str(wav)) as line:
                assert line.getparams()[:3]==(2,2,RATE)
                power=[]
                for i in range(len(frequencies)):
                    line.setpos(START+i*length+441)
                    samples=struct.iter_unpack('<h',line.readframes(length-882))
                    power.append(sum(x*x for x, in samples))
                line.setpos(START+len(data)+RATE//4)
                tail=line.readframes(4096)
                assert tail==bytes(4096*4)
            if mode=='off':
                reference=power
            print(mode,*(round(10*math.log10(a/b),2) for a,b in zip(power,reference)))

if __name__=='__main__':
    measure(Path(sys.argv[1] if len(sys.argv)>1 else 'build'))
