; INT 3 uses bank 18 internally. Stage all pixels in VRAM and transfer
; one 64000-byte chunk at a time through the low DRAM window.
save:
ldi r10,saving_text
call busy_screen
call upload_art
ldi r0,2
st r0,[r10],io_op
jmp image_io
reload:
call snapshot
load_files:
ldi r10,opening_text
call busy_screen
ldi r0,1
st r0,[r10],io_op
call metadata
jnz failed
ld r0,[r10],info
ldi r1,0x5050
cmp r0,r1
jnz failed
ld r0,[r10],info+2
ldi r1,0x3130
cmp r0,r1
jnz failed
ld r0,[r10],width
dec r0
ldi r1,640
cmp r0,r1
jc failed
ld r0,[r10],height
dec r0
ldi r1,400
cmp r0,r1
jc failed
call dimensions
image_io:
ld r0,[r12],MEDIA_GEN-MODEL
ld r1,[r10],media_id
cmp r0,r1
jnz failed
ldi r2,small_name&65535
ld r8,[r10],blocks
ldi r1,1
cmp r8,r1
jz open_image
ldi r2,large_name&65535
open_image:
ldi r3,16
ldi r0,0
int 3
test r0,r0
jnz failed
ld r0,[r10],len_lo
cmp r0,r1
jnz bad_image
ld r0,[r10],len_hi
cmp r0,r2
jnz bad_image
ldi r6,mirror&65535
ldi r7,32+(mirror>>16)
chunk:
ld r9,[r10],io_op
ldi r0,2
cmp r9,r0
jnz chunk_io
mov r2,r6
mov r3,r7
ldi r4,paper
ldi r5,16
call stage
chunk_io:
mov r0,r9
ldi r2,paper
ldi r3,16
ldi r4,64000
int 3
test r0,r0
jnz bad_image
ldi r0,1
cmp r9,r0
jnz next_chunk
ldi r2,paper
ldi r3,16
mov r4,r6
mov r5,r7
call stage
next_chunk:
ldi r0,64000
add r6,r0
jnc same_bank
inc r7
same_bank:
dec r8
jnz chunk
ldi r0,4
int 3
test r0,r0
jnz failed
ldi r2,pal_name&65535
ldi r4,512
ldi r5,colors
call file_io
jnz failed
ldi r0,2
cmp r9,r0
jnz loaded
call metadata
jnz failed
call download_art
jmp saved
loaded:
call download_art
ld r0,[r10],startup
test r0,r0
jz reset_view
ldi r0,0
st r0,[r10],startup
call snapshot
jmp reset_view
bad_image:
ldi r0,4
int 3
failed:
ld r0,[r10],startup
test r0,r0
jnz quit
ld r0,[r10],io_op
dec r0
jnz save_failed
call restore_art
jmp show_error
save_failed:
call download_art
jmp show_error
metadata:
ldi r2,info_name&65535
ldi r4,8
ldi r5,info
jmp file_io
.include "io.inc"
stage:
push r6
push r7
ldi r6,64000
call copy
pop r7
pop r6
ret

; Snapshot dimensions, palette and canvas together. No view state or UI.
snapshot:
ldi r2,info
ldi r3,16
ldi r4,history&65535
ldi r5,47
ldi r6,520
call copy
ldi r2,paper
ldi r3,16
ldi r4,undo_page&65535
ldi r5,32+(undo_page>>16)
jmp copy_art
undo:
call restore_art
jmp reset_view
restore_art:
ldi r2,history&65535
ldi r3,47
ldi r4,info
ldi r5,16
ldi r6,520
call copy
call dimensions
ldi r2,undo_page&65535
ldi r3,32+(undo_page>>16)
jmp to_paper
download_art:
ldi r2,mirror&65535
ldi r3,32+(mirror>>16)
to_paper:
ldi r4,paper
ldi r5,16
jmp copy_art
upload_art:
ldi r2,paper
ldi r3,16
ldi r4,mirror&65535
ldi r5,32+(mirror>>16)
copy_art:
ld r6,[r10],len_lo
ld r7,[r10],len_hi
jmp dma
copy:
ldi r7,0
dma:
ldi r0,4
int 4
ret

dimensions:
ld r0,[r10],width
ldi r2,320
cmp r0,r2
jg large
ld r0,[r10],height
ldi r3,200
cmp r0,r3
jg large
ldi r4,1
ldi r5,64000
ldi r6,0
jmp sized
large:
ldi r2,640
ldi r3,400
ldi r4,4
ldi r5,256000&65535
ldi r6,3
sized:
st r2,[r10],pitch
st r3,[r10],rows
st r4,[r10],blocks
st r5,[r10],len_lo
st r6,[r10],len_hi
; Precompute full row pointers. Even the last 640-pixel row fits
; below 13ec00, leaving 4 KiB before the ROM's reserved area.
ldi r2,0xec00
ldi r3,19
ldi r4,paper
ldi r5,16
ld r6,[r10],width
ld r7,[r10],height
make_row:
st r4,[r2]
st r5,[r2],2
ldi r0,4
add r2,r0
add r4,r6
jnc next_row
inc r5
next_row:
dec r7
jnz make_row
ret
