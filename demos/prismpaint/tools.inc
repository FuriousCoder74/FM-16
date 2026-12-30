; Resolve R8,R9 through the row table. Preserves both coordinates.
position:
mov r2,r9
add r2,r2
add r2,r2
ldi r3,19
ldi r0,0xec00
add r2,r0
ld r0,[r2]
ld r3,[r2],2
mov r2,r0
add r2,r8
jnc position_ok
inc r3
position_ok:
ret
sample:
call position
ldb r4,[r2]
jmp set_ink
remember:
st r8,[r10],last_x
st r9,[r10],last_y
ret

; Integer line from the last mouse event. Stamp a clipped square at
; each point, with a single undo record for the entire drag.
drag:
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
push r4
push r5
push r6
push r7
push r8
push r9
mov r8,r2
mov r9,r3
; Split width - 1 around the pointer. Even widths extend one
; pixel farther to the right and bottom, including at zoom.
ld r0,[r10],brush_index
mov r1,r0
ldi r4,1
shr r0,r4
sub r1,r0
mov r4,r8
mov r5,r9
add r4,r1
add r5,r1
ld r1,[r10],width
cmp r4,r1
jl right_ok
mov r4,r1
dec r4
right_ok:
ld r1,[r10],height
cmp r5,r1
jl bottom_ok
mov r5,r1
dec r5
bottom_ok:
sub r8,r0
jge left_ok
ldi r8,0
left_ok:
sub r9,r0
jge top_ok
ldi r9,0
top_ok:
sub r4,r8
inc r4
ld r6,[r10],stroke
stamp_row:
call position
mov r7,r4
ld r1,[r10],texture
test r1,r1
jz stamp
ld r0,[r10],tool
ldi r7,69
cmp r0,r7
mov r7,r4
jz stamp
; Index the immutable mask by image coordinates, even across canvas
; banks and clipped strokes. Repeated stamps never darken overlaps.
push r4
push r5
dec r1
mov r4,r8
texture_pixel:
mov r0,r9
ldi r5,8
shl r0,r5
ldi r5,255
and r5,r4
or r0,r5
ldi r5,brushes
add r0,r5
jnc brush_mask_read
inc r1
brush_mask_read:
lpmb r5,[r0]
test r5,r5
jz brush_mask_skip
stb r6,[r2]
brush_mask_skip:
ld r1,[r10],texture
dec r1
inc r4
inc r2
jnz brush_mask_next
inc r3
brush_mask_next:
dec r7
jnz texture_pixel
pop r5
pop r4
jmp next_stamp_row
stamp:
stb r6,[r2]
inc r2
jnz stamp_next
inc r3
stamp_next:
dec r7
jnz stamp
next_stamp_row:
inc r9
cmp r9,r5
jle stamp_row
pop r9
pop r8
pop r7
pop r6
pop r5
pop r4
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
call refresh
jmp loop

magnify:
ld r6,[r10],zoom
ldi r0,8
cmp r6,r0
jge center
add r6,r6
st r6,[r10],zoom
center:
mov r0,r8
ld r1,[r10],pitch
ld r2,[r10],width
call origin
st r0,[r10],pan_x
mov r0,r9
ld r1,[r10],rows
ld r2,[r10],height
call origin
st r0,[r10],pan_y
jmp pen
origin:
div r1,r6
sub r2,r1
ldi r3,1
shr r1,r3
sub r0,r1
cmp r0,r2
jle clamp
mov r0,r2
clamp:
test r0,r0
jge in_range
ldi r0,0
in_range:
ret

