.section ROM
jmp start
.org 0xf00138
.word fault&65535,240
.org 0xf00140
.word routine&65535,240
.org 0xf00144
.word nested&65535,240
.org 0xf00500
start:
ldi r0,65535
inc r0
jnc bad
jnz bad
ldi r1,32767
inc r1
jl bad
ldi r2,65535
div.s r1,r2
jl bad
call sum
int 0
div r1,r0
.word 0xffff
ldi r4,0
ldi r5,0
st r1,[r4]
ldi r4,1
ldi r5,16
ld r1,[r4]
ldi r8,0xbeef
halt
bad: halt
sum: push r1
pop r3
ret
routine: int 1
inc r6
iret
nested: inc r6
iret
fault:
inc r7
ld r9,[r14],2
inc r9
inc r9
st r9,[r14],2
iret
