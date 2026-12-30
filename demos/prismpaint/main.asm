; PrismPaint. R10:R11 points at state, R12:R13 at the register block.
; DRAM 100400..13ebff is a tightly packed byte canvas. Rows may cross banks.
; VRAM holds four 256000-byte surfaces, then the RGB565 toolbar and commands.
.equ ink,0
.equ media_id,2
.equ held,4
.equ grid_on,6
.equ last_x,8
.equ last_y,10
.equ io_op,12
.equ tool,14
.equ brush_index,16  ; brush width minus one
.equ zoom,18
.equ pan_x,20
.equ pan_y,22
.equ left_side,24
.equ hidden,26
.equ pitch,28
.equ rows,30
.equ clip_w,32
.equ clip_h,34
.equ start_x,36
.equ start_y,38
.equ startup,40
.equ blocks,42
.equ len_lo,44
.equ len_hi,46
.equ flat,48
.equ shade,50
.equ option,52
.equ number,54
.equ new_w,56
.equ stroke,58
.equ matte,60
.equ draft,62
.equ editing,64
.equ texture,66  ; solid, stipple, wood or weave
.equ command,128
.equ info,504
.equ width,508
.equ height,510
.equ colors,512
.equ paper,1024
.equ undo_page,256000
.equ clip,512000
.equ mirror,768000
.equ toolbar,1024000
.equ sprites_at,0xff800
.equ list_at,0xffa00
.equ history,0xffc00

.section DRAM
.word 7,0,0,0,0,0,0,68,0,1,0,0,0,0,320,200,0,0,0,0,1
.org 0x100140
small_name: .string "CANVAS.IMG\0"
large_name: .string "LARGE.IMG\0"
pal_name: .string "ART.PAL\0"
info_name: .string "CANVAS.INF\0"
.org 0x1001f8
.string "PP01"
.word 320,200
.section PRAM
ldi r12,0
ldi r13,242
ldi r10,0
ldi r11,16
ld r0,[r12],MEDIA_GEN-MODEL
st r0,[r10],media_id
; Copy the high-resolution panel transforms from the ARAM asset segment.
ldi r2,(tool_tables+1024)&65535
ldi r3,48
ldi r4,(sprites_at+256)&65535
ldi r5,47
ldi r6,240
call copy
jmp load_files

.include "files.inc"
.include "view.inc"

loop:
ldi r0,1152
st r0,[r12],ACK0-MODEL
wait 1152
ld r0,[r12],KEY-MODEL
test r0,r0
jle pointer
dispatch:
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
ldi r1,82
cmp r0,r1
jz red
ldi r1,71
cmp r0,r1
jz green
ldi r1,66
cmp r0,r1
jz blue
ldi r1,77
cmp r0,r1
jz mix_color
ldi r1,78
cmp r0,r1
jz new_image
ldi r1,65
cmp r0,r1
jz presets
ldi r1,84
cmp r0,r1
jz switch_side
ldi r1,74
cmp r0,r1
jz toggle
ldi r1,48
cmp r0,r1
jz reset_view
ldi r1,49
cmp r0,r1
jl loop
ldi r1,57
cmp r0,r1
jle brush_size
ldi r2,tool_keys
ldi r3,0
key_search:
lpmb r1,[r2]
test r1,r1
jz loop
cmp r0,r1
jz select_tool
inc r2
jmp key_search
tool_keys: .string "DEFKXVZ\0"
quit:
int 1
brush_size:
ldi r1,49
sub r0,r1
ldi r1,4
cmp r0,r1
jle brush_ok
ldi r1,8
cmp r0,r1
jz brush_ok
; Keys 6 through 8 choose a texture at the current pen width.
ldi r1,4
sub r0,r1
st r0,[r10],texture
ldi r0,68
jmp set_tool
brush_ok:
st r0,[r10],brush_index
ld r0,[r10],tool
ldi r1,69
cmp r0,r1
jz select_tool
ldi r0,68
jmp set_tool
pen:
ldi r0,68
select_tool:
ldi r1,68
cmp r0,r1
jnz set_tool
; An explicit D or Pen click returns to solid ink.
ldi r1,0
st r1,[r10],texture
set_tool:
st r0,[r10],tool
jmp show

pointer:
ld r0,[r12],BUTTONS-MODEL
ld r1,[r10],held
test r0,r0
jnz pressed
st r0,[r10],held
ldi r0,2
cmp r1,r0
jz copy_rect
jmp loop
pressed:
ldi r2,3
cmp r1,r2
jz loop
ld r8,[r12],MX-MODEL
ld r9,[r12],MY-MODEL
ldi r2,1
shr r8,r2
shr r9,r2
ld r3,[r10],grid_on
test r3,r3
jnz choose
ld r3,[r10],hidden
test r3,r3
jnz canvas_mouse
mov r4,r8
ld r3,[r10],left_side
test r3,r3
jnz check_panel
ldi r3,256
sub r4,r3
check_panel:
ldi r3,64
cmp r4,r3
jc canvas_mouse
mov r5,r9
ldi r3,12
sub r5,r3
ldi r3,176
cmp r5,r3
jc canvas_mouse
test r1,r1
jnz loop
ldi r1,3
st r1,[r10],held
ldi r1,16
sub r5,r1
jl swatches
ldi r1,84
cmp r5,r1
jl button
ldi r1,104
cmp r5,r1
jl quick_color
ldi r1,20
sub r5,r1
button:
ldi r1,14
div r5,r1
ldi r1,6
shl r5,r1
add r5,r4
ldi r2,hit_keys
ldi r3,0
add r2,r5
lpmb r0,[r2]
jmp dispatch
quick_color:
ldi r1,3
shr r4,r1
ldi r1,94
cmp r5,r1
jl set_ink
ldi r1,8
add r4,r1
set_ink:
st r4,[r10],ink
ld r0,[r10],tool
ldi r1,70
cmp r0,r1
jz show
jmp pen

canvas_mouse:
ld r8,[r12],MX-MODEL
ld r9,[r12],MY-MODEL
ld r2,[r10],pitch
ldi r3,320
cmp r2,r3
jnz view_mouse
ldi r2,1
shr r8,r2
shr r9,r2
view_mouse:
ld r2,[r10],zoom
div r8,r2
div r9,r2
ld r2,[r10],pan_x
add r8,r2
ld r2,[r10],pan_y
add r9,r2
ld r2,[r10],width
cmp r8,r2
jc loop
ld r2,[r10],height
cmp r9,r2
jc loop
ldi r2,2
cmp r1,r2
jz selection
test r0,r2
jnz sample
test r1,r1
jnz drag
ld r0,[r10],tool
ldi r1,75
cmp r0,r1
jz sample
ldi r1,90
cmp r0,r1
jz magnify
ldi r1,88
cmp r0,r1
jz begin_copy
ldi r1,86
cmp r0,r1
jz paste
call snapshot
ld r0,[r10],tool
ldi r1,70
cmp r0,r1
jz flood
ld r2,[r10],ink
ldi r1,69
cmp r0,r1
jnz draw
ldi r2,0
draw:
st r2,[r10],stroke
ldi r0,1
st r0,[r10],held
call remember
jmp drag

.include "tools.inc"
.include "peripherals.inc"
.include "mixer.inc"
.include "panel.inc"
