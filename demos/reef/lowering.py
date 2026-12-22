"""Small project-local extensions to the FuryCC backend for optimized Clang IR."""

import re

from compiler import gemini


class Function(gemini.Function):
    def instruction(self, s):
        s = re.sub(r"ptrtoint \(ptr (@\w+) to i16\)", r"\1", s)
        s = s.replace("inttoptr (i16 16384 to ptr)", "16384")
        s = re.sub(r"trunc (?:(?:nuw|nsw) )+", "trunc ", s)
        if " = freeze " in s:
            self.load(s.split()[-1])
            self.store(s.split()[0], s.split()[3])
            return
        if s.startswith("switch "):
            # Clang can synthesize wider switch selectors for loop exits.
            # Never silently take the default arm for an unsupported width.
            if not s.startswith("switch i16 "):
                raise ValueError("Reef expects a 16-bit switch selector: " + s)
            self.load(s.split(",")[0].split()[-1])
            for val, target in re.findall(r"i16 (-?\d+), label (\S+)", s):
                skip = self.label()
                self.code("ldi r1," + val, "cmp r0,r1", "jnz " + skip)
                self.edge(target)
                self.code(skip + ":")
            self.edge(s.split()[4])
            return
        super().instruction(s)

    def call(self, v, t, name, args):
        if name in ["llvm.abs.i16", "llvm.smin.i16", "llvm.smax.i16", "llvm.umin.i16", "llvm.umax.i16"]:
            self.load(gemini.operand(args[0]))
            ok = self.label()
            if name == "llvm.abs.i16":
                self.code("ldi r1,0", "cmp r0,r1", "jge " + ok, "neg r0")
            else:
                self.load(gemini.operand(args[1]), 1)
                op = {"smin": "jle", "smax": "jge", "umin": "jnc", "umax": "jc"}[name.split(".")[1]]
                self.code("cmp r0,r1", op + " " + ok, "mov r0,r1")
            self.code(ok + ":")
            self.store(v, t)
            return
        super().call(v, t, name, args)


gemini.Function = Function


def normalize(ir):
    return re.sub(r"switch [^\[]+\[[^\]]+\]", lambda m: " ".join(m[0].split()), ir)


def compact(asm):
    """Use R8:R9 for near globals. Frame slots are private and never escape
    except for explicit alloca storage (not used by this translation unit)."""
    asm = asm.replace("ldi r13,242\n", "ldi r13,242\nldi r8,0\nldi r9,16\n")
    asm = re.sub(r"ldi r4,(\d+)\nldi r5,16\n((?:ld|ld[b]) r0,)\[r4\],0\n", r"\2[r8],\1\n", asm)
    asm = re.sub(r"ldi r4,(\d+)\nldi r5,16\n((?:ldi? r0,[^\n]+\n)stb? r0,)\[r4\],0\n", r"\2[r8],\1\n", asm)
    asm = re.sub(r"ldi r0,(\d+)\nldi r1,242\nld r0,\[r0\]", r"ld r0,[r12],\1", asm)
    asm = re.sub(
        r"ldi r0,(\d+)\n(ldi? r1,[^\n]+\n)mov r2,r0\nldi r3,242\nst r1,\[r2\]", r"\2st r1,[r12],\1", asm
    )
    asm = asm.replace("push r0\npop r0\n", "")
    asm = re.sub(
        r"(st (r\d+),(\[r6\],\d+))\nld (r\d+),\3\n",
        lambda m: m[1] + "\n" + ("" if m[2] == m[4] else f"mov {m[4]},{m[2]}\n"),
        asm,
    )
    parts = re.split(r"(?=^fn\d+:)", asm, flags=re.M)
    for i, part in enumerate(parts):
        loads = set(re.findall(r"ld r\d+,\[r6\],(\d+)\n", part))
        parts[i] = re.sub(r"st r\d+,\[r6\],(\d+)\n", lambda m: m[0] if m[1] in loads else "", part)
    asm = "".join(parts)
    inv = dict(jz="jnz", jnz="jz", jc="jnc", jnc="jc", jl="jge", jge="jl", jg="jle", jle="jg")
    asm = re.sub(
        r"(j\w+) (\w+)\nldi r0,0\njmp (\w+)\n\2:\nldi r0,1\n\3:\nldi r5,1\nand r0,r5\ntest r0,r0\njz ",
        lambda m: inv[m[1]] + " ",
        asm,
    )
    asm = re.sub(
        r"(j\w+) (\w+)\njmp (\w+)\n\2:",
        lambda m: inv[m[1]] + " " + m[3] + "\n" + m[2] + ":" if m[1] in inv else m[0],
        asm,
    )
    asm = asm.replace("ldi r2,1\nadd r0,r2", "inc r0").replace("ldi r2,65535\nadd r0,r2", "dec r0")
    return asm
