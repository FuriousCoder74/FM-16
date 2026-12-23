; R6 near XY array, R7 ink. Signed hardware line clipping.
p3d_line:
st r7,[r8],14
ldi r7,16
ldi r0,10
st r0,[r8]
ldi r0,12
st r0,[r8],2
ldi r0,0
st r0,[r8],4
ld r0,[r10],P_PAGE
st r0,[r8],6
ldi r0,320
st r0,[r8],8
st r0,[r8],12
ldi r0,200
st r0,[r8],10
ld r0,[r6]
st r0,[r8],16
ld r0,[r6],2
st r0,[r8],18
ld r0,[r6],4
st r0,[r8],20
ld r0,[r6],6
st r0,[r8],22
ldi r0,24
add r8,r0
ret

; Append 10-word byte operation from PRAM template R0. A high
; word of 65535 selects the target framebuffer.
p3d_blit:
ldi r1,0
ldi r2,10
p3d_copy:
lpm r3,[r0]
st r3,[r8]
inc r0
inc r0
inc r8
inc r8
dec r2
jnz p3d_copy
ld r2,[r8],-14
inc r2
jnz p3d_fixed
ld r2,[r10],P_PAGE
st r2,[r8],-14
p3d_fixed:
ret

p3d_finish:
ldi r0,0
st r0,[r8]
ldi r0,2
st r0,[r8],2
ldi r0,P_LIST-4
sub r8,r0
mov r0,r8
ret

; Blocking DMA0, near source R0, VRAM bank zero destination R1,
; byte count R2. R0 returns DMA error.
p3d_upload:
st r0,[r12],D0_SRC-MODEL
st r1,[r12],D0_DST-MODEL
st r2,[r12],D0_LEN-MODEL
ldi r0,16
st r0,[r12],D0_SRC_H-MODEL
ldi r0,32
st r0,[r12],D0_DST_H-MODEL
ldi r0,0
st r0,[r12],D0_LEN_H-MODEL
ldi r0,8
st r0,[r12],ACK0-MODEL
ldi r0,5
st r0,[r12],D0_CTRL-MODEL
wait 8
ld r0,[r12],D0_ERR-MODEL
ret
p3d_submit:
; R2 is byte count from finish.
ldi r0,P_LIST
ldi r1,0
call p3d_upload
test r0,r0
jnz p3d_return
st r0,[r12],LIST-MODEL
st r0,[r12],LIST_H-MODEL
ldi r0,1
shr r2,r0
st r2,[r12],WORDS-MODEL
st r0,[r12],SUBMIT-MODEL
p3d_wait:
ld r0,[r12],GPU-MODEL
ldi r1,1
cmp r0,r1
jz p3d_wait
dec r0
dec r0
p3d_return:
ret
p3d_present:
ldi r0,0
st r0,[r12],BACK-MODEL
ld r0,[r10],P_PAGE
st r0,[r12],BACK_H-MODEL
ldi r0,128
st r0,[r12],ACK0-MODEL
ldi r0,1
st r0,[r12],FLIP-MODEL
p3d_latch:
wait 128
ld r0,[r12],FLIP-MODEL
test r0,r0
jnz p3d_latch
ret
