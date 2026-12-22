; Orbit · guest draws a luminous square. R8/R9 position.
ldi r12,0
ldi r13,242
ldi r0,4
st r0,[r12],MODE-MODEL
ldi r0,0
st r0,[r12],PAL-MODEL
ldi r0,0x0846
st r0,[r12],COLOR-MODEL
ldi r0,0x3ffb
st r0,[r12],COLOR-MODEL
ldi r0,0xfbea
st r0,[r12],COLOR-MODEL
ldi r0,0x194c
st r0,[r12],COLOR-MODEL
ldi r0,2
st r0,[r12],SPRITE_COUNT-MODEL
ldi r0,32
st r0,[r12],TILES-MODEL
ldi r0,1
st r0,[r12],TILE_COUNT-MODEL
st r0,[r12],FRONT_H-MODEL
st r0,[r12],CURSOR-MODEL
ldi r4,0
ldi r5,16
; Clear the boot screen with a fixed word source.
ldi r0,0
st r0,[r4]
st r4,[r12],D0_SRC-MODEL
st r5,[r12],D0_SRC_H-MODEL
; The ROM console leaves DMA 0 pointing at its last glyph. Clear from 0x210000.
st r4,[r12],D0_DST-MODEL
ldi r0,33
st r0,[r12],D0_DST_H-MODEL
ldi r0,256000&65535
st r0,[r12],D0_LEN-MODEL
ldi r0,3
st r0,[r12],D0_LEN_H-MODEL
ldi r0,8
st r0,[r12],ACK0-MODEL
ldi r0,13
st r0,[r12],D0_CTRL-MODEL
wait 8
st r4,[r12],D0_LEN_H-MODEL
ldi r0,1
st r0,[r4]
ldi r0,10
st r0,[r4],2
ldi r0,14
st r0,[r4],8
st r0,[r4],10
ldi r0,640
st r0,[r4],12
ldi r0,0
st r0,[r4],16
st r0,[r4],18
st r0,[r4],20
ldi r0,2
st r0,[r4],22
ldi r0,15
st r0,[r12],LIST_H-MODEL
ldi r0,12
st r0,[r12],WORDS-MODEL
st r4,[r4],32
st r4,[r4],34
ldi r0,512
ld r0,[r12],MEDIA_GEN-MODEL
st r0,[r4],36
ldi r8,310
ldi r9,190
frame:
ldi r0,128
st r0,[r12],ACK0-MODEL
wait 128
ldi r10,0
call paint
ld r6,[r12],JOY-MODEL
; Held WASD and space are combined with the joystick. Click to steer.
ldi r0,87
st r0,[r12],KEY_INDEX-MODEL
ld r1,[r12],KEY_DOWN-MODEL
or r6,r1
ldi r0,83
st r0,[r12],KEY_INDEX-MODEL
ld r1,[r12],KEY_DOWN-MODEL
ldi r0,1
shl r1,r0
or r6,r1
ldi r0,65
st r0,[r12],KEY_INDEX-MODEL
ld r1,[r12],KEY_DOWN-MODEL
ldi r0,2
shl r1,r0
or r6,r1
ldi r0,68
st r0,[r12],KEY_INDEX-MODEL
ld r1,[r12],KEY_DOWN-MODEL
ldi r0,3
shl r1,r0
or r6,r1
ldi r0,32
st r0,[r12],KEY_INDEX-MODEL
ld r1,[r12],KEY_DOWN-MODEL
ldi r0,4
shl r1,r0
or r6,r1
ld r0,[r12],BUTTONS-MODEL
ldi r1,0
cmp r0,r1
jz stick
ld r8,[r12],MX-MODEL
ld r9,[r12],MY-MODEL
ldi r1,6
sub r8,r1
sub r9,r1
ldi r1,16
or r6,r1
stick:
ldi r7,1
test r6,r7
jz south
dec r9
dec r9
south:
ldi r7,2
test r6,r7
jz west
inc r9
inc r9
west:
ldi r7,4
test r6,r7
jz east
dec r8
dec r8
east:
ldi r7,8
test r6,r7
jz bound
inc r8
inc r8
bound:
ldi r7,0
cmp r8,r7
jge xmax
ldi r8,626
xmax: ldi r7,626
cmp r8,r7
jle ymin
ldi r8,0
ymin: ldi r7,0
cmp r9,r7
jge ymax
ldi r9,386
ymax: ldi r7,386
cmp r9,r7
jle action
ldi r9,0
action:
ldi r10,1
ldi r7,240
test r6,r7
jz draw
inc r10
; Fire over either star to collect it. Switch the scene via disk channel 3.
ld r0,[r4],32
ldi r1,0
cmp r0,r1
jnz dusk
ldi r1,240
ldi r2,196
call near
jz capture
ldi r1,384
ldi r2,196
call near
jnz draw
jmp capture
dusk:
ldi r1,96
ldi r2,84
call near
jz capture
ldi r1,534
ldi r2,308
call near
jnz draw
capture:
ld r0,[r4],32
ldi r1,1
xor r0,r1
st r0,[r4],32
ld r2,[r4],34
inc r2
st r2,[r4],34
ldi r1,4
mul r0,r1
ldi r1,200
add r0,r1
ldi r1,0
ldi r2,32
ldi r3,0x1001
call drive
ldi r0,12544
st r0,[r12],V3_FREQ_A-MODEL
ldi r0,9408
st r0,[r12],V3_FREQ_B-MODEL
ldi r0,32
st r0,[r12],V3_ATTACK-MODEL
ldi r0,3500
st r0,[r12],V3_DECAY-MODEL
ldi r0,0
st r0,[r12],V3_SUSTAIN-MODEL
ldi r0,1
st r0,[r12],V3_GATE-MODEL
; Preserve the other bytes of SCORE.DAT. Never save after a media change.
ld r0,[r12],MEDIA-MODEL
ldi r1,3
cmp r0,r1
jnz draw
ldi r0,208
ldi r1,1024
ldi r2,16
ldi r3,1
call drive
jnz draw
ld r0,[r4],1024
ldi r1,0x524f
cmp r0,r1
jnz draw
ld r0,[r4],1026
ldi r1,0x5442
cmp r0,r1
jnz draw
ld r0,[r4],34
ld r1,[r4],1028
cmp r0,r1
jle draw
st r0,[r4],1028
ld r0,[r12],MEDIA_GEN-MODEL
ld r1,[r4],36
cmp r0,r1
jnz draw
save_score:
ldi r0,208
ldi r1,1024
ldi r2,16
ldi r3,2
call drive
draw: call paint
jmp frame

