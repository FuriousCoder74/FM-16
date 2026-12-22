.section PRAM
ldi r12,0
ldi r13,MODEL>>16
ldi r0,0
st r0,[r12],CURSOR-MODEL
st r0,[r12],PAL-MODEL
st r0,[r12],LIST-MODEL
st r0,[r12],LIST_H-MODEL
st r0,[r12],BACK-MODEL
ldi r0,0x0846
st r0,[r12],COLOR-MODEL
ldi r0,0x47ff
st r0,[r12],COLOR-MODEL
ldi r0,0xffff
st r0,[r12],COLOR-MODEL
ldi r0,(finish-commands)//2
st r0,[r12],WORDS-MODEL
ldi r0,1
st r0,[r12],SUBMIT-MODEL
poll:
ld r1,[r12],GPU-MODEL
cmp r1,r0
jz poll
ldi r2,2
cmp r1,r2
jnz failed
ldi r2,5
st r2,[r12],BACK_H-MODEL
st r0,[r12],MODE-MODEL
st r0,[r12],FLIP-MODEL
pending:
ld r1,[r12],FLIP-MODEL
cmp r1,r0
jz pending
ldi r7,0x600d
halt
failed:
ldi r7,0xdead
halt

.section VRAM
commands:
.word 1,10,0,5,320,200,320,0,0,0
.word 12,12,0,5,320,200,320,1,80,50,240,150
.word 10,12,0,5,320,200,320,2,80,149,239,50
.word 0,2
finish:
