; Binary turns -> Q2.14. R1:R2:R3 scratch.
p3d_cos:
ldi r1,16384
add r0,r1
p3d_sin:
ldi r1,6
shr r0,r1
add r0,r0
ldi r2,p3d_wave
ldi r3,0
add r2,r0
lpm r0,[r2]
ret

; Signed product R0*R1 -> R1:R0. Decompose into signed high and
; unsigned low octets. Accumulate each shifted cross term with carry.
p3d_wide:
ldi r5,8
mov r2,r0
sar r2,r5
mov r3,r1
sar r3,r5
ldi r4,255
and r0,r4
and r1,r4
mov r4,r0
mul r4,r3
mul r0,r1
mul r1,r2
mul r2,r3
mov r3,r1
call p3d_partial
mov r4,r3
call p3d_partial
mov r1,r2
ret
p3d_partial:
mov r1,r4
sar r1,r5
add r2,r1
shl r4,r5
add r0,r4
jnc p3d_no_carry
inc r2
p3d_no_carry:
ret

; Near XYZ in R0,R1,R2. Camera coordinates limited to +/- 240.
; Positive Z away, positive Y up. Z < 32 returns R2 = 0.
p3d_project:
ldi r3,32
cmp r2,r3
jl p3d_hidden
ldi r3,128
mul r0,r3
mul r1,r3
div.s r0,r2
div.s r1,r2
ld r3,[r10],P_CX
add r0,r3
ld r3,[r10],P_CY
sub r3,r1
mov r1,r3
ret
p3d_hidden:
ldi r2,0
ret

; R0:R1 and R2:R3 point to vectors. Each delta has magnitude <= 100.
p3d_distance2:
ldi r4,0
ldi r5,3
p3d_dist_loop:
ld r6,[r0]
ld r7,[r2]
sub r6,r7
mul r6,r6
add r4,r6
inc r0
inc r0
inc r2
inc r2
dec r5
jnz p3d_dist_loop
mov r0,r4
ret

; Normalize a vector in place to Q7. Scale small vectors before
; integer square root to reduce relative error. Norm <= 100.
p3d_unit:
ld r2,[r0]
ld r3,[r0],2
ld r4,[r0],4
mov r5,r2
or r5,r3
or r5,r4
jz p3d_zero
p3d_length:
mov r5,r2
mul r5,r2
mov r6,r3
mul r6,r3
add r5,r6
mov r6,r4
mul r6,r4
add r5,r6
ldi r6,4096
cmp r5,r6
jc p3d_sqrt
add r2,r2
add r3,r3
add r4,r4
jmp p3d_length
p3d_sqrt:
ldi r6,64
p3d_root_loop:
inc r6
mov r7,r6
mul r7,r6
cmp r5,r7
jc p3d_root_loop
dec r6
ldi r7,7
shl r2,r7
shl r3,r7
shl r4,r7
div.s r2,r6
div.s r3,r6
div.s r4,r6
st r2,[r0]
st r3,[r0],2
st r4,[r0],4
ldi r0,0
ret
p3d_zero:
ldi r0,1
ret

; Inverse camera: R0:R1 world point, R2:R3 eye position, R4:R5
; destination. Preload inverse pitch/yaw by calling p3d_euler.
p3d_camera:
push r4
push r5
call p3d_sub
ld r0,[r4]
ld r1,[r4],2
ld r2,[r4],4
call p3d_rotate
pop r5
pop r4
st r0,[r4]
st r1,[r4],2
st r2,[r4],4
ret