paint:
; 640*y = 128*(5*y)
mov r0,r9
ldi r1,5
mul r0,r1
mov r2,r0
ldi r1,9
shr r2,r1
ldi r1,7
shl r0,r1
add r0,r8
jnc offset
inc r2
offset:
inc r2
st r0,[r4],4
st r2,[r4],6
st r10,[r4],14
st r4,[r12],D0_SRC-MODEL
st r5,[r12],D0_SRC_H-MODEL
st r4,[r12],D0_DST-MODEL
ldi r0,47
st r0,[r12],D0_DST_H-MODEL
ldi r0,24
st r0,[r12],D0_LEN-MODEL
ldi r0,8
st r0,[r12],ACK0-MODEL
ldi r0,5
st r0,[r12],D0_CTRL-MODEL
wait 8
ldi r0,1
st r0,[r12],SUBMIT-MODEL
busy:
ld r1,[r12],GPU-MODEL
cmp r0,r1
jz busy
ret
near:
sub r1,r8
sub r2,r9
ldi r0,-7
cmp r1,r0
jl miss
cmp r2,r0
jl miss
ldi r0,13
cmp r1,r0
jg miss
cmp r2,r0
jg miss
cmp r0,r0
ret
miss: ldi r0,0
inc r0
ret
drive:
st r0,[r12],LBA-MODEL
st r1,[r12],TARGET-MODEL
st r2,[r12],TARGET_H-MODEL
ldi r0,3
st r0,[r12],CHANNEL-MODEL
ldi r0,1
st r0,[r12],SECTORS-MODEL
ldi r0,512
st r0,[r12],ACK0-MODEL
st r3,[r12],DISK-MODEL
wait 512
ld r0,[r12],DISK_STATUS-MODEL
ldi r1,2
cmp r0,r1
ret
