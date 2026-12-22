; Native test disk. JOY low nibble selects a DMA activity ID.
; Fire A replaces all four custom frames and checks aperture readback.
.section PRAM
ldi r12,0
ldi r13,242
ldi r0,16
st r0,[r12],D3_SRC_H-MODEL
ldi r0,47
st r0,[r12],D3_DST_H-MODEL
ldi r0,4096
st r0,[r12],D3_LEN_H-MODEL
ldi r6,65535
poll:
ld r7,[r12],JOY-MODEL
cmp r6,r7
jz sleep
mov r6,r7
ldi r0,2
st r0,[r12],D3_CTRL-MODEL
ldi r0,16
test r7,r0
jz start_transfer
ldi r0,0
st r0,[r12],ICON_INDEX-MODEL
ldi r1,256
ldi r2,0xab89
upload:
st r2,[r12],ICON_DATA-MODEL
dec r1
jnz upload
ld r3,[r12],ICON_INDEX-MODEL
cmp r3,r1
jnz fail
ld r3,[r12],ICON_DATA-MODEL
cmp r2,r3
jnz fail
start_transfer:
ldi r0,12
shl r7,r0
ldi r0,45
or r7,r0
st r7,[r12],D3_CTRL-MODEL
sleep:
ldi r0,128
st r0,[r12],ACK0-MODEL
wait 128
jmp poll
fail:
halt
