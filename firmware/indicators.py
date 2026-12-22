"""Prism's fixed 16x16 four-frame indicator artwork, packed high nibble first."""
INK, WHITE, BLUE, CYAN, GOLD, RED, GREEN, SLATE = range(8)


def frame(kind, phase):
    pixels = [[INK]*16 for _ in range(16)]

    def box(x, y, w, h, color):
        assert 0 <= x <= x+w <= 16 and 0 <= y <= y+h <= 16
        for row in pixels[y:y+h]:
            row[x:x+w] = [color]*w

    # Dark backplate and a light bevel keep the icon legible on any screen.
    box(1, 0, 14, 16, WHITE)
    box(0, 1, 16, 14, WHITE)
    box(1, 1, 14, 14, INK)
    if kind == 1:  # Disk with a gold index mark and a trailing reflection
        for y in range(1, 15):
            for x in range(1, 15):
                u, v = 2*x-15, 2*y-15
                for _ in range(phase):
                    u, v = v, -u
                radius = u*u+v*v
                if radius <= 170:
                    color = BLUE if radius > 98 else SLATE
                    if u >= 1 and v < 0:
                        color = GOLD if u <= -v else WHITE
                    elif u < 0 and v < u:
                        color = CYAN
                    if radius <= 26:
                        color = WHITE if radius > 4 else INK
                    pixels[y][x] = color
    elif kind == 2:  # Eighth notes
        y = [3, 2, 3, 4][phase]
        box(5, y, 8, 2, CYAN)
        for x in (5, 11):
            box(x, y, 2, 8, CYAN)
            box(x-2, y+6, 4, 3, WHITE if phase == 2 else GOLD)
    elif kind == 3:  # Speaker
        box(2, 6, 4, 4, WHITE)
        for i in range(3):
            box(5+i, 5-i, 1, 6+2*i, CYAN)
        for i in range(phase):
            box(9+2*i, 6-i, 1, 4+2*i, GOLD)
    elif kind == 4:  # Moving sun
        box(2, 2, 12, 12, BLUE)
        box(2+3*phase, 3, 3, 3, GOLD)
        for i in range(12):
            height = max(6-abs(i-3), 8-abs(i-9))
            box(i+2, 14-height, 1, height, GREEN)
    elif kind == 5:  # Film strip
        for y in range(2, 14):
            offset = (y+phase*2)%8
            if offset%4 < 2:
                for x in (2, 12):
                    box(x, y, 2, 1, WHITE)
            if offset:
                box(5, y, 6, 1, CYAN if offset < 3 else BLUE)
    elif kind == 6:  # Chip
        for i in range(4):
            box(3+3*i, 2, 1, 12, WHITE)
        box(2, 4, 12, 8, SLATE)
        box(3+3*phase, 5, 1, 6, GREEN)
    elif kind in (7, 8):  # Send and receive
        x = 6+2*phase
        box(x-4, 7, 5, 2, CYAN)
        for i in range(5):
            box(x-i, 7-i, 2, 1, GOLD)
            box(x-i, 8+i, 2, 1, GOLD)
        if kind == 8:
            pixels = [row[::-1] for row in pixels]
    elif kind == 9:  # Network
        box(4, 7, 8, 2, BLUE)
        for x in (2, 10):
            box(x, 5, 4, 6, CYAN)
        box(4+2*phase, 7, 2, 2, GOLD)
    elif kind == 10:  # Printer
        box(4, 2, 8, 5, WHITE)
        box(2, 5, 12, 6, BLUE)
        box(4, 9, 8, 2+phase, WHITE)
        box(10, 6, 2, 1, GREEN)
    elif kind == 11:  # Camera
        box(4, 3, 4, 2, WHITE)
        box(2, 5, 12, 8, SLATE)
        box(5, 6, 6, 6, CYAN)
        box(6, 7, 4, 4, INK)
        box(6+phase, 7, 1, 2, WHITE)
        box(11, 4, 2, 2, GOLD if phase==3 else RED)
    elif kind == 12:  # Hourglass
        for y in (2, 13):
            box(3, y, 10, 1, WHITE)
        for i in range(5):
            box(3+i, 3+i, 10-2*i, 1, GOLD if i>=phase else SLATE)
            box(3+i, 12-i, 10-2*i, 1, GOLD if i<phase else SLATE)
    elif kind == 13:  # Save
        box(2, 2, 12, 12, BLUE)
        box(4, 2, 8, 4, WHITE)
        box(9, 2, 2, 3, INK)
        box(4, 8, 8, 6, WHITE)
        box(4, 10, 2+2*phase, 2, GREEN)
    elif kind == 14:  # Reserved artwork. The selector remains inactive.
        for y in range(1, 15):
            for x in range(1, 15):
                radius = (abs(2*x-15) + abs(2*y-15)) // 2
                if radius in (2, 4, 6):
                    pixels[y][x] = (CYAN, BLUE, SLATE, WHITE)[(phase-radius//2) % 4]
    elif kind == 15:  # Custom slot reset image: a twinkling four-point star.
        reach = (4, 6, 5, 3)[phase]
        for y in range(1, 15):
            for x in range(1, 15):
                u, v = sorted((abs(2*x-15)//2, abs(2*y-15)//2))
                if v + 2*u <= reach:
                    pixels[y][x] = WHITE if u+v < 3 else GOLD
        for x, y in ((3, 3), (12, 3), (12, 12), (3, 12)):
            if phase == 1:
                box(x-1, y, 3, 1, CYAN)
                box(x, y-1, 1, 3, CYAN)
            box(x, y, 1, 1, (CYAN, WHITE, BLUE, SLATE)[phase])
    return bytes(row[x]*16+row[x+1] for row in pixels for x in range(0, 16, 2))


def indicators():
    for kind in range(1, 16):
        frames = [frame(kind, phase) for phase in range(4)]
        assert len(set(frames)) == 4
        yield from b''.join(frames)
