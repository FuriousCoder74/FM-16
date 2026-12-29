"""Exercise both launch paths on disposable disks without changing the installed ROM."""

from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "sdk"))
from struct import pack_into
import boot
import disk
import furyasm


def fixture(tmp):
    sections, symbols = furyasm.assemble(root / "firmware/boot.asm")
    rom = bytearray(Path("furyos.bin").read_bytes())
    assert rom == sections["ROM"]
    # Simulate an older ROM's unassigned INT 5 without a second release build.
    pack_into("<I", rom, 0x100 + (16 + 5) * 4, symbols["UNKNOWN_SERVICE"])
    (tmp / "legacy.bin").write_bytes(rom)
    # Nested INT 5 must fail. Check BOOT:/ refers to the child disk and
    # leave the file open to exercise normal exit cleanup. A key releases
    # the child, allowing the harness to change the desktop disk first.
    src = tmp / "child.asm"
    src.write_text(
        r"""
ldi r0,0xfde5
ldi r1,1
int 5
inc r0
jnz failed
ldi r0,9
ldi r2,0
ldi r3,16
int 3
test r0,r0
jnz failed
ldi r2,0xc000
ldi r3,19
st r1,[r2]
ldi r12,0
ldi r13,242
; Exercise a worker exit and a real IRQ with the return armed.
ldi r0,worker
st r0,[r12],BOOT_PC-MODEL
ldi r0,18
st r0,[r12],SP_H-MODEL
ldi r0,1
st r0,[r12],CORE_CTL-MODEL
worker_exit:
ld r0,[r12],CORE_STATUS-MODEL
test r0,r0
jnz worker_exit
ldi r0,7
ldi r2,frame_irq
ldi r3,0
int 2
test r0,r0
jnz failed
ldi r0,132
st r0,[r12],ACK0-MODEL
ldi r0,128
st r0,[r12],MASK0-MODEL
ei
wait 4
di
listen:
ldi r0,1024
st r0,[r12],ACK0-MODEL
ld r0,[r12],KEY-MODEL
test r0,r0
jg finish
jl listen
wait 1024
jmp listen
finish:
int 1
failed:
halt
frame_irq:
st r1,[r12],ACK0-MODEL
signal 0,4
ret
worker:
int 1
.section DRAM
.string "BOOT:/MARK\0"
"""
    )
    program = furyasm.assemble(src)[0]
    for v in (1, 2):
        (tmp / f"v{v}").write_bytes(boot.pack(program, version=v))
    marker = tmp / "mark"
    marker.write_bytes(b"floppy")
    desk = Path("FuryDesk.exe").read_bytes()
    floppy = disk.build(desk, [], set(), [f"CHILD.EXE={tmp / 'v1'}", f"MARK={marker}"])
    (tmp / "child.f32").write_bytes(floppy)
    marker.write_bytes(b"hard disk")

    # Use the SDK to install the same desktop and a nested v2 child.
    tool = [sys.executable, root / "sdk/furydisk.py"]
    hd = tmp / "blank.f256"
    subprocess.run(tool + ["create-hd", hd, "--label", "SYSTEM"], check=True)
    for command, path, *args in [
        ("add", "BOOT.EXE", "FuryDesk.exe"),
        ("mkdir", "APPS"),
        ("add", "APPS/CHILD.EXE", tmp / "v2"),
        ("add", "MARK", marker),
    ]:
        output = tmp / (path.split("/")[-1] + ".f256")
        subprocess.run(tool + [command, hd, path, *args, output], check=True)
        hd = output
    return hd, symbols


with TemporaryDirectory() as folder:
    tmp = Path(folder)
    hd, labels = fixture(tmp)
    subprocess.run([sys.argv[1], "--launch", tmp, hd, str(labels["HANDOFF_COMMIT"])], check=True)
