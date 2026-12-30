; FuryCC near ABI. r8:r9 = DRAM base, r12:r13 = MMIO.
; Near scratch: 0..31 cursors, 1024..2079 layer tables, 4096..16383 list.
asm_poll:
tryrecv r0
jc poll_done
ldi r0,0
poll_done:
ret

asm_palette:
mov r2,r0
ldi r3,16
ldi r0,0
st r0,[r12],PAL-MODEL
ldi r4,64
ink_loop:
ld r0,[r2]
st r0,[r12],COLOR-MODEL
inc r2
inc r2
dec r4
jnz ink_loop
ret

; start(page)
asm_start:
st r0,[r8],0
ldi r0,1056
st r0,[r8],2
ldi r0,4096
st r0,[r8],4
ret

; sprite(x,y,art in 64-byte units,flags). bit 14 selects UI surface.
asm_free:
ldi r0,2080
ld r1,[r8],2
sub r0,r1
ldi r1,4
shr r0,r1
ret

asm_sprite:
ld r4,[r8],2
ldi r5,2080
cmp r4,r5
jc spr_done
ldi r5,16
st r0,[r4],2
st r1,[r4],4
ldi r0,6
shl r2,r0
st r2,[r4],6
ldi r1,16384
test r3,r1
jnz spr_ui
ldi r0,4
spr_ui:
st r0,[r4],8
st r3,[r4]
ldi r0,0
st r0,[r4],10
ld r0,[r8],6
st r0,[r4],12
ldi r0,15
st r0,[r4],14
add r4,r5
st r4,[r8],2
spr_done:
ret

; maps(foreground template, camera, fan angle index, parallax background)
asm_maps:
push r3
ldi r3,24
mul r2,r3
ldi r3,24576
add r2,r3
st r2,[r8],6
pop r3
ldi r2,11
shl r3,r2
shl r0,r2
ldi r2,0x105
st r2,[r8],1024
ldi r2,0x205
st r2,[r8],1040
st r1,[r8],1042
ldi r2,1
shr r1,r2
st r1,[r8],1026
ldi r2,0
st r2,[r8],1028
st r2,[r8],1044
st r2,[r8],1034
st r2,[r8],1050
st r3,[r8],1030
ldi r2,30720
add r0,r2
st r0,[r8],1046
ldi r2,14
st r2,[r8],1032
st r2,[r8],1048
ldi r2,7
st r2,[r8],1036
st r2,[r8],1052
ldi r2,0xc20
st r2,[r8],1038
ldi r2,0xc28
st r2,[r8],1054
ret

; append rectangle(dst, w, h, ink), or negative ink for sky/beam/panel
asm_rect:
ld r4,[r8],4
ldi r5,16
st r0,[r4],4
ld r0,[r8]
st r0,[r4],6
st r1,[r4],8
st r2,[r4],10
ldi r0,320
st r0,[r4],12
ldi r1,10
st r1,[r4],2
ldi r0,0
st r0,[r4],16
st r0,[r4],18
cmp r3,r0
jge rect_fill
ldi r1,-3
cmp r3,r1
jnz rect_sky
ldi r0,6
st r0,[r4],6
ldi r0,64
st r0,[r4],12
ldi r3,2
jmp rect_fill
rect_sky:
; -2 selects the light mask. -4..-8 select the sector panorama.
ldi r1,2
st r1,[r4],16
ldi r0,-2
cmp r3,r0
jnz panorama
ldi r0,40960
ldi r2,96
inc r1
jmp rect_copy
panorama:
ldi r0,-4
sub r0,r3
ldi r2,2
cmp r0,r2
jl sky_offset
sub r0,r2
ldi r2,13
st r2,[r4],16
sky_offset:
ldi r2,20480
mul r0,r2
ldi r2,320
rect_copy:
st r0,[r4],14
st r2,[r4],18
jmp rect_end
rect_fill:
st r3,[r4],14
ldi r1,1
rect_end:
st r1,[r4]
ldi r0,20
add r4,r0
st r4,[r8],4
ret

