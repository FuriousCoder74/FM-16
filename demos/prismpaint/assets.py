"""Four 16px animation cels, map entries and XOR lookup table."""
import colorsys
import toolbar
from pathlib import Path
from struct import pack
import sys

root = Path(sys.argv[1])
frames = bytearray()
for i in range(4):
    for y in range(16):
        for x in range(16):
            dx,dy = x-7,y-6-min(i,4-i)
            color = 9 if dx*dx+dy*dy < 30 else 1
            if dy == -1 and dx in (-2,2):
                color = 0
            if dy == 2 and abs(dx) < 3:
                color = 6
            frames.append(color)
(root/'frames.art').write_bytes(frames)
(root/'scene.map').write_bytes(b''.join(pack('<HH',(x+y)%4,0) for y in range(12) for x in range(12)))
(root/'mix.lut').write_bytes(bytes(i^j for i in range(256) for j in range(256)))

# Leave the Tidepool indices intact. Follow them with a neutral ramp
# and thirteen rows of hues from bright pastels through dark shades.
palette = bytearray(Path(sys.argv[2]).read_bytes()[:64])
for y in range(14):
    for x in range(16):
        rgb = colorsys.hsv_to_rgb(x/16, min(1,y/6), 1-max(0,y-6)/9) if y else (x/15,)*3
        r,g,b = (round(component*top) for component,top in zip(rgb,(31,63,31)))
        palette.extend(pack('<H',(r<<11)|(g<<5)|b))
(root/'paint.pal').write_bytes(palette)

(root/'canvas.inf').write_bytes(pack('<4sHH', b'PP01', 320, 200))
(root/'large.img').write_bytes(bytes(256000))
toolbar.build(root, palette)
