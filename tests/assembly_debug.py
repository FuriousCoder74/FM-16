"""End-to-end assembly debugger tests using the normal loader and disk format."""

import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SDK = ROOT / "sdk"
EXAMPLES = ROOT / "docs/system/examples"
DBG = sys.argv.pop(1)
sys.path.insert(0, str(SDK))
import furyasm


def debug(commands, rom="furyos.bin", options=(), success=True):
    result = subprocess.run(
        [DBG, rom, *options], input=commands, text=True, capture_output=True, timeout=30
    )
    if (result.returncode == 0) != success:
        raise AssertionError(result.stderr + result.stdout[-1000:])
    return [json.loads(line) for line in result.stdout.splitlines()]


class AssemblyDebug(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.image = self.root / "test.f32"
        self.sidecar = self.root / "test.fmdebug.json"
        self.options = ["--disk", self.image, "--debug-map", self.sidecar]

    def pack(self, source, *options):
        subprocess.run(
            [
                sys.executable,
                SDK / "disk.py",
                *options,
                source,
                self.image,
                "--debug-map",
                self.sidecar,
                "--rom",
                "furyos.bin",
            ],
            check=True,
        )
        return json.loads(self.sidecar.read_text())

    def test_upper_bank(self):
        source = self.root / "large.asm"
        source.write_text("ldi r0,0\nldi r1,2\njmpr [r0]\n.org 0x20000\nupper: halt\n")
        self.pack(source, "--exe-version", "2")
        _, hit = debug("break add 0 UPPER\ncontinue 70000000\n", options=self.options)
        self.assertEqual((hit["reason"], hit["cpu"][0]["pc"]), ("breakpoint", 0x20000))
        with self.image.open("r+b") as image:
            image.seek(512 + 2 * 40)
            image.write(b"\xff\xff")
        debug("state\n", options=self.options, success=False)
        with self.image.open("r+b") as image:
            image.seek(512 + 2 * 40)
            image.write((41).to_bytes(2, "little"))
            image.seek(73 * 512 + 0x20000)
            image.write(b"!")
        debug("state\n", options=self.options, success=False)

    def test_hello(self):
        self.pack(EXAMPLES / "hello.asm")
        plain = self.root / "plain.f32"
        subprocess.run([sys.executable, SDK / "disk.py", EXAMPLES / "hello.asm", plain], check=True)
        self.assertEqual(plain.read_bytes(), self.image.read_bytes())
        _, hit, step, dis, end = debug(
            "break source hello.asm:2 0\ncontinue 50000000\nstep 0\ndisasm 0 7\nrun 3000000\n",
            options=self.options,
        )
        self.assertEqual((hit["reason"], hit["cpu"][0]["pc"]), ("breakpoint", 0))
        self.assertEqual(step["cpu"][0]["pc"], 4)
        self.assertEqual(dis["instructions"][1]["line"], 3)
        self.assertEqual(dis["instructions"][-1]["symbol"], "GREETING")
        self.assertEqual(end["cpu"][0]["fault"], 0)
        for token in ("GREETING", "2", "1", "0x100000", "hello.asm:8"):
            result = debug(f"break add 0 {token}\n", options=self.options, success=False)
            self.assertIn("error", result[0])

    def test_square(self):
        self.pack(EXAMPLES / "square.asm")
        _, hit, step, show = debug(
            "break add 1 WORKER\ncontinue 50000000\nstep 1\ncursor 0 SHOW 10000\n",
            options=self.options,
        )
        self.assertEqual((hit["reason"], hit["core"]), ("breakpoint", 1))
        self.assertEqual(step["cpu"][1]["regs"][0], 12)
        self.assertGreater(step["cpu"][0]["retired"], hit["cpu"][0]["retired"])
        self.assertEqual(show["cpu"][0]["regs"][7], 144)

    def rom(self, source):
        asm = self.root / "guest.asm"
        asm.write_text(".section ROM\n" + source)
        payload, _ = furyasm.assemble(asm)
        rom = asm.with_suffix(".bin")
        rom.write_bytes(payload["ROM"])
        return rom

    def test_map_identity_and_includes(self):
        source = self.root / "test.asm"
        source.write_text(
            '.section PRAM\nstart: ldi r1,2\n.include "body.asm"\n.include "body.asm"\n'
            'halt\n.section DRAM\nmsg: .string "a;b"\n'
        )
        (self.root / "body.asm").write_text("\tinc r1 ; same line twice\n")
        data = self.pack(source)
        self.assertEqual([x["kind"] for x in data["symbols"]], ["code", "data"])
        self.assertEqual(data["lines"][0]["column"], 8)
        self.assertEqual(data["lines"][-1]["bytes"], 3)
        commands = "break source body.asm:1 both\nbreak list\ndisasm START 4\n"
        _, items, dis = debug(commands, options=self.options)
        self.assertEqual(items["items"][0]["addresses"], [4, 6])
        self.assertEqual(dis["instructions"][1]["source"], "\tinc r1 ; same line twice")
        with self.image.open("r+b") as disk:
            disk.seek(-1, 2)
            disk.write(b"!")
        debug("symbols list\n", options=self.options)
        debug("state\n", "dual.bin", self.options, success=False)
        with self.image.open("r+b") as disk:
            disk.seek(73 * 512)
            disk.write(b"!")
        debug("state\n", options=self.options, success=False)

    def test_replay_exact_boundary(self):
        # The store retires in arbitration, just before a fetch on the same tick.
        state = self.root / "fetch.fmstate"
        _, hit, saved, _, h1, restored, _, h2 = debug(
            f"break add 0 0xf00016\ncontinue 500\nsave {state}\nrun 5000\nhash\n"
            f"restore {state}\nrun 5000\nhash\n",
            "transfer.bin",
        )
        self.assertEqual((hit["pending_step"], hit["cpu"][0]["stage"]), (1, 1))
        self.assertEqual(saved["cpu"], restored["cpu"])
        self.assertEqual(h1, h2)
        self.assertEqual(h1, debug(f'run {5000 + hit["ticks"]}\nhash\n', "transfer.bin")[-1])

    def test_calls_and_interrupts(self):
        _, over, trap, out, fault = debug(
            "until 0 0xf00522 500\nnext 0\nstep 0\nout 0 2000\ncontinue 500\n", "basic.bin"
        )
        self.assertEqual((over["reason"], over["pc"]), ("next", 0xF00526))
        self.assertEqual(trap["pc"], 0xF00550)
        self.assertEqual((out["reason"], out["pc"]), ("out", 0xF0052A))
        self.assertEqual(out["cpu"][0]["regs"][6], 2)
        self.assertEqual((fault["reason"], fault["pc"]), ("fault", 0xF0052A))
        rom = self.rom(
            "ldi r0,f&65535\nldi r1,240\ncallr [r0]\nhalt\n"
            "f: ldi r2,3\ncall recurse\nret\nrecurse: dec r2\njz done\ncall recurse\ndone: ret\n"
        )
        bad, _, step = debug("out 0\nuntil 0 0xf00008 100\nnext 0 1000\n", rom)
        self.assertEqual(bad["reason"], "uncertain-stack")
        self.assertEqual(
            (step["reason"], step["pc"], step["cpu"][0]["regs"][2]), ("next", 0xF0000A, 0)
        )

    def test_bounded_block(self):
        for instruction in ("wait 0", "recv r0", "send r0"):
            full = "send r0\n" * 32 if instruction == "send r0" else ""
            rom = self.rom(full + instruction + "\nhalt\n")
            result = debug("run 300\nstep 0 30\n", rom)[1]
            self.assertEqual((result["reason"], result["elapsed"]), ("blocked", 30))
            self.assertEqual(result["cpu"][0]["wait"], instruction.split()[0].upper())

    def test_shared_pc_and_peer_preemption(self):
        # Both cores execute the same loop. A hit on one never masks the other.
        rom = self.rom(
            """ldi r12,0
ldi r13,242
ldi r0,loop&65535
st r0,[r12],BOOT_PC-MODEL
ldi r0,240
st r0,[r12],PC_H-MODEL
ldi r0,19
st r0,[r12],SP_H-MODEL
ldi r0,1
st r0,[r12],CORE_CTL-MODEL
loop: inc r7
jmp loop
"""
        )
        _, hit1, _, hit2, peer = debug(
            "break add 1 0xf00028 if R7==1\ncontinue 1000\nbreak add both 0xf00028\n"
            "continue 1000\nstep 1 100\n",
            rom,
        )
        self.assertEqual((hit1["core"], hit1["cpu"][1]["regs"][7]), (1, 1))
        self.assertEqual((hit2["core"], hit2["id"]), (1, 2))
        self.assertEqual((peer["reason"], peer["core"]), ("breakpoint", 0))

    def test_watches_inspection_trace(self):
        _, cpu, _, dma, _, _, events = debug(
            "watch add write 0x100001 1 cpu0\ncontinue 200\nwatch add write 0x200001 1 dma\n"
            "continue 1000\ntrace start dma0 4\nrun 2000\ntrace stop\n",
            "transfer.bin",
        )
        for hit, actor, address in ((cpu, "cpu0", 0x100000), (dma, "dma0", 0x200000)):
            t = hit["transaction"]
            self.assertEqual(
                (t["actor"], t["address"], t["size"], t["old"], t["value"]),
                (actor, address, 2, 0, 0xABBA),
            )
        self.assertEqual(len(events["events"]), 4)
        self.assertGreater(events["lost"], 0)
        self.assertTrue(all(e["actor"] == "dma0" for e in events["events"]))
        names = ["system", "pipes", "dma", "prism", "clover", "disk", "input", "link"]
        inspect = "".join("device " + name + "\n" for name in names)
        result = debug(
            "run 1000\nhash\n" + inspect + "regs 0\nwords 0x100000 4\nhash\n", "transfer.bin"
        )
        self.assertEqual(result[1], result[-1])
        self.assertEqual(result[-2]["words"][0], 0xABBA)
        bad = debug(
            "hash\nbreak add 0 0 if word[0xf20304]==0\nwords 1 2\nhash\n", "dual.bin", success=False
        )
        self.assertEqual(bad[0], bad[-1])
        self.assertIn("error", bad[1])
        self.assertIn("error", bad[2])

    def test_repeat_and_trace(self):
        rom = self.rom("inc r0\njmp 0xf00000\n")
        _, one, two, _, _, trace, _, after = debug(
            "break add both 0xf00000\ncontinue 100\ncontinue 100\ntrace start cpu0 3\n"
            "run 100\ntrace stop\nbreak del 1\nhash\n",
            rom,
        )
        self.assertEqual((one["ticks"], two["cpu"][0]["regs"][0]), (0, 1))
        self.assertEqual(len(trace["events"]), 3)
        self.assertTrue(any(e["registers"] for e in trace["events"]))
        self.assertEqual(debug(f'run {100+two["ticks"]}\nhash\n', rom)[-1], after)

    def test_replay_with_input(self):
        events = self.root / "input.txt"
        events.write_text("30 key 65 1\n100 key 65 0\n200 mouse 11 4 0\n")
        save = self.root / "partial.fmstate"
        result = debug(
            f"run 50\nsave {save}\nrun 5000\nhash\nrestore {save}\n"
            "run 5000\nhash\nreset\nrun 5050\nhash\n",
            "dual.bin",
            ["--replay", events],
        )
        self.assertEqual(result[3], result[6])
        self.assertEqual(result[3], result[9])
        self.assertNotEqual(result[3], debug("run 5050\nhash\n", "dual.bin")[-1])

    def test_prism(self):
        _, hit = debug("watch add write 0x200200 1 prism\ncontinue 50000\n", "shapes.bin")
        self.assertEqual(hit["transaction"]["actor"], "prism")
        self.assertEqual(hit["transaction"]["value"], 7)

    def test_decode(self):
        rom = self.root / "decode.bin"
        expected = []
        code = bytearray()
        for opcode, fmt in enumerate(furyasm.ops.values()):
            for mode in range(1 + (fmt in ("math", "mem"))):
                word = opcode << 10 | mode
                text, size = furyasm.decode(word, 3, 0xF00000 + len(code))
                expected.append((text, size * 2))
                code.extend(word.to_bytes(2, "little"))
                if size == 2:
                    code.extend(b"\x03\x00")
        rom.write_bytes(code)
        rows = debug(f"disasm 0xf00000 {len(expected)}\n", rom)[0]["instructions"]
        self.assertEqual([(r["text"], r["bytes"]) for r in rows], expected)


if __name__ == "__main__":
    unittest.main()
