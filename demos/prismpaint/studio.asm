; Art Studio. DRAM bank 16 files, bank 17 LUT, bank 18 framebuffer
; (reconstructed after each file operation). R10:R11 points at state.
.equ ink,0
.equ media_id,2
.equ view,4
.equ frame,6
.equ quad,8
.equ playing,10
.equ io_op,12
.equ loaded,14
.equ prev,16
.equ art,1024
.equ map_data,2048
.equ buffer,4096
.section DRAM
.word 7,0,0,0,0,0,0,0,0
palfile: .string "ART.PAL\0"
framesfile: .string "FRAMES.ART\0"
mapfile: .string "SCENE.MAP\0"
tablefile: .string "MIX.LUT\0"
.section PRAM
ldi r12,0
ldi r13,242
ldi r10,0
ldi r11,16
ld r0,[r12],MEDIA_GEN-MODEL
st r0,[r10],media_id
ldi r0,1
st r0,[r10],io_op
ldi r2,palfile&65535
ldi r4,512
ldi r5,512
call file_io
jnz failure
ldi r2,framesfile&65535
ldi r4,1024
ldi r5,art
call file_io
jnz failure
ldi r2,mapfile&65535
ldi r4,576
ldi r5,map_data
call file_io
jnz failure
jmp help
.include "io.inc"
save:
ld r0,[r10],media_id
ld r1,[r12],MEDIA_GEN-MODEL
cmp r0,r1
jnz failure
ldi r0,2
st r0,[r10],io_op
ld r1,[r10],loaded
test r1,r1
jz save_art
call table_io
jnz failure
save_art:
ldi r2,framesfile&65535
ldi r4,1024
ldi r5,art
call file_io
jnz failure
ldi r2,mapfile&65535
ldi r4,576
ldi r5,map_data
call file_io
jnz failure
ldi r10,success
jmp message

; Two sequential half-bank transfers per file handle.
table_io:
ldi r0,0
ldi r2,tablefile&65535
ldi r3,16
int 3
test r0,r0
jnz io_done
test r1,r1
jnz io_done
ldi r0,1
cmp r2,r0
jnz io_done
ldi r8,0
half:
ld r9,[r10],io_op
ldi r0,2
cmp r9,r0
jnz transfer
mov r2,r8
ldi r3,17
ldi r4,buffer
ldi r5,16
call dma
transfer:
mov r0,r9
ldi r2,buffer
ldi r3,16
ldi r4,32768
int 3
test r0,r0
jnz io_done
ldi r0,1
cmp r9,r0
jnz next_half
ldi r2,buffer
ldi r3,16
mov r4,r8
ldi r5,17
call dma
next_half:
ldi r0,32768
add r8,r0
jnz half
ldi r0,4
int 3
test r0,r0
ret
dma:
ldi r6,32768
copy:
ldi r7,0
ldi r0,4
int 4
ret
failure:
ldi r10,error_text
jmp message
help:
ldi r10,instructions
message:
call screen
int 0
resume:
ld r0,[r12],KEY-MODEL
test r0,r0
jz resume
jl resume
ldi r1,27
cmp r0,r1
jz quit
ldi r10,0
ldi r11,16
ldi r2,512
ldi r3,16
ldi r0,0
st r0,[r12],PAL-MODEL
palette_loop:
ld r0,[r2]
st r0,[r12],COLOR-MODEL
inc r2
inc r2
ldi r1,1024
cmp r2,r1
jnz palette_loop
ldi r0,5
ldi r2,1
int 4
ldi r0,1
st r0,[r12],CURSOR-MODEL
; Right pane: 16 by 16 palette, four thumbnails, current ink.
ldi r2,0
ldi r3,18
ldi r4,32000
ldi r0,0
wipe:
st r0,[r2]
inc r2
inc r2
dec r4
jnz wipe
ldi r2,192
ldi r8,0
swatches:
mov r0,r8
ldi r1,8
div r0,r1
ldi r1,16
mul r0,r1
ldi r5,16
swatch:
ldi r6,8
stripe:
stb r0,[r2]
inc r2
dec r6
jnz stripe
inc r0
dec r5
jnz swatch
ldi r1,192
add r2,r1
inc r8
ldi r1,128
cmp r8,r1
jnz swatches
jmp render

loop:
ldi r0,1152
st r0,[r12],ACK0-MODEL
wait 1152
ld r0,[r12],KEY-MODEL
ldi r1,27
cmp r0,r1
jz quit
ldi r1,72
cmp r0,r1
jz help
ldi r1,83
cmp r0,r1
jz save
ldi r1,65
cmp r0,r1
jz animate
ldi r1,69
cmp r0,r1
jz frame_view
ldi r1,77
cmp r0,r1
jz map
ldi r1,76
cmp r0,r1
jz lut
ldi r1,49
sub r0,r1
ldi r1,4
cmp r0,r1
jnc select_frame
ld r0,[r10],playing
test r0,r0
jz mouse
ld r0,[r12],SAMPLES-MODEL
ld r1,[r10],prev
mov r2,r0
sub r2,r1
ldi r1,2756
cmp r2,r1
jnc loop
st r0,[r10],prev
ld r0,[r10],frame
inc r0
ldi r1,3
and r0,r1
st r0,[r10],frame
jmp render
quit:
int 1
animate:
ld r0,[r10],playing
ldi r1,1
xor r0,r1
st r0,[r10],playing
ldi r0,0
st r0,[r10],view
jmp render
frame_view:
ldi r0,0
jmp switch
map:
ldi r0,1
jmp switch
lut:
ld r0,[r10],loaded
test r0,r0
jnz ready
ldi r0,1
st r0,[r10],io_op
call table_io
jnz failure
ldi r0,1
st r0,[r10],loaded
ldi r0,2
st r0,[r10],view
ldi r10,table_help
jmp message
ready:
ldi r0,2
switch:
st r0,[r10],view
ldi r0,0
st r0,[r10],playing
jmp render
select_frame:
ld r1,[r10],view
ldi r2,2
cmp r1,r2
jz quadrant
st r0,[r10],frame
ldi r0,0
st r0,[r10],playing
jmp render
quadrant:
st r0,[r10],quad
jmp render
mouse:
ld r0,[r12],BUTTONS-MODEL
test r0,r0
jz loop
ld r8,[r12],MX-MODEL
ld r9,[r12],MY-MODEL
ldi r1,1
shr r8,r1
shr r9,r1
ldi r1,192
cmp r9,r1
jc loop
cmp r8,r1
jnc edit
sub r8,r1
ldi r1,128
cmp r9,r1
jc thumb
ldi r1,8
div r8,r1
div r9,r1
ldi r1,16
mul r9,r1
add r8,r9
st r8,[r10],ink
jmp preview
thumb:
ldi r1,32
div r8,r1
mov r0,r8
jmp select_frame
edit:
ld r0,[r10],view
test r0,r0
jz paint
ldi r1,1
cmp r0,r1
jz stamp
call mix_cell
jc loop
ld r0,[r10],ink
stb r0,[r4]
jmp update
stamp:
call map_index
ld r0,[r10],frame
st r0,[r4]
ldi r0,0
st r0,[r4],2
jmp render
paint:
call sprite_index
ld r0,[r10],ink
stb r0,[r4]
update:
call dest
stb r0,[r2]
ld r1,[r10],view
test r1,r1
jnz display
; Update only this enlarged pixel when drawing.
ldi r1,12
div r8,r1
mul r8,r1
div r9,r1
mul r9,r1
call dest
ldi r4,12
brush_row:
ldi r5,12
brush:
stb r0,[r2]
inc r2
dec r5
jnz brush
ldi r1,308
add r2,r1
dec r4
jnz brush_row
jmp preview

