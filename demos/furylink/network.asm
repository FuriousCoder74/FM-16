.section PRAM
ldi r12,0
ldi r13,242
call clear_screen
ldi r10,heading_text
call say
again:
ldi r0,7
call find_port
jnz failure
ldi r0,1
st r0,[r6],12
ld r0,[r6],36
ldi r1,8
test r0,r1
jnz failure
ldi r2,0
ldi r3,16
ld r0,[r6],60
st r0,[r2],10
ld r0,[r2],14
inc r0
st r0,[r2],14
; Packet transfer uses DMA 2 in both directions.
ldi r0,0
st r0,[r12],D2_SRC-MODEL
st r0,[r12],D2_LEN_H-MODEL
ldi r0,16
st r0,[r12],D2_SRC_H-MODEL
st r0,[r12],D2_LEN-MODEL
add r0,r6
st r0,[r12],D2_DST-MODEL
st r7,[r12],D2_DST_H-MODEL
ldi r0,37
call move_packet
jnz failure
ldi r0,16
st r0,[r6],34
ldi r0,2
st r0,[r6],12
ldi r5,10000
receive:
ld r0,[r6],8
ldi r1,8
cmp r0,r1
jz response
dec r5
jnz receive
jmp failure
response:
ldi r0,14
add r0,r6
st r0,[r12],D2_SRC-MODEL
st r7,[r12],D2_SRC_H-MODEL
ldi r0,16
st r0,[r12],D2_DST-MODEL
st r0,[r12],D2_DST_H-MODEL
ldi r0,13
call move_packet
jnz failure
ld r0,[r2],30
ld r1,[r2],14
cmp r0,r1
jnz failure
ld r0,[r2],20
ld r1,[r2],10
cmp r0,r1
jnz failure
ldi r10,ok_text
jmp report
failure:
ldi r10,bad_text
report:
call say
call key_press
ldi r1,27
cmp r0,r1
jnz again
int 1
move_packet:
ldi r1,32
st r1,[r12],ACK0-MODEL
st r0,[r12],D2_CTRL-MODEL
wait 32
ld r0,[r12],D2_ERR-MODEL
test r0,r0
ret
.include "common.inc"
heading_text: .string "FURYLINK ETHERNET   10 MBPS   RETURN RETEST   ESC EXIT\n\0"
ok_text: .string "LINK UP   LOCAL ECHO REPLY VERIFIED\n\0"
bad_text: .string "CHECK ADAPTER AND CABLE   NO REPLY\n\0"
.section DRAM
.word 0x4602,0x164d,0xfe00,0x4602,0x164d,0,0xb588,0