; Copy uses a separate surface so paste can overlap the source, and
; survives undo, new images, changes of resolution, and file transfers.
begin_copy:
st r8,[r10],start_x
st r9,[r10],start_y
ldi r0,2
st r0,[r10],held
call remember
call upload_art
jmp outline
selection:
ld r0,[r10],last_x
cmp r0,r8
jnz moved
ld r0,[r10],last_y
cmp r0,r9
jz loop
moved:
call remember
call render_view
outline:
; Four Prism lines on the display page only.
ld r2,[r10],start_x
ld r3,[r10],start_y
ld r4,[r10],last_x
ld r5,[r10],last_y
ld r0,[r10],pan_x
sub r2,r0
sub r4,r0
ld r0,[r10],pan_y
sub r3,r0
sub r5,r0
ld r0,[r10],zoom
mul r2,r0
mul r3,r0
mul r4,r0
mul r5,r0
ldi r6,command
ldi r7,16
ldi r8,4
edge:
ldi r0,10
st r0,[r6]
ldi r0,12
st r0,[r6],2
ldi r0,0
st r0,[r6],4
st r0,[r6],6
ld r0,[r10],pitch
st r0,[r6],8
st r0,[r6],12
ld r0,[r10],rows
st r0,[r6],10
ldi r0,7
st r0,[r6],14
st r2,[r6],16
st r3,[r6],18
ldi r0,1
test r8,r0
jnz edge_y
mov r0,r2
mov r2,r4
mov r4,r0
jmp edge_end
edge_y:
mov r0,r3
mov r3,r5
mov r5,r0
edge_end:
st r2,[r6],20
st r3,[r6],22
ldi r0,24
add r6,r0
dec r8
jnz edge
st r8,[r6]
ldi r0,2
st r0,[r6],2
ldi r6,100
call run_list
jmp loop

copy_rect:
ld r8,[r10],start_x
ld r0,[r10],last_x
cmp r8,r0
jle ordered_x
mov r1,r8
mov r8,r0
mov r0,r1
ordered_x:
sub r0,r8
inc r0
st r0,[r10],clip_w
ld r9,[r10],start_y
ld r0,[r10],last_y
cmp r9,r0
jle ordered_y
mov r1,r9
mov r9,r0
mov r0,r1
ordered_y:
sub r0,r9
inc r0
st r0,[r10],clip_h
call mirror_address
st r2,[r10],command+14
st r3,[r10],command+16
ld r0,[r10],width
st r0,[r10],command+18
ldi r0,clip&65535
st r0,[r10],command+4
ldi r0,clip>>16
st r0,[r10],command+6
ld r0,[r10],clip_w
st r0,[r10],command+8
st r0,[r10],command+12
ld r0,[r10],clip_h
st r0,[r10],command+10
call rectangle
ldi r0,86
jmp select_tool
paste:
ld r0,[r10],clip_w
test r0,r0
jz empty_clip
call snapshot
call upload_art
call mirror_address
st r2,[r10],command+4
st r3,[r10],command+6
ld r0,[r10],width
st r0,[r10],command+12
sub r0,r8
ld r1,[r10],clip_w
st r1,[r10],command+18
cmp r0,r1
jle paste_width
mov r0,r1
paste_width:
st r0,[r10],command+8
ld r0,[r10],height
sub r0,r9
ld r1,[r10],clip_h
cmp r0,r1
jle paste_height
mov r0,r1
paste_height:
st r0,[r10],command+10
ldi r0,clip&65535
st r0,[r10],command+14
ldi r0,clip>>16
st r0,[r10],command+16
call rectangle
call download_art
jmp pen
mirror_address:
call position
ldi r0,(mirror&65535)-paper
add r2,r0
jnc low_address
inc r3
low_address:
ldi r0,16-(mirror>>16)
sub r3,r0
ret
rectangle:
ldi r0,2
st r0,[r10],command
st r0,[r10],command+22
ldi r0,10
st r0,[r10],command+2
ldi r0,0
st r0,[r10],command+20
ldi r6,24
jmp run_list

