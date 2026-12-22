.section PRAM
jmp normal
jmp file_test
normal:
ldi r12,0
ldi r13,242
ldi r7,0xdead
; Test media status and bounded DMA through the ROM ABI.
ldi r0,0
int 4
ldi r0,3
cmp r0,r1
jnz finish
ldi r2,0
ldi r3,16
ldi r4,100
ldi r5,16
ldi r6,2
ldi r7,0
ldi r0,4
int 4
ldi r7,0xdead
test r0,r0
jnz finish
ld r0,[r4]
ldi r1,0x4554
cmp r0,r1
jnz finish
; Reject fault-vector replacement.
ldi r0,14
ldi r2,tick_handler
ldi r3,0
int 2
test r0,r0
jz finish
; A VBLANK must preempt a blocked WAIT. An unregistered software
; signal should mask itself rather than branch to zero.
ldi r0,7
int 2
test r0,r0
jnz finish
ldi r6,0
ldi r0,132
st r0,[r12],ACK0-MODEL
st r0,[r12],MASK0-MODEL
signal 0,4
ei
wait 32768
di
ld r0,[r12],MASK0-MODEL
ldi r1,128
cmp r0,r1
jnz finish
ldi r1,1
cmp r6,r1
jnz finish
ldi r0,7
ldi r2,0
int 2
int 239
inc r0
jnz finish
; Leave graphics, a pending flip, a timer and a waiting peer running.
ldi r0,peer
st r0,[r12],BOOT_PC-MODEL
ldi r0,19
st r0,[r12],SP_H-MODEL
ldi r0,1
st r0,[r12],CORE_CTL-MODEL
st r0,[r12],MODE-MODEL
st r0,[r12],FLIP-MODEL
st r0,[r12],TIMER0-MODEL
ldi r0,3
st r0,[r12],TIMER_CTL0-MODEL
ldi r7,0x600d
finish:
int 1
tick_handler:
inc r6
st r1,[r12],ACK0-MODEL
signal 0,32768
ret
peer:
recv r0
halt

; Use a separate entry in a copy for the file service tests.
file_test:
ldi r7,0xf001
ldi r0,7
ldi r2,0
ldi r3,16
ldi r4,2100
int 3
test r0,r0
jnz finish
ldi r0,2100
cmp r1,r0
jnz finish
inc r7
ldi r0,3
ldi r2,2047
ldi r3,0
int 3
test r0,r0
jnz finish
inc r7
ldi r0,2
ldi r2,20
ldi r3,16
ldi r4,3
int 3
test r0,r0
jnz finish
inc r7
ldi r0,4
int 3
test r0,r0
jnz finish
ldi r0,0
ldi r2,0
ldi r3,16
int 3
test r0,r0
jnz finish
inc r7
ldi r0,3
ldi r2,2047
ldi r3,0
int 3
test r0,r0
jnz finish
ldi r0,1
ldi r2,31
ldi r3,16
int 3
test r0,r0
jnz finish
inc r7
ldi r2,32
ldi r3,16
ld r0,[r2]
ldi r1,0x6342
cmp r0,r1
jnz finish
ldi r0,3
ldi r2,1536
ldi r3,0
int 3
test r0,r0
jnz finish
inc r7
ldi r0,5
ldi r2,512
ldi r3,48
ldi r4,512
int 3
test r0,r0
jnz finish
poll_file:
ldi r0,6
int 3
ldi r1,2
cmp r0,r1
jz poll_file
test r0,r0
jnz finish
ldi r7,0x600d
int 1
.section DRAM
.string "TEST.DAT\0"
.org 0x100014
.string "aBc"