; text(dst,string,font,isPanel). Panel dst is virtual pixel offset at pitch 256.
asm_text:
push r6
push r7
mov r6,r1
ldi r7,16
ld r4,[r8],4
ldi r5,16
ldi r1,13
shl r2,r1
text_loop:
ldb r1,[r6]
inc r6
test r1,r1
jz text_done
ldi r10,16356
cmp r4,r10
jc text_done
ldi r10,6
shl r1,r10
add r1,r2
st r1,[r4],14
ldi r1,3
st r1,[r4],16
ldi r1,7
st r1,[r4]
ldi r1,10
st r1,[r4],2
ldi r1,8
st r1,[r4],18
st r1,[r4],10
test r3,r3
jz text_hud
st r1,[r4],8
st r10,[r4],6
ldi r10,64
st r10,[r4],12
; 64x64 sprite columns. y in high byte, x in low byte
mov r10,r0
ldi r11,255
and r10,r11
ldi r11,192
and r10,r11
ldi r11,6
shl r10,r11
mov r11,r0
ldi r1,63
and r11,r1
add r10,r11
mov r11,r0
ldi r1,0xff00
and r11,r1
ldi r1,2
shr r11,r1
add r10,r11
ld r11,[r8]
ldi r1,14
shl r11,r1
add r10,r11
st r10,[r4],4
ldi r1,8
jmp text_next
text_hud:
st r0,[r4],4
ld r1,[r8]
st r1,[r4],6
ldi r1,320
st r1,[r4],12
ldi r1,6
st r1,[r4],8
text_next:
add r0,r1
ldi r1,20
add r4,r1
jmp text_loop
text_done:
st r4,[r8],4
pop r7
pop r6
ret

; synchronous descriptor/list upload, bank 5
upload:
st r0,[r12],D0_SRC-MODEL
st r1,[r12],D0_DST-MODEL
st r2,[r12],D0_LEN-MODEL
ldi r0,16
st r0,[r12],D0_SRC_H-MODEL
ldi r0,37
st r0,[r12],D0_DST_H-MODEL
ldi r0,0
st r0,[r12],D0_LEN_H-MODEL
ldi r0,8
st r0,[r12],ACK0-MODEL
ldi r0,5
st r0,[r12],D0_CTRL-MODEL
wait 8
ld r0,[r12],D0_ERR-MODEL
ret

asm_submit:
ld r4,[r8],4
ldi r5,16
ldi r0,0
st r0,[r4]
ldi r0,2
st r0,[r4],2
ldi r0,4096
mov r1,r0
mov r2,r4
sub r2,r0
ldi r3,4
add r2,r3
call upload
test r0,r0
jnz submit_done
ldi r0,4096
st r0,[r12],LIST-MODEL
ldi r0,5
st r0,[r12],LIST_H-MODEL
ldi r0,1
shr r2,r0
st r2,[r12],WORDS-MODEL
st r0,[r12],SUBMIT-MODEL
ldi r0,1024
ld r1,[r8]
ldi r2,11
shl r1,r2
ld r2,[r8],2
sub r2,r0
call upload
submit_done:
ret

; Commit only after GPU completion. Top 12 logical lines contain only HUD.
asm_present:
ld r2,[r8]
st r2,[r12],BACK_H-MODEL
ldi r1,11
shl r2,r1
mov r3,r2
ldi r1,32
add r3,r1
ld r4,[r8],2
ldi r1,1056
sub r4,r1
ldi r1,4
shr r4,r1
ldi r1,1
gpu_loop:
ld r5,[r12],GPU-MODEL
cmp r5,r1
jz gpu_loop
ldi r1,2
cmp r5,r1
jnz gpu_bad
ldi r1,128
st r1,[r12],ACK0-MODEL
ldi r1,1
st r1,[r12],FLIP-MODEL
latch:
wait 128
ld r1,[r12],FLIP-MODEL
test r1,r1
jnz latch
st r2,[r12],TILES-MODEL
st r3,[r12],SPRITES-MODEL
st r4,[r12],SPRITE_COUNT-MODEL
st r0,[r12],RASTER-MODEL
ldi r1,2
st r1,[r12],TILE_COUNT-MODEL
st r1,[r12],RASTER_SLOTS-MODEL
ldi r0,0
ret
gpu_bad:
ldi r0,1
ret