clear:
call snapshot
ld r0,[r10],ink
call wipe
jmp show
wipe:
mov r1,r0
ldi r2,8
shl r1,r2
or r0,r1
st r0,[r10],shade
ldi r1,shade
st r1,[r12],D3_SRC-MODEL
st r11,[r12],D3_SRC_H-MODEL
ldi r1,paper
st r1,[r12],D3_DST-MODEL
st r11,[r12],D3_DST_H-MODEL
ld r1,[r10],len_lo
st r1,[r12],D3_LEN-MODEL
ld r1,[r10],len_hi
st r1,[r12],D3_LEN_H-MODEL
jmp repeat_word

; Four-way flood. Turn paper into a search map: 0 is blocked, 1 is
; unvisited, 2..5 point undo_page to a parent and 6 marks the root. Thus a
; winding 256000-pixel path needs no stack. Merge against the snapshot.
flood:
call position
ldb r6,[r2]
ld r7,[r10],ink
cmp r6,r7
jz pen
ldi r2,paper
ldi r3,16
ld r4,[r10],blocks
mask_block:
ldi r5,64000
mask_pixel:
ldb r0,[r2]
cmp r0,r6
ldi r0,0
jnz mask_write
inc r0
mask_write:
stb r0,[r2]
inc r2
jnz mask_next
inc r3
mask_next:
dec r5
jnz mask_pixel
dec r4
jnz mask_block
call position
ld r6,[r10],width
ld r7,[r10],height
dec r7
ldi r1,1
ldi r0,6
enter:
stb r0,[r2]
search:
test r8,r8
jz east
ldb r0,[r2],-1
cmp r0,r1
jz go_left
east:
inc r8
cmp r8,r6
jz boundary
ldb r0,[r2],1
cmp r0,r1
jz go_right
boundary:
dec r8
mov r4,r2
mov r5,r3
test r9,r9
jz south
sub r4,r6
jc north_bank
dec r5
north_bank:
ldb r0,[r4]
cmp r0,r1
jz go_up
south:
cmp r9,r7
jz retreat
mov r4,r2
mov r5,r3
add r4,r6
jnc south_bank
inc r5
south_bank:
ldb r0,[r4]
cmp r0,r1
jz go_down
retreat:
ldb r0,[r2]
ldi r4,2
cmp r0,r4
jz back_right
inc r4
cmp r0,r4
jz back_left
inc r4
cmp r0,r4
jz back_down
inc r4
cmp r0,r4
jnz merge
dec r9
sub r2,r6
jc search
dec r3
jmp search
back_down:
inc r9
add r2,r6
jnc search
inc r3
jmp search
back_left:
dec r8
sub r2,r1
jc search
dec r3
jmp search
back_right:
inc r8
add r2,r1
jnc search
inc r3
jmp search
go_left:
dec r8
ldi r0,2
sub r2,r1
jc enter
dec r3
jmp enter
go_right:
ldi r0,3
add r2,r1
jnc enter
inc r3
jmp enter
go_up:
dec r9
ldi r0,4
jmp go_row
go_down:
inc r9
ldi r0,5
go_row:
mov r2,r4
mov r3,r5
jmp enter
merge:
ldi r8,paper
ldi r9,16
ld r0,[r10],blocks
ldi r1,40
mul r0,r1
st r0,[r10],flat
ldi r2,undo_page&65535
ldi r3,32+(undo_page>>16)
merge_block:
push r2
push r3
ldi r4,0xf240
ldi r5,19
ldi r6,1600
call copy
ld r7,[r10],ink
ldi r1,2
merge_pixel:
ldb r0,[r8]
cmp r0,r1
jc painted
ldb r0,[r4]
jmp merged
painted:
mov r0,r7
merged:
stb r0,[r8]
inc r8
jnz merge_next
inc r9
merge_next:
inc r4
dec r6
jnz merge_pixel
pop r3
pop r2
ldi r0,1600
add r2,r0
jnc more_blocks
inc r3
more_blocks:
ld r0,[r10],flat
dec r0
st r0,[r10],flat
jnz merge_block
jmp pen
