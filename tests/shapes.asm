.section ROM
ldi r12,0
ldi r13,242
ldi r0,commands&65535
st r0,[r12],D0_SRC-MODEL
ldi r0,240
st r0,[r12],D0_SRC_H-MODEL
ldi r0,32
st r0,[r12],D0_DST_H-MODEL
ldi r0,end_list-commands
st r0,[r12],D0_LEN-MODEL
ldi r0,5
st r0,[r12],D0_CTRL-MODEL
wait 8
ldi r0,(end_list-commands)//2
st r0,[r12],WORDS-MODEL
ldi r0,1
st r0,[r12],SUBMIT-MODEL
poll:
ld r1,[r12],GPU-MODEL
cmp r1,r0
jz poll
halt
commands:
.word 10,12,512,0,8,8,8,7,-4,-4,7,7
.word 11,14,640,0,8,8,8,9,0,0,8,0,0,8
.word 9,24,768,0,8,8,8,512,0,8,8,8
.word 0,-1,0,0,0,7,0,0,0,1,0,0
.word 0,2
end_list:
