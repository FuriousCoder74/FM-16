; R6 is the view, R8:R9 the command stream. Keep all drawing relative
; to the window origin. Fixed scratch is shared by successive windows.
.equ item_index,158
.equ item_ptr,160
.equ item_x,162
.equ item_y,164
.equ decimal,166

folder_client:
ld r0,[r6]
st r0,[r10],content_x
ld r0,[r6],2
st r0,[r10],content_y
ldi r2,4
ldi r3,20
ld r4,[r6],4
ldi r0,8
sub r4,r0
ldi r5,21
ldi r0,face_color
call fill_area
ldi r2,6
ldi r3,22
ld r0,[r6],path_len
ld r1,[r6],root_len
cmp r0,r1
ldi r0,parent_off
jz show_parent
ldi r0,parent_on
show_parent:
call stamp
ld r2,[r6],4
ldi r0,50
sub r2,r0
ld r0,[r6],details
test r0,r0
ldi r0,view_grid
jz show_mode
ldi r0,view_list
show_mode:
call stamp
ldi r0,96
sub r2,r0
ldi r0,terminal_here
call stamp
; Show the drive's live write-protect setting beside the path.
ld r2,[r6],4
ldi r0,172
sub r2,r0
ldi r3,23
ld r4,[r6],device_ptr
ldi r5,16
ld r0,[r4],presence
ldi r1,3
cmp r0,r1
ldi r0,access_ro
jnz access_badge
ld r1,[r4],probe_error
test r1,r1
jnz access_badge
ldi r0,access_rw
access_badge:
call stamp
; Retain the physical prefix and tail of a long path.
ldi r2,70
ldi r3,26
push r6
ld r6,[r6],device_ptr
call draw_path
pop r6
ldi r2,112
ld r0,[r6],path_len
ld r1,[r6],root_len
sub r0,r1
ld r4,[r6],4
ldi r5,294
sub r4,r5
ldi r5,6
div r4,r5
push r6
cmp r0,r4
jle path_tail
push r4
ldi r0,msg_dots
call stamp
pop r0
ldi r1,4
sub r0,r1
ld r1,[r6],path_len
sub r1,r0
ldi r2,136
path_tail:
add r6,r1
ldi r1,pathname
add r6,r1
ldi r1,glyph_32
call draw_text
pop r6
ld r0,[r6],notice
test r0,r0
jnz folder_message
call draw_paging
ld r2,[r6],4
ldi r0,86
sub r2,r0
ld r3,[r6],6
ldi r0,19
sub r3,r0
ldi r0,actions_tile
call stamp
ld r0,[r6],rows
test r0,r0
jnz folder_items
call preview_active
ldi r0,msg_blank
jnz folder_message
call draw_ghost
jmp client_done
folder_items:
call draw_status
ldi r0,0
draw_items:
st r0,[r10],item_index
mov r4,r0
call entry_address
st r4,[r10],item_ptr
call cell_size
ld r0,[r6],details
test r0,r0
jnz detail_line
call icon_cell
jmp next_cell
detail_line:
call detail_cell
next_cell:
ld r0,[r10],item_index
inc r0
ld r1,[r6],rows
cmp r0,r1
jl draw_items
call draw_ghost
jmp client_done

folder_message:
mov r4,r0
ldi r5,16
ld r4,[r4],4
ldi r5,8
call center_client
ld r1,[r6]
sub r2,r1
ld r1,[r6],2
sub r3,r1
ldi r1,10
add r3,r1
ld r0,[r6],notice
test r0,r0
jnz message_tile
ldi r0,msg_blank
message_tile:
call stamp
jmp client_done

draw_paging:
ld r3,[r6],6
ldi r0,19
sub r3,r0
ldi r2,7
ld r1,[r6],page_num
dec r1
ldi r0,prev_off
jz show_previous
ldi r0,prev_on
show_previous:
call stamp
ldi r2,99
ld r1,[r6],more
test r1,r1
ldi r0,next_off
jz show_next
ldi r0,next_on
show_next:
call stamp
ldi r0,4
add r3,r0
ldi r2,88
ld r0,[r6],page_num
ldi r1,0
jmp number_right

draw_status:
ld r3,[r6],6
ldi r0,15
sub r3,r0
ldi r2,155
ld r0,[r6],too_long
test r0,r0
ldi r0,msg_long
jnz stamp
call selected_entry
ld r0,[r4],12
ldi r1,1
test r0,r1
ldi r0,msg_open
jnz stamp
ld r0,[r4],16
ld r1,[r4],18
ldi r2,214
call number_right
ldi r2,220
ldi r0,msg_bytes
call stamp
call selected_entry
ld r2,[r6],4
ldi r0,402
cmp r2,r0
jl no_protection
ldi r2,261
show_protection:
ld r0,[r4],12
ldi r1,2
test r0,r1
jz no_protection
ldi r0,msg_locked
jmp stamp
no_protection:
ret

