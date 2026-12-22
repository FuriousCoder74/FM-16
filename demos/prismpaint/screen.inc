screen:
ldi r0,5
ldi r2,4
int 4
ldi r0,0
st r0,[r12],PAL-MODEL
st r0,[r12],CURSOR-MODEL
ldi r1,0x1084
st r1,[r12],COLOR-MODEL
ldi r1,0xbfff
st r1,[r12],COLOR-MODEL
st r0,[r12],D3_DST-MODEL
; Fixed-source fills must read a DMA-visible zero word.
ldi r2,256
ldi r3,16
st r0,[r2]
st r3,[r12],D3_SRC_H-MODEL
st r2,[r12],D3_SRC-MODEL
ldi r1,32
st r1,[r12],D3_DST_H-MODEL
ldi r1,256000&65535
st r1,[r12],D3_LEN-MODEL
ldi r1,3
st r1,[r12],D3_LEN_H-MODEL
ldi r1,64
st r1,[r12],ACK0-MODEL
ldi r1,13
st r1,[r12],D3_CTRL-MODEL
wait 64
ldi r8,15392
ldi r9,32
ldi r11,0
ret
