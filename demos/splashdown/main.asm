; R10:R11 = low DRAM, R12:R13 = devices, R8:R9 = story PC.
; The lower 8 KiB and 24 KiB of dynamic memory form one snapshot.
.equ argc,16
.equ opcode,18
.equ zsp,20
.equ fp,22
.equ seed,24
.equ saved_lo,26
.equ saved_hi,28
.equ magic,30
.equ win,32
.equ split,34
.equ col,36
.equ row,38
.equ upper_x,40
.equ upper_y,42
.equ style,44
.equ lines_out,46
.equ stream,48
.equ muted,50
.equ pending,52
.equ checksum,54
.equ parse_pos,56
.equ dict,58
.equ skip,60
.equ zstack,512
.equ gen,8192
.equ choice,8194
.equ page_no,8196
.equ pane,8198
.equ scroll,8200
.equ undo_valid,8202
.equ script_size,8204
.equ slot,8206
.equ verified,8208
.equ mapbuf,12288
.equ staging,32768
.section PRAM
ldi r12,0
ldi r13,242
ldi r10,0
ldi r11,16
ld r0,[r12],MEDIA_GEN-MODEL
st r0,[r10],gen
ldi r0,0
st r0,[r10],choice
st r0,[r12],CURSOR-MODEL
; Check fixed file layout before any writes. The SDK generated records
; include every extent up through the last writable file.
ldi r0,68
ldi r1,1
ldi r2,staging
ldi r3,16
call read_disk
jnz exit
ldi r4,layout
ldi r5,0
ldi r6,staging+32
ldi r7,16
ldi r1,96
check_layout:
lpm r0,[r4]
ld r2,[r6]
cmp r0,r2
jnz exit
inc r4
inc r4
inc r6
inc r6
dec r1
jnz check_layout
menu:
ldi r14,64000
ldi r15,19
call curtain
ldi r0,1000
ldi r1,1000
ldi r2,0
ldi r3,32
call read_disk
jnz exit
ldi r0,5
st r0,[r12],MODE-MODEL
; Cache the 136-row selection area in VRAM. Navigation needs no seeks.
ldi r8,0
cache_menu:
ldi r0,1000
mul r0,r8
ldi r1,1450
add r0,r1
ldi r1,340
ldi r2,43008
mul r2,r8
ldi r3,40
ldi r4,2
mul r4,r8
add r3,r4
ldi r4,2
cmp r8,r4
jnz cache_read
inc r3
cache_read:
call read_disk
jnz exit
inc r8
ldi r1,3
cmp r8,r1
jnz cache_menu
highlight:
ld r8,[r10],choice
ldi r2,43008
mul r2,r8
ldi r3,40
ldi r4,2
mul r4,r8
add r3,r4
ldi r4,2
cmp r8,r4
jnz highlight_copy
inc r3
highlight_copy:
ldi r4,230400&65535
ldi r5,35
ldi r6,174080&65535
ldi r7,2
ldi r0,4
int 4
menu_key:
call get_key
ldi r1,49
cmp r0,r1
jz play_game
ldi r1,50
cmp r0,r1
jz manual
ldi r1,51
cmp r0,r1
jz exit
ldi r1,27
cmp r0,r1
jz exit
ldi r1,338
cmp r0,r1
jz previous
ldi r1,337
cmp r0,r1
jz following
ldi r1,13
cmp r0,r1
jnz menu_key
test r8,r8
jz play_game
dec r8
jz manual
exit:
int 1
previous:
inc r8
following:
inc r8
ldi r0,3
mod r8,r0
st r8,[r10],choice
jmp highlight

; Offsets into the rendered pages are multiples of 512 bytes.
; Hide partially streamed images and stale VRAM between display formats.
curtain:
ldi r0,0
st r0,[r12],PAL-MODEL
ldi r1,256
ldi r2,0x0883
dim:
st r2,[r12],COLOR-MODEL
dec r1
jnz dim
ldi r0,5
ldi r2,4
int 4
ret