; R4,R5 are the shared cell size. Center each drawing and caption.
cell_center:
ld r0,[r10],item_index
mov r2,r0
ldi r1,3
and r2,r1
mul r2,r4
ldi r1,2
shr r0,r1
mov r3,r0
mul r3,r5
ldi r1,1
shr r4,r1
shr r5,r1
add r2,r4
add r3,r5
ldi r0,8
add r2,r0
ldi r0,44
add r3,r0
st r2,[r10],item_x
st r3,[r10],item_y
ret
icon_cell:
call cell_center
ld r0,[r10],item_index
ld r1,[r6],chosen
cmp r0,r1
jnz plain_icon
ldi r0,21
sub r2,r0
ldi r0,23
sub r3,r0
ldi r0,focus_tile
call stamp
ldi r0,5
add r2,r0
ldi r0,4
add r3,r0
jmp show_icon
plain_icon:
ldi r0,16
sub r2,r0
ldi r0,19
sub r3,r0
show_icon:
call file_kind
ldi r1,art_folder
add r0,r1
call stamp
ld r4,[r10],item_ptr
ldi r5,16
ldi r0,0
measure_basename:
ldb r1,[r4]
test r1,r1
jz measured_name
inc r4
inc r0
ldi r1,12
cmp r0,r1
jl measure_basename
measured_name:
ldi r1,3
mul r0,r1
ld r2,[r10],item_x
sub r2,r0
ld r3,[r10],item_y
ldi r1,12
add r3,r1
ld r0,[r10],item_index
ld r1,[r6],chosen
cmp r0,r1
ldi r1,glyph_32
jnz draw_basename
push r2
push r3
ldi r0,4
sub r2,r0
ldi r0,3
sub r3,r0
ld r4,[r10],item_x
sub r4,r2
add r4,r4
ldi r5,13
ldi r0,teal_color
call fill_area
pop r3
pop r2
ldi r1,white_32
draw_basename:
push r6
ld r6,[r10],item_ptr
ldi r0,12
call draw_text
pop r6
ret

detail_cell:
ld r0,[r10],item_index
mov r3,r0
mul r3,r5
ldi r1,44
add r3,r1
push r5
ld r1,[r6],chosen
cmp r0,r1
jnz detail_text
ldi r2,8
ldi r0,ice_color
call fill_area
detail_text:
pop r5
ldi r1,1
shr r5,r1
add r3,r5
ldi r0,4
sub r3,r0
ldi r2,16
ldi r1,glyph_32
call draw_basename
ldi r2,112
call file_kind
push r0
ldi r1,kind_folder
add r0,r1
call stamp
pop r0
test r0,r0
jz detail_flags
ld r2,[r6],4
ldi r0,132
sub r2,r0
ld r4,[r10],item_ptr
ldi r5,16
ld r0,[r4],16
ld r1,[r4],18
call number_right
ld r2,[r6],4
ldi r0,126
sub r2,r0
ldi r0,msg_bytes
call stamp
detail_flags:
ld r2,[r6],4
ldi r0,76
sub r2,r0
ld r4,[r10],item_ptr
ldi r5,16
jmp show_protection

; Matching descriptor offsets for both icon art and type labels.
file_kind:
ld r4,[r10],item_ptr
ldi r5,16
ld r1,[r4],12
ldi r0,1
test r1,r0
ldi r0,0
jnz kind_done
ldi r0,12
suffix_loop:
ldb r1,[r4]
test r1,r1
jz suffix_end
inc r4
dec r0
jnz suffix_loop
suffix_end:
ldi r1,8
cmp r0,r1
jg generic_file
ldb r0,[r4],-4
ldi r1,46
cmp r0,r1
jnz generic_file
ldb r0,[r4],-3
ldb r1,[r4],-2
ldi r5,8
shl r0,r5
or r0,r1
ldi r5,16
ldb r1,[r4],-1
ldi r4,0x4558
cmp r0,r4
jnz image_type
ldi r4,69
cmp r1,r4
ldi r0,16
jz kind_done
jmp generic_file
image_type:
ldi r4,0x4152
cmp r0,r4
jnz image_ext
ldi r4,84
cmp r1,r4
jz image_file
jmp generic_file
image_ext:
ldi r4,0x494d
cmp r0,r4
jnz generic_file
ldi r4,71
cmp r1,r4
jnz generic_file
image_file:
ldi r0,24
ret
generic_file:
ldi r0,8
kind_done:
ret

; Unsigned R0:R1 in decimal, with R2 initially just past the last digit.
; Long division by ten in base 256 keeps every intermediate in 16 bits.
number_right:
ldi r4,glyph_48
number_style:
st r4,[r10],digit_style
st r0,[r10],decimal
st r1,[r10],decimal+2
push r6
push r7
next_digit:
call decimal_digit
push r1
ldi r4,3
shl r0,r4
ld r4,[r10],digit_style
add r0,r4
ldi r4,6
sub r2,r4
call stamp
pop r1
test r1,r1
jnz next_digit
pop r7
pop r6
ret

; R0 remainder, R1 zero if there are no further digits.
decimal_digit:
ldi r6,decimal+3
ldi r7,16
ldi r0,0
ldi r1,0
divide_byte:
ldi r4,8
shl r0,r4
ldb r4,[r6]
or r0,r4
mov r4,r0
ldi r5,10
div r4,r5
mod r0,r5
stb r4,[r6]
or r1,r4
dec r6
ldi r4,decimal
cmp r6,r4
jge divide_byte
ret
