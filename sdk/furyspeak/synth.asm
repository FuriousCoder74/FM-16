; asm_formant(offset, target[4], glottal period, sine table)
; DRAM 11:0000 is private to the producer until completion is sent.
asm_formant:
push r6
push r7
push r8
push r9
push r12
push r13
mov r8,r3
mov r5,r2
mov r10,r1
ldi r11,16
ld r2,[r10]
ld r3,[r10],2
ld r4,[r10],4
ld r12,[r10],6
ldi r1,17
ldi r9,16
test r12,r12
jnz fs_noise
; Sum of two decaying sinusoidal impulse responses. Phase wraps in Q0.16.
fs_pulse:
ldi r6,0
ldi r7,0
mov r10,r5
fs_tone:
add r6,r2
add r7,r3
ldi r13,8
mov r11,r6
shr r11,r13
add r8,r11
ldb r12,[r8]
sub r8,r11
mov r11,r7
shr r11,r13
add r8,r11
ldb r13,[r8]
sub r8,r11
ldi r11,60
sub r13,r11
sub r12,r11
ldi r11,1
sar r13,r11
add r12,r13
mov r13,r5
sub r13,r10
ldi r11,4
shr r13,r11
sar r12,r13
stb r12,[r0]
inc r0
dec r4
jz fs_done
dec r10
jnz fs_tone
jmp fs_pulse
fs_noise:
ldi r6,3917
mov r7,r12
ldi r11,1
shr r7,r11
ldi r13,0xb400
fs_rand:
shr r6,r11
jnc fs_bit
xor r6,r13
fs_bit:
mov r10,r6
and r10,r12
sub r10,r7
stb r10,[r0]
inc r0
dec r4
jnz fs_rand
fs_done:
pop r13
pop r12
pop r9
pop r8
pop r7
pop r6
ret

