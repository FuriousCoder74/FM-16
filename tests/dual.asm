.section ROM
ldi r12,0
ldi r13,242
ldi r0,worker&65535
st r0,[r12],16
ldi r0,240
st r0,[r12],18
ldi r0,19
st r0,[r12],22
ldi r0,1
st r0,[r12],24
ldi r4,0
ldi r5,16
ldi r2,4096
produce:
st r2,[r4]
send r4
send r5
recv r3
cmp r3,r2
jnz fail
dec r2
jnz produce
ldi r0,0
st r0,[r4]
send r0
call increment
recv r0
ld r8,[r4]
halt
fail: ldi r8,65535
halt
worker:
ldi r2,4096
consume:
recv r4
recv r5
ld r3,[r4]
send r3
dec r2
jnz consume
recv r0
call increment
send r0
halt
increment:
ldi r2,4000
retry:
ld r0,[r4]
mov r1,r0
inc r1
cas r0,[r4],r1
jnz retry
dec r2
jnz retry
ret
