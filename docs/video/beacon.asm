.section PRAM
ldi r12,0
ldi r13,MODEL>>16
ldi r0,0
st r0,[r12],CURSOR-MODEL
st r0,[r12],SPRITES-MODEL
st r0,[r12],SPRITES_H-MODEL
st r0,[r12],TILES_H-MODEL
st r0,[r12],PAL-MODEL
ldi r0,0x1010
st r0,[r12],COLOR-MODEL
ldi r0,0x31b6
st r0,[r12],COLOR-MODEL
ldi r0,17
st r0,[r12],PAL-MODEL
ldi r0,0xff80
st r0,[r12],COLOR-MODEL
ldi r0,0xffff
st r0,[r12],COLOR-MODEL
ldi r0,16
st r0,[r12],TILES-MODEL
ldi r0,1
st r0,[r12],MODE-MODEL
st r0,[r12],TILE_COUNT-MODEL
st r0,[r12],SPRITE_COUNT-MODEL
ldi r6,0
animate:
ldi r0,128
st r0,[r12],ACK0-MODEL
wait 128
ldi r0,17
st r0,[r12],PAL-MODEL
ldi r0,0xff80
ldi r1,32
test r6,r1
jz paint
ldi r0,0x07ff
paint:
st r0,[r12],COLOR-MODEL
inc r6
jmp animate

.section VRAM
; One packed sprite, one opaque wrapping map.
.word 0x1101,156,96,36,0,0x0100,0,0
.word 0x5003,0,0,32,0,68,0,0x0101
.word 0,0
.byte 0,0x01,0x10,0, 0,0x01,0x10,0
.byte 0,0x12,0x21,0, 0x11,0x22,0x22,0x11
.byte 0x11,0x22,0x22,0x11, 0,0x12,0x21,0
.byte 0,0x01,0x10,0, 0,0x01,0x10,0
.byte 0x10,0,0,0
.org 0x200064
