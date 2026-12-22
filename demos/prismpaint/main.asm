; 16:0000 state, 16:0400 canvas, 16:FE00 RGB565. VRAM 36:0400 snapshot.
; Bank 17 and 18 are scratch only while no file is open.
.equ ink,0
.equ media_id,2
.equ held,4
.equ grid_on,6
.equ last_x,8
.equ last_y,10
.equ io_op,12
.equ fill_mode,14
.equ paper,1024
.equ colors,65024
.section DRAM
.word 7,0,0,0,0,0,0,0
canvas_name: .string "CANVAS.IMG\0"
pal_name: .string "ART.PAL\0"
.section PRAM
ldi r12,0
ldi r13,242
ldi r10,0
ldi r11,16
ld r0,[r12],MEDIA_GEN-MODEL
st r0,[r10],media_id
ldi r8,1
jmp load_files
save:
ldi r0,2
jmp transfer
reload:
ldi r8,0
call snapshot
load_files:
ldi r0,1
transfer:
st r0,[r10],io_op
ld r1,[r12],MEDIA_GEN-MODEL
ld r2,[r10],media_id
cmp r1,r2
jnz failed
ldi r2,canvas_name&65535
ldi r4,64000
ldi r5,paper
call file_io
jnz failed
ldi r2,pal_name&65535
ldi r4,512
ldi r5,colors
call file_io
jnz failed
ld r0,[r10],io_op
ldi r1,2
cmp r0,r1
jz saved
test r8,r8
jz show
call snapshot
jmp show
.include "io.inc"
snapshot:
ldi r2,paper
ldi r3,16
ldi r4,paper
ldi r5,36
jmp copy_all
undo:
call restore_art
jmp show
restore_art:
ldi r2,paper
ldi r3,36
ldi r4,paper
ldi r5,16
copy_all:
ldi r6,64512
copy:
ldi r7,0
ldi r0,4
int 4
ret
show:
ldi r0,0
st r0,[r10],held
st r0,[r10],grid_on
ldi r2,paper
ldi r3,16
ldi r4,0
ldi r5,32
ldi r6,64000
call copy
call set_palette
ldi r2,1
ldi r0,5
int 4
ldi r0,1
st r0,[r12],CURSOR-MODEL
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
jnz upload
ret
loop:
ldi r0,1152
st r0,[r12],ACK0-MODEL
wait 1152
ld r0,[r12],KEY-MODEL
ldi r1,27
cmp r0,r1
jz quit
ldi r1,80
cmp r0,r1
jz print_canvas
ldi r1,73
cmp r0,r1
jz scan_canvas
ldi r1,72
cmp r0,r1
jz help
ldi r1,83
cmp r0,r1
jz save
ldi r1,79
cmp r0,r1
jz reload
ldi r1,85
cmp r0,r1
jz undo
ldi r1,67
cmp r0,r1
jz clear
ldi r1,32
cmp r0,r1
jz swatches
ldi r1,70
cmp r0,r1
jz bucket
ldi r1,82
cmp r0,r1
jz red
ldi r1,71
cmp r0,r1
jz green
ldi r1,66
cmp r0,r1
jz blue
ld r0,[r12],BUTTONS-MODEL
test r0,r0
jnz mouse
st r0,[r10],held
jmp loop
quit:
int 1
bucket:
ldi r0,1
st r0,[r10],fill_mode
jmp loop
mouse:
ld r8,[r12],MX-MODEL
ld r9,[r12],MY-MODEL
ldi r1,1
shr r8,r1
shr r9,r1
ld r2,[r10],grid_on
test r2,r2
jnz choose
ldi r1,2
test r0,r1
jnz sample
ld r0,[r10],held
test r0,r0
jnz drag
call snapshot
ldi r0,1
st r0,[r10],held
ld r0,[r10],fill_mode
test r0,r0
jnz flood
call remember
drag:
; Integer line from previous mouse position to this event.
ld r2,[r10],last_x
ld r3,[r10],last_y
mov r4,r8
sub r4,r2
ldi r6,1
jge positive_x
neg r4
neg r6
positive_x:
mov r5,r9
sub r5,r3
ldi r7,1
jl negative_y
neg r5
jmp delta
negative_y:
neg r7
delta:
mov r0,r4
add r0,r5
plot:
push r0
push r2
push r3
ldi r1,320
mul r3,r1
add r2,r3
ld r1,[r10],ink
ldi r3,16
stb r1,[r2],paper
pop r3
pop r2
pop r0
cmp r2,r8
jnz step
cmp r3,r9
jz end_line
step:
mov r1,r0
add r1,r0
cmp r1,r5
jl vertical
add r0,r5
add r2,r6
vertical:
cmp r4,r1
jl plot
add r0,r4
add r3,r7
jmp plot
end_line:
call remember
ldi r2,paper
ldi r3,16
display:
ldi r4,0
ldi r5,32
ldi r6,64000
call copy
jmp loop
remember:
st r8,[r10],last_x
st r9,[r10],last_y
ret
sample:
call position
st r0,[r10],ink
jmp loop
position:
mov r2,r9
ldi r1,320
mul r2,r1
add r2,r8
ldi r3,16
ldb r0,[r2],paper
ret

