"""Check the app disk layout and round-trip signed sound and color channels."""
import sys
import struct
import tempfile
import wave
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'sdk'))
import disk
import furycapture
import prism

volume = bytearray(Path('FuryCamera.f32').read_bytes())
slot = disk.tree(volume)['CLIP.FCL']
assert slot['bytes'] == 684612
start = disk.cluster_offset(slot['clusters'][0])
struct.pack_into('<4s7H', volume, start, b'FCL1', 160, 100, 1, 20, 44100, 22050, 10)
volume[start+512:start+518] = prism.words([0xf800, 0x07e0, 0x001f])
volume[start+640512:start+640515] = bytes([128, 0, 127])
with tempfile.TemporaryDirectory() as tmp:
    folder = Path(tmp)/'take'
    furycapture.export(volume, 'clip.fcl', folder)
    assert len(list(folder.glob('*.png'))) == 20
    assert prism.png((folder/'00.png').read_bytes())[2][:3] == [0xf800, 0x07e0, 0x001f]
    with wave.open(str(folder/'audio.wav')) as sound:
        assert sound.getframerate() == 22050 and sound.getnframes() == 44100
        assert sound.readframes(3) == bytes([0, 128, 255])
for bad in (bytes(512), volume[start:start+640513]):
    try:
        furycapture.decode(bad)
    except ValueError:
        continue
    raise AssertionError('accepted incomplete clip')
