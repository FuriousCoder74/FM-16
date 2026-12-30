; Core 0, 640x400 indexed pages, DMA 2. Static single-client adapter.
.equ held,6
.equ page_bank,8
.equ last_key,10
.equ content_x,28
.equ content_y,30
.section PRAM
ldi r10,0
ldi r11,16
ldi r12,0
ldi r13,242
ldi r0,4
st r0,[r12],MODE-MODEL
st r0,[r10],page_bank
ldi r0,640
st r0,[r12],STRIDE-MODEL
ldi r0,0
st r0,[r12],BACK-MODEL
st r0,[r12],HOT-MODEL
ldi r0,1
st r0,[r12],CURSOR-MODEL
ldi r0,65
st r0,[r12],PAL-MODEL
ldi r2,palette_data+65*2
ldi r3,16
ldi r1,16
ui_color:
ld r0,[r2]
st r0,[r12],COLOR-MODEL
inc r2
inc r2
dec r1
jnz ui_color
ld r0,[r12],BUTTONS-MODEL
st r0,[r10],held
call ui_reset
call app_init
ui_paint:
ldi r8,commands
ldi r9,16
ldi r2,0
ldi r3,0
ldi r4,640
ldi r5,400
ldi r0,blue_color
call fill_area
call app_draw
call submit_list
call wait_gpu
ld r4,[r10],page_bank
st r4,[r12],BACK_H-MODEL
ldi r0,1
st r0,[r12],FLIP-MODEL
ui_flip:
ldi r0,128
st r0,[r12],ACK0-MODEL
ld r0,[r12],FLIP-MODEL
test r0,r0
jz ui_ready
wait 128
jmp ui_flip
ui_ready:
ldi r0,4
xor r4,r0
st r4,[r10],page_bank
ui_poll:
ldi r0,1152
st r0,[r12],ACK0-MODEL
ld r0,[r12],KEY_OVERFLOW-MODEL
test r0,r0
jz ui_read
st r0,[r12],KEY_OVERFLOW-MODEL
ui_discard:
ld r0,[r12],KEY-MODEL
test r0,r0
jnz ui_discard
st r0,[r10],last_key
ld r0,[r12],BUTTONS-MODEL
st r0,[r10],held
jmp ui_poll
ui_read:
ld r0,[r12],KEY-MODEL
test r0,r0
jz ui_mouse
jg ui_down
ldi r1,32767
and r0,r1
ld r1,[r10],last_key
cmp r0,r1
jnz ui_poll
ldi r0,0
st r0,[r10],last_key
jmp ui_poll
ui_down:
ldi r1,480
cmp r0,r1
jge ui_poll
ld r1,[r10],last_key
cmp r0,r1
jz ui_poll
st r0,[r10],last_key
call app_key
jmp ui_result
ui_mouse:
ld r0,[r12],BUTTONS-MODEL
ldi r1,1
and r0,r1
ld r1,[r10],held
st r0,[r10],held
cmp r0,r1
jg ui_press
wait 1152
jmp ui_poll
ui_press:
ld r2,[r12],MX-MODEL
ld r3,[r12],MY-MODEL
call app_click
ui_result:
test r0,r0
jz ui_poll
dec r0
jz ui_paint
quit:
ldi r9,0
int 1
