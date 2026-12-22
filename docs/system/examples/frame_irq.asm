.section PRAM
ldi r12,0
ldi r13,242
ldi r7,0xdead
ldi r0,7                 ; hardware vector for VBLANK
ldi r2,frame_irq
ldi r3,0
int 2
test r0,r0
jnz finish
ldi r0,132               ; clear frame and signal
st r0,[r12],ACK0-MODEL
ldi r0,128
st r0,[r12],MASK0-MODEL
ei
wait 4                   ; wake on the callback's signal
di
ldi r0,0
st r0,[r12],MASK0-MODEL
ldi r0,7
ldi r2,0
ldi r3,0
int 2                    ; remove the callback
ldi r7,0x600d
finish:
int 1
frame_irq:
st r1,[r12],ACK0-MODEL
signal 0,4
ret
