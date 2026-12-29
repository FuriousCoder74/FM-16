"""Assemble a separate launch-preview ROM. Never patch the release binary."""

from pathlib import Path
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "sdk"))
import furyasm
from outputs import write_output


def assemble_preview():
    inputs = set()
    gaps = []
    _, base = furyasm.assemble(HERE / "boot.asm", inputs=inputs, padding=gaps)
    inputs.add(HERE / "handoff.inc")
    with TemporaryDirectory() as folder:
        root = Path(folder)
        for path in inputs:
            (root / path.name).write_bytes(path.read_bytes())

        # Same-width call sites keep all monitor and interrupt addresses stable.
        # Refuse to generate a preview if the integration points have changed.
        def hook(name, old, new):
            path = root / name
            text = path.read_text()
            if text.count(old) != 1:
                raise ValueError(f"Review launch preview hook in {name}: {old}")
            path.write_text(text.replace(old, new))

        hook(
            "vectors.inc",
            "device_service&65535,240,unknown_service&65535",
            "device_service&65535,240,handoff&65535",
        )
        hook("boot.asm", ".org 0xf03800", '.include "handoff.inc"\n.org 0xf03800')
        hook("boot.asm", "call chime", "call handoff_reset")
        hook("boot.asm", "ready:\nldi r10,prompt&65535", "ready:\ncall handoff_clear")
        hook("exit.inc", "warm_prompt:\nldi r10,prompt&65535", "warm_prompt:\ncall handoff_exit")
        hook("files.inc", "run_entry:\ncall fs_chain", "run_entry:\ncall handoff_candidate")
        hook("loader.inc", "call startup_commit", "call handoff_commit")
        rest = []
        sections, symbols = furyasm.assemble(root / "boot.asm", padding=rest)
    if len(sections["ROM"]) != 32768 or any(symbols[k] != v for k, v in base.items()):
        raise ValueError("Preview changed ROM layout")
    free = sum(size for _, _, size in rest)
    used = sum(size for _, _, size in gaps) - free
    print(f"Launch preview uses {used} bytes, {free} bytes of padding remain")
    return sections["ROM"], symbols, inputs


if __name__ == "__main__":
    rom, _, sources = assemble_preview()
    write_output(Path(sys.argv[1]), rom, sources | {HERE / "preview.py"})