manual:
ldi r0,1
st r0,[r10],choice
ldi r0,0
st r0,[r10],page_no
st r0,[r10],pane
jmp load_page
manual_colors:
ldi r0,0
st r0,[r12],PAL-MODEL
ldi r2,manual_pal
ldi r3,0
ldi r4,248
pal_loop:
lpm r0,[r2]
st r0,[r12],COLOR-MODEL
inc r2
inc r2
dec r4
jnz pal_loop
jmp page_view
load_page:
ldi r0,0
st r0,[r10],scroll
reload_pane:
call curtain
ld r0,[r10],page_no
ldi r1,4600
mul r0,r1
ldi r1,4000
add r0,r1
ldi r1,1000
ld r2,[r10],pane
test r2,r2
jz load_pane
add r0,r1
ldi r1,1800
dec r2
jz load_pane
add r0,r1
load_pane:
ldi r2,0
ldi r3,32
call read_disk
jnz exit
jmp manual_colors
page_view:
; Scroll in 40-line units (25,600 bytes).
ld r2,[r10],scroll
ldi r0,0
ldi r1,0
ldi r3,25600
test r2,r2
jz flip_page
page_offset:
add r0,r3
jnc no_carry
inc r1
no_carry:
dec r2
jnz page_offset
flip_page:
st r0,[r12],FRONT-MODEL
st r1,[r12],FRONT_H-MODEL
call get_key
ldi r1,27
cmp r0,r1
jz menu
ldi r1,90
cmp r0,r1
jz zoom
ldi r1,335
cmp r0,r1
jz right_page
ldi r1,336
cmp r0,r1
jz left_page
ld r2,[r10],scroll
ldi r1,338
cmp r0,r1
jz scroll_up
ldi r1,337
cmp r0,r1
jz scroll_down
ldi r1,32
cmp r0,r1
jnz page_view
ldi r1,8
add r2,r1
scroll_down:
inc r2
ld r3,[r10],pane
test r3,r3
ldi r4,10
jz scroll_limit
ldi r4,26
scroll_limit:
cmp r4,r2
jc set_scroll
ld r2,[r10],scroll
cmp r2,r4
jnz last_view
ldi r1,32
cmp r0,r1
jnz page_view
dec r3
jnz next_page
ldi r0,2
st r0,[r10],pane
jmp load_page
last_view:
mov r2,r4
jmp set_scroll
scroll_up:
test r2,r2
jz page_view
dec r2
set_scroll:
st r2,[r10],scroll
jmp page_view
; Preserve vertical position when moving across a magnified page.
right_page:
ld r0,[r10],pane
dec r0
jnz next_page
ldi r0,2
jmp switch_pane
left_page:
ld r0,[r10],pane
ldi r1,2
cmp r0,r1
jnz prev_page
ldi r0,1
switch_pane:
st r0,[r10],pane
jmp reload_pane
zoom:
ld r0,[r10],pane
ld r2,[r10],scroll
test r0,r0
jnz zoom_out
ldi r0,1
ldi r1,26
mul r2,r1
ldi r1,10
jmp rescale
zoom_out:
ldi r0,0
ldi r1,10
mul r2,r1
ldi r1,26
rescale:
div r2,r1
st r2,[r10],scroll
jmp switch_pane
prev_page:
ld r0,[r10],page_no
test r0,r0
jz page_view
dec r0
ldi r2,2
jmp set_page
next_page:
ld r0,[r10],page_no
ldi r1,9
cmp r0,r1
jz page_view
inc r0
ldi r2,1
set_page:
st r0,[r10],page_no
ld r0,[r10],pane
test r0,r0
jz load_page
st r2,[r10],pane
jmp load_page

get_key:
ld r0,[r12],KEY-MODEL
test r0,r0
jl get_key
jnz got_key
ldi r0,1152
st r0,[r12],ACK0-MODEL
wait 1152
jmp get_key
got_key:
ret
; R0 LBA, R1 sectors, R2:R3 buffer, R4 operation. Z on success.
read_disk:
ldi r4,1
disk_io:
ld r5,[r10],gen
ld r6,[r12],MEDIA_GEN-MODEL
cmp r5,r6
jnz disk_ret
st r0,[r12],LBA-MODEL
st r1,[r12],SECTORS-MODEL
st r2,[r12],TARGET-MODEL
st r3,[r12],TARGET_H-MODEL
ldi r0,0
st r0,[r12],SECTORS_H-MODEL
ldi r0,1
st r0,[r12],CHANNEL-MODEL
st r0,[r12],TOKEN-MODEL
ldi r0,512
st r0,[r12],ACK0-MODEL
st r4,[r12],DISK-MODEL
wait 512
ldi r0,0
st r0,[r12],TOKEN-MODEL
ld r0,[r12],DISK_STATUS-MODEL
ldi r1,2
cmp r0,r1
disk_ret:
ret
.include "vm.inc"
.include "objects.inc"
.include "text.inc"
.include "input.inc"
.include "save.inc"
.include "assets.inc"
