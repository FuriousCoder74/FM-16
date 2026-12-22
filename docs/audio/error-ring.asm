; Standalone audition ROM. The production monitor would use a nonblocking
; timer and respect the active Clover patch and score.
.section ROM
ldi r12,0
ldi r13,242
ldi r0,208
st r0,[r12],MASTER-MODEL
ldi r0,143*16
st r0,[r12],V0_FREQ_A-MODEL
ldi r0,161*16
st r0,[r12],V0_FREQ_B-MODEL
ldi r0,0x33
st r0,[r12],V0_WAVES-MODEL
; Ring modulation multiplies the two pulse waves, bypassing MIX.
ldi r0,128
st r0,[r12],V0_PAN-MODEL
ldi r0,64
st r0,[r12],V0_FILTER-MODEL
ldi r0,44
st r0,[r12],V0_ATTACK-MODEL
ldi r0,2047
st r0,[r12],V0_SUSTAIN-MODEL
ldi r0,110
st r0,[r12],V0_RELEASE-MODEL
ldi r2,2205
call until_sample
call buzz
ldi r2,6174
call until_sample
call buzz
halt
buzz:
ldi r0,0x21
st r0,[r12],V0_GATE-MODEL
ldi r0,2205
add r2,r0
call until_sample
ldi r0,0x22
st r0,[r12],V0_GATE-MODEL
ret
until_sample:
ld r1,[r12],SAMPLES-MODEL
cmp r1,r2
jl until_sample
ret
