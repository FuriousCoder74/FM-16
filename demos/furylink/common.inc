.include "probe.inc"
key_press:
ld r0,[r12],KEY-MODEL
ldi r1,0
cmp r0,r1
jle key_press
ret

; Preserve application state around the FuryOS console.
say:
push r2
push r3
push r4
push r5
push r6
push r7
ldi r11,0
int 0
pop r7
pop r6
pop r5
pop r4
pop r3
pop r2
ret

put_char:
ldi r1,10
cmp r0,r1
jz emit_lf
ldi r1,32
cmp r0,r1
jl put_done
ldi r1,95
cmp r0,r1
jle show_char
ldi r0,63
show_char:
ldi r10,glyphs-64
add r10,r0
add r10,r0
jmp say
emit_lf:
ldi r10,lf
jmp say
put_done:
ret

; Fixed zero source to clear the indexed console via real DMA.
clear_screen:
ldi r0,0
st r0,[r12],D0_DST-MODEL
ldi r2,1000
ldi r3,16
st r0,[r2]
st r3,[r12],D0_SRC_H-MODEL
mov r0,r2
st r0,[r12],D0_SRC-MODEL
ldi r0,32
st r0,[r12],D0_DST_H-MODEL
ldi r0,256000&65535
st r0,[r12],D0_LEN-MODEL
ldi r0,3
st r0,[r12],D0_LEN_H-MODEL
ldi r0,8
st r0,[r12],ACK0-MODEL
ldi r0,13
st r0,[r12],D0_CTRL-MODEL
wait 8
ldi r0,0
st r0,[r12],D0_LEN_H-MODEL
ldi r8,7712
ldi r9,32
ret
lf: .word 10
glyphs:
.word 32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47
.word 48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63
.word 64,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79
.word 80,81,82,83,84,85,86,87,88,89,90,91,92,93,94,95
