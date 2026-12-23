"""Unroll fixed-size vector kernels for FuryASM. No scene data required."""
import math
import struct


def generate(folder):
    wave = [round(16384 * math.sin(i * math.tau / 1024)) for i in range(1024)]
    (folder / "sine.bin").write_bytes(struct.pack("<1024h", *wave))
    code = ['p3d_wave:', '.incbin "sine.bin"']
    emit = code.append
    # R0:R1, R2:R3 inputs and R4:R5 destination, DRAM pointers.
    for op in ("add", "sub", "cross", "dot", "compose", "transform"):
        emit(f"p3d_{op}:")
        for i in range(9 if op == "compose" else 1 if op == "dot" else 3):
            if op in ("add", "sub"):
                emit(f"ld r6,[r0],{2*i}\nld r7,[r2],{2*i}\n{op} r6,r7")
            elif op == "cross":
                j, k = 2*((i+1)%3), 2*((i+2)%3)
                emit(f"ld r6,[r0],{j}\nld r7,[r2],{k}\nmul r6,r7")
                emit(f"ld r7,[r0],{k}\nld r8,[r2],{j}\nmul r7,r8\nsub r6,r7")
            else:
                for k in range(3):
                    a = k if op == "dot" else 3*(i//3 if op == "compose" else i)+k
                    b = 3*k+i%3 if op == "compose" else k
                    emit(f"ld r6,[r0],{2*a}\nld r7,[r2],{2*b}\nmul r6,r7")
                    emit("mov r8,r6" if k == 0 else "add r8,r6")
                emit("mov r6,r8")
                if op != "dot":
                    emit("ldi r7,7\nsar r6,r7")
            emit(f"st r6,[r4],{2*i}")
        emit("ret")
    # Two-axis rotation, staged in Q7. Use the same kernel for normals.
    emit("p3d_euler:")
    for arg, off in ((0, 0), (1, 4)):
        emit(f"push r{arg}")
    for off in (4, 0):
        emit("pop r0\npush r0\ncall p3d_sin\nldi r1,7\nsar r0,r1")
        emit(f"st r0,[r10],P_ROT+{off}\npop r0\ncall p3d_cos\nldi r1,7\nsar r0,r1")
        emit(f"st r0,[r10],P_ROT+{off+2}")
    emit("ret\np3d_rotate:")
    for x, y, off in ((0, 2, 0), (1, 2, 4)):
        emit(f"ld r3,[r10],P_ROT+{off}\nld r4,[r10],P_ROT+{off+2}")
        emit(f"mov r5,r{x}\nmul r{x},r4\nmul r4,r{y}\nmul r{y},r3\nmul r5,r3")
        emit(f"add r{x},r{y}\nsub r4,r5\nldi r3,7\nsar r{x},r3\nsar r4,r3\nmov r{y},r4")
    emit("ret")
    # Signed bounding rectangle and viewport intersection, keep original vertices.
    emit("p3d_triangle:\nst r7,[r8],14\nldi r7,16")
    for axis, size in enumerate((320,200)):
        emit(f"ld r0,[r6],{2*axis}\nmov r1,r0")
        for j in (1,2):
            tag = f"p3d_bound_{axis}_{j}"
            emit(f"ld r2,[r6],{4*j+2*axis}\ncmp r2,r0\njge {tag}\nmov r0,r2\n{tag}:")
            emit(f"cmp r2,r1\njle {tag}_hi\nmov r1,r2\n{tag}_hi:")
        emit(f"ldi r2,0\ncmp r0,r2\njge p3d_low{axis}\nmov r0,r2\np3d_low{axis}:")
        emit(f"ldi r2,{size-1}\ncmp r1,r2\njle p3d_high{axis}\nmov r1,r2\np3d_high{axis}:")
        emit(f"sub r1,r0\njle p3d_empty\ninc r1\nst r1,[r8],{8+2*axis}\nmov r{4+axis},r0")
    emit("ldi r0,320\nst r0,[r8],12\nmul r0,r5\nadd r0,r4\nst r0,[r8],4")
    emit("ldi r0,11\nst r0,[r8]\nldi r0,14\nst r0,[r8],2")
    emit("ld r0,[r10],P_PAGE\nst r0,[r8],6")
    for j in range(6):
        emit(f"ld r0,[r6],{2*j}\nsub r0,r{4+j%2}\nst r0,[r8],{16+2*j}")
    emit("ldi r0,28\nadd r8,r0\np3d_empty:\nret")
    (folder / "kernels.inc").write_text("\n".join(code)+"\n")