; Mark on insertion so at most 64000 word offsets are stacked.
flood:
ldi r0,0
st r0,[r10],fill_mode
call position
mov r6,r0
ld r7,[r10],ink
cmp r6,r7
jz loop
ldi r4,0
ldi r5,17
call visit
take:
test r4,r4
jnz pop_pixel
ldi r1,17
cmp r5,r1
jz released
dec r5
pop_pixel:
dec r4
dec r4
ld r8,[r4]
mov r9,r8
ldi r1,320
mod r9,r1
test r9,r9
jz right
mov r2,r8
dec r2
call visit
right:
ldi r1,319
cmp r9,r1
jz up
mov r2,r8
inc r2
call visit
up:
ldi r1,320
cmp r8,r1
jnc down
mov r2,r8
sub r2,r1
call visit
down:
ldi r1,63680
cmp r8,r1
jc take
ldi r1,320
mov r2,r8
add r2,r1
call visit
jmp take
visit:
ldb r0,[r2],paper
cmp r0,r6
jnz visited
stb r7,[r2],paper
st r2,[r4]
inc r4
inc r4
jnz visited
inc r5
visited:
ret
clear:
call snapshot
ld r0,[r10],ink
ldi r2,paper
ldi r3,16
ldi r4,colors
wipe:
stb r0,[r2]
inc r2
cmp r2,r4
jnz wipe
released:
ld r0,[r12],BUTTONS-MODEL
test r0,r0
jnz released
jmp show

; Space opens a 16 by 16 palette. The bottom strip shows the ink.
swatches:
ld r0,[r10],grid_on
test r0,r0
jnz show
ldi r0,1
st r0,[r10],grid_on
ldi r2,0
ldi r3,17
ldi r4,0
swatch_row:
ldi r5,12
repeat_row:
mov r0,r4
ldi r6,16
cell:
ldi r7,20
pixel:
stb r0,[r2]
inc r2
dec r7
jnz pixel
inc r0
dec r6
jnz cell
dec r5
jnz repeat_row
mov r4,r0
ldi r1,256
cmp r4,r1
jnz swatch_row
ld r0,[r10],ink
ldi r1,64000
strip:
stb r0,[r2]
inc r2
cmp r2,r1
jnz strip
ldi r2,0
jmp display
choose:
ldi r1,192
cmp r9,r1
jc loop
ldi r1,20
div r8,r1
ldi r1,12
div r9,r1
ldi r1,16
mul r9,r1
add r8,r9
st r8,[r10],ink
jmp released
red:
ldi r8,2048
ldi r9,63488
jmp channel_edit
green:
ldi r8,32
ldi r9,2016
jmp channel_edit
blue:
ldi r8,1
ldi r9,31
channel_edit:
call snapshot
ld r2,[r10],ink
add r2,r2
ldi r1,colors
add r2,r1
ldi r3,16
ld r0,[r2]
mov r1,r0
add r1,r8
and r1,r9
not r9
and r0,r9
or r0,r1
st r0,[r2]
call set_palette
jmp loop
.include "peripherals.inc"
.include "panel.inc"
