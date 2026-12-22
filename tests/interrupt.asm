.section ROM
jmp main
.org 0xf00120
.word handler&65535,240
.org 0xf00500
main:
ldi r12,0
ldi r13,242
ldi r0,32
fill:
send r0
dec r0
jnz fill
trysend r0
jc bad
pipestat r6
ldi r1,77
tryrecv r1
jc bad
ldi r0,256
st r0,[r12],MASK0-MODEL
ldi r0,100
st r0,[r12],TIMER0-MODEL
ldi r0,1
st r0,[r12],TIMER_CTL0-MODEL
ei
send r1
recv r7
wait 4
ldi r0,3
st r0,[r12],CORE_CTL-MODEL
wait 32768
pipestat r8
ldi r9,1
bad: halt
handler:
inc r10
ldi r0,256
st r0,[r12],ACK0-MODEL
ldi r0,peer&65535
st r0,[r12],BOOT_PC-MODEL
ldi r0,240
st r0,[r12],PC_H-MODEL
ldi r0,19
st r0,[r12],SP_H-MODEL
ldi r0,1
st r0,[r12],CORE_CTL-MODEL
iret
peer:
ldi r0,32
drain:
recv r2
cmp r2,r0
jnz bad
dec r0
jnz drain
recv r2
send r2
signal 0,4
halt
