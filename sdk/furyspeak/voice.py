"""FurySpeak US English mini-lexicon. Formant targets in Hz, durations in ms."""

import math

# Uppercase vowels, lowercase consonants. Frication bandwidth is controlled
# by the noise mask. A zero mask selects glottal excitation.
phones = {
    "A": (740, 1200, 94),
    "E": (535, 1870, 85),
    "I": (390, 2010, 70),
    "Y": (270, 2290, 94),
    "O": (500, 850, 95),
    "U": (310, 810, 81),
    "V": (660, 1250, 80),
    "R": (460, 1370, 76),
    "a": (805, 1610, 95),
    "e": (410, 2080, 65),
    "o": (570, 1020, 69),
    "i": (320, 2090, 43),
    "u": (330, 890, 49),
    "w": (310, 720, 50),
    "l": (350, 1100, 68),
    "r": (390, 1320, 67),
    "m": (220, 980, 75),
    "n": (250, 1590, 70),
    "g": (330, 1860, 37),
    "b": (255, 895, 38),
    "d": (295, 1690, 35),
    "z": (370, 2480, 65),
    "v": (330, 1300, 53),
    "y": (310, 2180, 42),
    "s": (0, 0, 90, 31),
    "S": (0, 0, 100, 127),
    "h": (0, 0, 47, 31),
    "f": (0, 0, 70, 31),
    "T": (0, 0, 50, 31),
    "p": (0, 0, 17, 63),
    "k": (0, 0, 26, 63),
    "t": (0, 0, 28, 31),
    " ": (0, 0, 58, 1),
    ".": (0, 0, 125, 1),
}
words = dict(
    zip(
        "ZERO ONE TWO THREE FOUR FIVE SIX SEVEN EIGHT NINE TEN ELEVEN TWELVE THIRTEEN FOURTEEN FIFTEEN SIXTEEN SEVENTEEN EIGHTEEN NINETEEN TWENTY THIRTY FORTY FIFTY SIXTY SEVENTY EIGHTY NINETY".split(),
        "zYroU wVn tU TrY fOR fAiv sIks sEvIn eit nAin tEn IlEvIn twElv TRTYn fORTYn fIfTYn sIksTYn sEvInTYn eiTYn nAinTYn twEntY TRtY fORtY fIftY sIkstY sEvIntY eitY nAintY".split(),
    )
)
words.update(
    HUNDRED="hVndrEd",
    MINUS="mAinVs",
    PERCENT="pRsEnt",
    INTRUDER="In trUdR",
    DETECTED="dI tEk tId",
    UNIT="yUnIt",
    LOST="lOst",
    SHIELD="SYld",
    FAILING="feilIn",
    STILL="stIl",
    LOCKED="lAkt",
    SECTOR="sEktR",
    OFFLINE="Of lAin",
    DATA="deita",
    THEFT="TEft",
    SECONDS="sEkVndz",
    ESCAPED="Iskeipt",
    TEST="tEst",
    OVER="OvR",
    WAITING="weitIn",
    FOR="fOr",
    ME="mY",
    BREACH="brYtS",
    STOP="stAp",
    THIEF="TYf",
    POWER="pAuR",
    CUT="kVt",
    DOOR="dOr",
    OPEN="opEn",
    SECURITY="sIkyoUrItY",
    YOU="yU",
    ARE="Ar",
    LATE="leit",
    ESCAPE="Iskeip",
    NOW="nAu",
    PLEASE="plYz",
    FAST="fast",
    HELLO="hEloU",
    WORLD="wRld",
    AI="ei Ai",
    FM="Ef Em",
)
letters = "AbkdEfghIdklmnOpkrstVvwkYz"


def header():
    def array(name, values, kind="unsigned"):
        return (
            "static const "
            + kind
            + " "
            + name
            + "[]={"
            + ",".join(map(str, values))
            + "};\n"
        )

    dictbytes = bytearray()
    for word, voice in words.items():
        assert set(voice) <= phones.keys()
        dictbytes.extend((word + "=" + voice + ";").encode())
    dictbytes.append(0)
    data = []
    for n in range(128):
        f, g, t, *mask = phones.get(chr(n), phones[" "])
        data.extend(
            [
                round(f * 65536 / 8000),
                round(g * 65536 / 8000),
                round(t * 1.16) * 8,
                mask[0] if mask else 0,
            ]
        )
    # A single cycle sine, biased by 60. No samples of speech are stored.
    return (
        array("fsDict", dictbytes, "unsigned char")
        + array("fsTable", data)
        + array(
            "fsSin",
            [round(60 + 58 * math.sin(i * math.tau / 256)) for i in range(256)],
            "unsigned char",
        )
        + array("fsABC", map(ord, letters), "unsigned char")
    )
