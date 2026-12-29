reset_view:
ldi r0,1
st r0,[r10],zoom
ldi r0,0
st r0,[r10],pan_x
st r0,[r10],pan_y
jmp pen
switch_side:
ld r0,[r10],left_side
ldi r1,1
xor r0,r1
st r0,[r10],left_side
ldi r0,0
st r0,[r10],hidden
jmp show
toggle:
ld r0,[r10],hidden
ldi r1,1
xor r0,r1
st r0,[r10],hidden
jmp show
show:
ldi r0,0
st r0,[r10],grid_on
st r0,[r12],SPRITE_COUNT-MODEL
call set_palette
ld r2,[r10],blocks
ldi r0,5
int 4
ldi r0,1
st r0,[r12],CURSOR-MODEL
; Only clear the matte on view changes. During drags redraw the image
; directly to avoid flashing a blank frame between successive strokes.
ldi r0,1
st r0,[r10],matte
call refresh
ldi r0,0
st r0,[r10],matte
call panel_art
; A button press that opened or closed a panel cannot also paint.
ld r0,[r12],BUTTONS-MODEL
test r0,r0
jz idle
ldi r0,3
idle:
st r0,[r10],held
jmp loop
set_palette:
ldi r2,colors
ldi r3,16
ldi r0,0
st r0,[r12],PAL-MODEL
upload:
ld r0,[r2]
st r0,[r12],COLOR-MODEL
inc r2
inc r2
ldi r1,paper
cmp r2,r1
jnz upload
ret

; Direct DMA for a full 1:1 surface. Prism's nearest-sample affine
; command handles zoom and custom pitches. Outside the image is matte.
refresh:
ld r0,[r10],zoom
dec r0
jnz scaled
ld r0,[r10],width
ld r1,[r10],pitch
cmp r0,r1
jnz scaled
ld r0,[r10],height
ld r1,[r10],rows
cmp r0,r1
jnz scaled
ldi r2,paper
ldi r3,16
ldi r4,0
ldi r5,32
jmp copy_art
scaled:
call upload_art
render_view:
ldi r2,view_list&65535
ldi r3,48
ldi r4,command
ldi r5,16
ldi r6,72
call copy
ld r0,[r10],pitch
st r0,[r10],command+8
st r0,[r10],command+12
st r0,[r10],command+28
st r0,[r10],command+32
ld r0,[r10],rows
st r0,[r10],command+10
st r0,[r10],command+30
ld r0,[r10],width
st r0,[r10],command+38
st r0,[r10],command+40
ld r0,[r10],height
st r0,[r10],command+42
ld r0,[r10],pan_x
dec r0
st r0,[r10],command+54
ld r0,[r10],pan_y
dec r0
st r0,[r10],command+66
ldi r0,32768
ld r1,[r10],zoom
div r0,r1
add r0,r0
st r0,[r10],command+44
st r0,[r10],command+60
ldi r0,0
jnc fraction
inc r0
fraction:
st r0,[r10],command+46
st r0,[r10],command+62
ld r0,[r10],matte
test r0,r0
jz skip_matte
ldi r6,72
jmp run_list
skip_matte:
ldi r6,52
ldi r2,command+20
jmp send_list
.section ARAM
view_list:
.word 1,10,0,0,320,200,320,1,0,0
.word 9,24,0,0,320,200,320,mirror&65535,mirror>>16,320,320,200
.word 0,0,0,0,32768,0,0,0,0,0,32768,0
.word 0,2
.section PRAM
run_list:
ldi r2,command
send_list:
ldi r3,16
ldi r4,list_at&65535
ldi r5,47
call copy
st r4,[r12],LIST-MODEL
ldi r0,list_at>>16
st r0,[r12],LIST_H-MODEL
ldi r1,1
shr r6,r1
st r6,[r12],WORDS-MODEL
st r1,[r12],SUBMIT-MODEL
drawing:
ld r0,[r12],GPU-MODEL
cmp r0,r1
jz drawing
ret

; The tool rail uses opaque RGB565 sprites, independent of ART.PAL.
panel_art:
ld r0,[r10],hidden
test r0,r0
jnz no_panel
ldi r2,tool_art&65535
ldi r3,48
ldi r4,toolbar&65535
ldi r5,47
ldi r6,22528
call copy
ldi r2,tool_tables&65535
ld r8,[r10],blocks
ldi r0,1
cmp r8,r0
jz descriptors
ldi r0,512
add r2,r0
descriptors:
ld r0,[r10],left_side
ldi r1,8
shl r0,r1
add r2,r0
ldi r3,48
ldi r4,sprites_at&65535
ldi r5,47
ldi r6,256
call copy
st r4,[r12],SPRITES-MODEL
ldi r0,sprites_at>>16
st r0,[r12],SPRITES_H-MODEL
; Illuminate the active command and selected brush.
ldi r2,tool_keys
ldi r3,0
ld r1,[r10],tool
ldi r4,(toolbar&65535)+28*128+2
highlight:
lpmb r0,[r2]
cmp r0,r1
jz mark
inc r2
ldi r0,1
test r2,r0
jnz second
ldi r0,14*128-64
add r4,r0
jmp highlight
second:
ldi r0,64
add r4,r0
jmp highlight
mark:
ldi r0,0xff2c
ldi r6,60
call bar
ld r4,[r10],brush_index
ldi r0,8
cmp r4,r0
jnz size_mark
ldi r4,5
size_mark:
ldi r0,20
mul r4,r0
ldi r0,(toolbar&65535)+84*128+6
add r4,r0
ldi r0,0xff2c
ldi r6,16
call bar
ld r2,[r10],ink
add r2,r2
ldi r3,16
ld r0,[r2],colors
ldi r4,(toolbar&65535)+4*128+78
ldi r6,42
ldi r9,8
ink_chip:
call bar
ldi r1,128
add r4,r1
dec r9
jnz ink_chip
ldi r2,colors
ldi r3,16
ldi r4,(toolbar&65535)+101*128+2
ldi r6,12
chip:
ld r0,[r2]
ldi r9,8
chip_row:
call bar
ldi r1,128
add r4,r1
dec r9
jnz chip_row
ldi r1,8*128-16
sub r4,r1
inc r2
inc r2
ldi r1,colors+16
cmp r2,r1
jnz more_chips
ldi r1,9*128
add r4,r1
more_chips:
ldi r1,colors+32
cmp r2,r1
jnz chip
add r8,r8
add r8,r8
st r8,[r12],SPRITE_COUNT-MODEL
no_panel:
ret

; DMA 3 repeats R0 (RGB565) over R6 bytes at 47:R4.
bar:
st r0,[r10],shade
ldi r1,shade
st r1,[r12],D3_SRC-MODEL
st r11,[r12],D3_SRC_H-MODEL
st r4,[r12],D3_DST-MODEL
ldi r1,47
st r1,[r12],D3_DST_H-MODEL
st r6,[r12],D3_LEN-MODEL
ldi r1,0
st r1,[r12],D3_LEN_H-MODEL
repeat_word:
ldi r1,64
st r1,[r12],ACK0-MODEL
ldi r1,13
st r1,[r12],D3_CTRL-MODEL
wait 64
ret
