.section PRAM
ldi r12,0
ldi r13,242
ldi r0,worker&65535
st r0,[r12],BOOT_PC-MODEL
ldi r0,worker>>16
st r0,[r12],PC_H-MODEL
ldi r0,0
st r0,[r12],BOOT_SP-MODEL
ldi r0,18                ; worker stack starts at 120000
st r0,[r12],SP_H-MODEL
ldi r0,1
st r0,[r12],CORE_CTL-MODEL
ldi r0,12
send r0
recv r7
ldi r1,144
cmp r7,r1
ldi r10,bad
jnz show
ldi r10,good
show:
ldi r11,0                ; both strings are below 010000
int 0
int 1
worker:
recv r0
mul r0,r0
send r0
halt
good: .string "12 SQUARED IS 144\n\0"
bad:  .string "CHECK THE REPLY\n\0"
