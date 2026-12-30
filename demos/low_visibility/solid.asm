; Core 1 owns the Prism3D workspace between asm_begin and the page reply.
; Store yaw once per frame, Q6. The cannon can temporarily use another yaw.
asm_view:
ldi r10,0
ldi r11,16
st r0,[r10],46
st r1,[r10],48
ret

; World delta X,Z, packed height/fog, mesh ID. Mesh records contain
; vertex offsets compatible with p3d_clip, then signed plane and material.
asm_solid:
push r6
push r7
push r8
ldi r10,0
ldi r11,16
ld r8,[r10],32
st r0,[r10],34
st r1,[r10],36
mov r4,r2
ldi r5,8
sar r4,r5
st r4,[r10],44
ldi r4,255
and r2,r4
st r2,[r10],38
add r3,r3
; Table starts at byte zero of the second PRAM bank.
ldi r6,0
add r6,r3
ldi r7,1
lpm r6,[r6]
lpm r0,[r6]
st r0,[r10],50
ldi r0,0
st r0,[r10],52
inc r6
inc r6
ldi r4,P_VERT
ldi r5,16
solid_vertex:
; Add local offsets BEFORE rotation. Two tiles sharing a corner use
; identical multiply, shift and projection operations at every yaw.
lpm r0,[r6]
ld r1,[r10],34
add r0,r1
lpm r2,[r6],4
ld r1,[r10],36
add r2,r1
mov r1,r0
mov r3,r2
ld r7,[r10],46
mul r1,r7
mul r2,r7
ld r7,[r10],48
mul r0,r7
mul r3,r7
sub r0,r2
add r3,r1
mov r2,r3
ldi r7,1
lpm r1,[r6],2
ld r3,[r10],44
add r1,r3
ldi r3,6
shl r1,r3
add r6,r3
; Retain eighth-unit precision nearby. Divide the homogeneous triple
; together until X fits the signed multiply by 128 in p3d_project.
ldi r3,3
sar r0,r3
sar r1,r3
sar r2,r3
solid_scale:
ldi r3,255
cmp r0,r3
jg solid_halve
ldi r3,-255
cmp r0,r3
jge solid_store
solid_halve:
ldi r3,1
sar r0,r3
sar r1,r3
sar r2,r3
jmp solid_scale
solid_store:
st r0,[r4]
st r1,[r4],2
st r2,[r4],4
; Reuse the SDK sort area for projected vertices. A mesh crossing
; the near plane takes the full SDK clipping path instead.
call p3d_project
st r0,[r4],512
st r1,[r4],514
test r2,r2
jnz solid_advance
ldi r3,1
st r3,[r10],52
solid_advance:
ldi r3,6
add r4,r3
ld r3,[r10],50
dec r3
st r3,[r10],50
jnz solid_vertex

solid_face:
ldi r0,HUD_BASE-76
cmp r8,r0
jc model_done
lpm r0,[r6]
test r0,r0
jz model_done
; Cull in world space before projection. The plane normal points out.
lpm r0,[r6],6
ld r1,[r10],34
mul r0,r1
lpm r2,[r6],8
ld r1,[r10],44
mul r2,r1
add r0,r2
lpm r2,[r6],10
ld r1,[r10],36
mul r2,r1
add r0,r2
lpm r1,[r6],12
add r0,r1
jge solid_next
lpm r0,[r6],14
ld r1,[r10],38
add r0,r1
st r0,[r10],P_COLOR
ld r0,[r10],52
test r0,r0
jnz solid_clip
ldi r1,16
lpm r0,[r6],0
ld r2,[r0],512
ld r3,[r0],514
st r2,[r10],P_XY+0
st r3,[r10],P_XY+2
lpm r0,[r6],2
ld r2,[r0],512
ld r3,[r0],514
st r2,[r10],P_XY+4
st r3,[r10],P_XY+6
lpm r0,[r6],4
ld r2,[r0],512
ld r3,[r0],514
st r2,[r10],P_XY+8
st r3,[r10],P_XY+10
push r6
ldi r6,P_XY
ld r7,[r10],P_COLOR
call p3d_triangle
jmp solid_restore
solid_clip:
call p3d_clip
ldi r0,P_XY+12
cmp r4,r0
jl solid_next
push r6
push r4
ldi r6,P_XY
ldi r7,16
ld r0,[r6]
ld r1,[r6],2
st r0,[r6],16
st r1,[r6],18
ld r7,[r10],P_COLOR
call p3d_triangle
pop r4
ldi r0,P_XY+16
cmp r4,r0
jnz solid_restore
ldi r6,P_XY+8
ld r7,[r10],P_COLOR
call p3d_triangle
solid_restore:
pop r6
solid_next:
ldi r7,1
ldi r0,16
add r6,r0
jmp solid_face
