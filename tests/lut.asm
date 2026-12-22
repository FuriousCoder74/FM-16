.section ROM
; Build the non-linear lookup table and two input planes in guest code.
ldi r12,0
ldi r13,242
ldi r4,0
ldi r5,16
ldi r6,0
ldi r7,17
ldi r3,8
build:
mov r1,r4
shr r1,r3
stb r1,[r4]
stb r4,[r6]
mul r1,r4
st r1,[r12],LUT_DATA-MODEL
inc r6
inc r4
jnz build
st r5,[r12],D0_SRC_H-MODEL
ldi r0,32
st r0,[r12],D0_DST_H-MODEL
ldi r0,2
st r0,[r12],D0_LEN_H-MODEL
ldi r0,5
st r0,[r12],D0_CTRL-MODEL
wait 8
ldi r0,list_data&65535
st r0,[r12],D0_SRC-MODEL
ldi r0,240
st r0,[r12],D0_SRC_H-MODEL
ldi r0,34
st r0,[r12],D0_DST_H-MODEL
ldi r0,24
st r0,[r12],D0_LEN-MODEL
st r4,[r12],D0_LEN_H-MODEL
ldi r0,8
st r0,[r12],ACK0-MODEL
ldi r0,5
st r0,[r12],D0_CTRL-MODEL
wait 8
ldi r0,2
st r0,[r12],LIST_H-MODEL
ldi r0,12
st r0,[r12],WORDS-MODEL
ldi r0,1
st r0,[r12],SUBMIT-MODEL
poll:
ld r1,[r12],GPU-MODEL
cmp r0,r1
jz poll
halt
list_data:
.word 3,10,0,1,256,256,256,0,0,256,0,2