; (r8,r9) physical canvas pixel -> r4:r5 file address.
dest:
mov r2,r9
ldi r3,320
mul r2,r3
add r2,r8
ldi r3,18
ret
sprite_index:
ld r4,[r10],frame
ldi r1,256
mul r4,r1
ldi r1,art
add r4,r1
ldi r1,12
mov r6,r8
div r6,r1
add r4,r6
mov r6,r9
div r6,r1
ldi r1,16
mul r6,r1
add r4,r6
ldi r5,16
ret
map_index:
mov r4,r9
ldi r1,16
div r4,r1
ldi r6,12
mul r4,r6
mov r6,r8
div r6,r1
add r4,r6
ldi r1,4
mul r4,r1
ldi r1,map_data
add r4,r1
ldi r5,16
ret
mix_cell:
ld r4,[r10],quad
ldi r1,2
and r4,r1
ldi r1,16384
mul r4,r1
ld r6,[r10],quad
ldi r1,1
and r6,r1
ldi r1,128
mul r6,r1
add r4,r6
add r4,r8
mov r6,r9
ldi r1,256
mul r6,r1
add r4,r6
ldi r5,17
ldi r1,128
cmp r8,r1
jc outside
cmp r9,r1
outside:
ret
render:
ldi r8,0
ldi r9,0
ldi r2,0
ldi r3,18
ld r0,[r10],view
test r0,r0
jnz render_pixel
; Expand each sprite byte to a twelve-pixel run.
ld r4,[r10],frame
ldi r1,256
mul r4,r1
ldi r1,art
add r4,r1
ldi r5,16
ldi r9,16
frame_line:
ldi r8,12
repeat_line:
ldi r7,16
frame_byte:
ldb r0,[r4]
inc r4
ldi r1,256
mul r1,r0
or r0,r1
st r0,[r2]
st r0,[r2],2
st r0,[r2],4
st r0,[r2],6
st r0,[r2],8
st r0,[r2],10
ldi r1,12
add r2,r1
dec r7
jnz frame_byte
ldi r1,128
add r2,r1
ldi r1,16
sub r4,r1
dec r8
jnz repeat_line
add r4,r1
dec r9
jnz frame_line
jmp preview
render_pixel:
ldi r1,1
cmp r0,r1
jz map_tile
; Copy one 128 by 128 quadrant. Clear margins on a mode change.
call mix_cell
ldi r9,192
mix_row:
ldi r8,96
ldi r0,0
mix_word:
ldi r1,64
cmp r9,r1
jle empty_word
ldi r1,32
cmp r8,r1
jle empty_word
ld r0,[r4]
inc r4
inc r4
jmp store_word
empty_word:
ldi r0,0
store_word:
st r0,[r2]
inc r2
inc r2
dec r8
jnz mix_word
ldi r1,128
add r2,r1
add r4,r1
dec r9
jnz mix_row
jmp preview
; Aligned sixteen-byte tile rows.
map_tile:
call map_index
ld r4,[r4]
ldi r1,3
and r4,r1
ldi r1,256
mul r4,r1
ldi r1,art
add r4,r1
call dest
ldi r7,16
map_row:
ldi r6,8
map_word:
ld r0,[r4]
st r0,[r2]
inc r2
inc r2
inc r4
inc r4
dec r6
jnz map_word
ldi r1,304
add r2,r1
dec r7
jnz map_row
ldi r1,16
add r8,r1
ldi r1,192
cmp r8,r1
jnz map_tile
ldi r8,0
ldi r1,16
add r9,r1
ldi r1,192
cmp r9,r1
jnz map_tile
preview:
ldi r2,128*320+192
ldi r3,18
ldi r4,art
ldi r5,16
ldi r6,16
thumb_row:
ldi r7,4
thumb_next:
ldi r8,16
thumb_pixel:
ldb r0,[r4]
stb r0,[r2]
inc r2
inc r4
dec r8
jnz thumb_pixel
ldi r1,240
add r4,r1
ldi r1,16
add r2,r1
dec r7
jnz thumb_next
ldi r1,1008
sub r4,r1
ldi r1,192
add r2,r1
dec r6
jnz thumb_row
; Underline the current frame (or active LUT quadrant).
ld r4,[r10],frame
ld r0,[r10],view
ldi r1,2
cmp r0,r1
jnz underline
ld r4,[r10],quad
underline:
ldi r0,32
mul r4,r0
ldi r5,0
mark_frame:
mov r0,r5
sub r0,r4
ldi r1,16
cmp r0,r1
ldi r0,0
jc unmarked
ldi r0,47
unmarked:
stb r0,[r2]
inc r2
inc r5
ldi r1,128
cmp r5,r1
jnz mark_frame
ld r0,[r10],ink
ldi r7,8
ink_bar:
ldi r1,320-128
add r2,r1
ldi r6,128
ink_row:
stb r0,[r2]
inc r2
dec r6
jnz ink_row
dec r7
jnz ink_bar
display:
ldi r2,0
ldi r3,18
ldi r4,0
ldi r5,32
ldi r6,64000
call copy
jmp loop
.include "screen.inc"
instructions: .string "ART STUDIO    /    FRAMES   MAPS   COMBINER\n\nE     EDIT A FRAME     1-4 CHOOSE FRAME     A ANIMATE OR STOP\nM     MAP PAINTER      1-4 CHOOSE TILE\nL     MIX TABLE        1-4 CHOOSE QUADRANT\n\nCLICK PALETTE FOR INK. CLICK LEFT PANEL TO DRAW OR STAMP.\nS     SAVE ART AND MAP AND ANY OPEN TABLE\nH     HELP             ESC EXIT WITHOUT SAVING\n\nPRESS A KEY TO START.\0"
table_help: .string "MIX.LUT    /    CLICK A RESULT COLOR THEN A CELL\n\nSOURCE DOWN. DESTINATION ACROSS. EACH BLOCK IS 128 BY 128.\n1 TOP LEFT     2 TOP RIGHT     3 BOTTOM LEFT     4 BOTTOM RIGHT\n\nPRESS A KEY.\0"
success: .string "SAVED. PRESS A KEY.\0"
error_text: .string "DISK ERROR. CHECK THE ORIGINAL WRITABLE DISK. ESC TO EXIT.\0"
