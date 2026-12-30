"""One control layout for both the desktop and disk editions."""

from furydesk import Button
from furydesk.art import FACE, GOLD, ICE, TEAL, WHITE, Tile


def calculator():
    keys = []
    for row, values in enumerate(
        [
            "NHK</*",
            "AB789-",
            "CD456+",
            "EF123=",
            "&|^~0",
        ]
    ):
        for col, key in enumerate(values):
            label = {
                "N": "DEC",
                "H": "HEX",
                "K": "AC",
                "<": "Back",
                "&": "AND",
                "|": "OR",
                "^": "XOR",
                "~": "NOT",
            }.get(key, key)
            face = GOLD if key == "=" else TEAL if key in "+-*/&|^~" else FACE
            keys.append(
                Button(
                    166 + 52 * col,
                    182 + 32 * row,
                    100 if key == "0" else 48,
                    28,
                    8 if key == "<" else key,
                    label,
                    face,
                )
            )
    keys.append(Button(418, 50, 56, 20, 27, "Close"))
    return keys


def calc_tiles():
    title = Tile(196, 14, TEAL)
    title.mark(0, 2)
    title.text(32, 4, "Calculator   /   16 bit", WHITE, True)
    yield "calc_title", title
    for i, c in enumerate("0123456789ABCDEF"):
        small = Tile(6, 8)
        small.text(0, 0, c, ICE)
        big = Tile(12, 16)
        for y in range(8):
            for x in range(6):
                big.rect(x * 2, y * 2, 2, 2, small.data[6 * y + x])
        yield "calc_digit_" + str(i), big
