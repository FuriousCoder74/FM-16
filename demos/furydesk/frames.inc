; Draw from the bottom of the stack up. A higher window covers all lower
; content, including shadows. A record is four words: x, y, width, height.
draw_stack:
ld r4,[r10],page_record
ldi r5,16
ld r1,[r10],open_count
st r1,[r4],previous_count
ldi r0,previous_bounds
add r4,r0
stack_loop:
test r1,r1
jz stack_finished
dec r1
push r1
mov r6,r1
add r6,r6
ldi r0,order
ld r1,[r10],reference_frame
test r1,r1
jnz set_cover
add r0,r6
set_cover:
st r0,[r10],cover_end
ldi r7,16
ld r6,[r6],order
; Keep a copy of this page's actual painted bounds for its next repair.
call copy_bounds
ldi r0,8
add r4,r0
push r4
call frame_covered
jnz frame_skipped
call draw_frame
frame_skipped:
pop r4
ldi r5,16
pop r1
jmp stack_loop
stack_finished:
call draw_warning
ld r4,[r10],page_record
ld r0,[r10],menu_open
st r0,[r4],previous_menu
test r0,r0
jz draw_preview
ld r0,[r10],menu_count
ldi r1,20
mul r0,r1
ldi r1,105
add r0,r1
st r0,[r4],previous_menu
ldi r2,232
ldi r3,1
ldi r0,selected_menu
call stamp
ldi r3,20
ldi r0,window_menu
call stamp
ld r1,[r10],open_count
ldi r6,order
menu_marks:
test r1,r1
jz menu_folders
push r1
ld r0,[r6]
ldi r1,drive_win
ldi r3,30
cmp r0,r1
jz menu_mark
ldi r1,about_win
cmp r0,r1
jnz skip_mark
ldi r3,50
menu_mark:
ldi r2,240
ldi r1,order
cmp r1,r6
ldi r0,open_mark
jnz draw_mark
ldi r0,focus_mark
draw_mark:
call stamp
skip_mark:
inc r6
inc r6
pop r1
dec r1
jmp menu_marks

menu_folders:
ldi r3,104
ldi r6,menu_list
ld r1,[r10],menu_count
next_menu_folder:
test r1,r1
jz draw_preview
push r1
push r6
ldi r2,232
ldi r0,menu_folder
call stamp
ld r6,[r6]
ldi r0,5
add r3,r0
ld r0,[r10],order
cmp r0,r6
ldi r0,open_mark
jnz folder_mark
ldi r0,focus_mark
folder_mark:
ldi r2,240
call stamp
ldi r2,253
ldi r0,folders
cmp r6,r0
jge folder_menu_name
call term_title_offset
ldi r1,menu_term_0
add r0,r1
call stamp
jmp menu_row_done
folder_menu_name:
ldi r0,pathname
add r6,r0
ldi r0,25
ldi r1,glyph_32
call draw_text
menu_row_done:
ldi r0,15
add r3,r0
pop r6
inc r6
inc r6
pop r1
dec r1
jmp next_menu_folder

; R6:R7 is the window. Crop the shared border tiles to the window size.
draw_frame:
ld r2,[r6]
ld r3,[r6],2
ld r4,[r6],4
ldi r5,20
ld r1,[r10],order
cmp r1,r6
ldi r0,bar_front
jz draw_bar
ldi r0,bar_back
draw_bar:
call repeat_strip
ld r3,[r6],6
ld r0,[r6],2
add r3,r0
ldi r5,22
sub r3,r5
ld r4,[r6],4
ldi r0,bottom_edge
call repeat_strip
ld r3,[r6],2
ldi r4,4
ld r5,[r6],6
ldi r0,left_edge
call crop
ld r0,[r6],4
add r2,r0
ldi r4,4
sub r2,r4
ld r5,[r6],6
ldi r0,right_edge
call crop
ldi r4,4
add r2,r4
add r3,r4
ld r5,[r6],6
ldi r0,shadow_side
call crop
ld r2,[r6]
ldi r5,4
add r2,r5
ld r0,[r6],6
add r3,r0
sub r3,r5
ld r4,[r6],4
sub r4,r5
ldi r0,shadow_bottom
call repeat_strip

; Top left close, top right depth, bottom right sizing grip.
ld r2,[r6]
ld r3,[r6],2
ld r1,[r10],order
cmp r6,r1
ldi r0,close_front
jz draw_close
ldi r0,close_back
draw_close:
call stamp
ld r0,[r6],4
add r2,r0
ldi r1,20
sub r2,r1
ldi r0,depth_tile
call stamp
ld r0,[r6],6
add r3,r0
ldi r0,19
sub r3,r0
ldi r0,grip_tile
call stamp
ld r2,[r6]
ldi r1,12
add r2,r1
ldi r1,5
add r3,r1
ldi r1,drive_win
cmp r6,r1
ldi r0,drive_keys
jz draw_keys
ldi r1,about_win
cmp r6,r1
jnz folder_title
ldi r0,about_keys
draw_keys:
call stamp

; Each title pair and the content background use the same shared frame.
ldi r0,drive_front
ldi r1,drive_win
cmp r6,r1
jz title_state
ldi r0,about_front
jmp title_state
folder_title:
ldi r0,folders
cmp r6,r0
jge volume_title
call term_title_offset
ldi r1,terminal_0_front
add r0,r1
jmp title_state
volume_title:
; Use the mounted label when available. The path below always carries
; the physical ID, even when two labels are identical.
push r6
ld r0,[r6],notice
ldi r1,msg_changed
cmp r0,r1
ld r6,[r6],device_ptr
jz physical_title
ldb r0,[r6],16
test r0,r0
jz physical_title
pop r6
ld r2,[r6],4
ldi r0,88
sub r2,r0
ldi r0,1
shr r2,r0
ld r0,[r6]
add r2,r0
ld r3,[r6],2
ldi r0,3
add r3,r0
ld r1,[r10],order
cmp r1,r6
ldi r0,face_color
ldi r1,glyph_32
jnz title_label
ldi r0,teal_color
ldi r1,white_32
title_label:
push r1
ldi r4,88
ldi r5,15
call fill_area
pop r1
push r6
ld r6,[r6],device_ptr
push r1
call name_length
pop r1
ldi r4,3
mul r0,r4
sub r2,r0
ldi r0,44
add r2,r0
ldi r0,4
add r3,r0
call draw_name
pop r6
jmp client_area
physical_title:
call device_offset
pop r6
ldi r1,folder_0_front
add r0,r1
title_state:
ld r1,[r10],order
cmp r1,r6
jz title_center
ldi r1,drive_back-drive_front
add r0,r1
title_center:
mov r4,r0
ldi r5,16
ld r4,[r4],4
ld r2,[r6],4
sub r2,r4
ldi r1,1
shr r2,r1
ld r1,[r6]
add r2,r1
ld r3,[r6],2
ldi r1,3
add r3,r1
call stamp
client_area:
ld r2,[r6]
ld r3,[r6],2
ld r4,[r6],4
ld r5,[r6],6
ldi r1,4
add r2,r1
ldi r1,8
sub r4,r1
ldi r1,20
add r3,r1
ldi r1,42
sub r5,r1
ldi r1,folders
cmp r6,r1
ldi r0,paper_color
jge draw_client
ldi r1,drive_win
cmp r6,r1
jz draw_client
ldi r0,ink_color
draw_client:
call exposed_area
; Let Prism draw the frame and fill while we assemble the glyphs.
call flush_batch
ldi r0,drive_win
cmp r6,r0
jz drive_client
ldi r0,folders
cmp r6,r0
jge folder_client
ldi r0,terminals
cmp r6,r0
jge terminal_client
ldi r4,266
ldi r5,70
call center_client
ldi r0,about_content
jmp stamp
drive_client:
ldi r4,340
ldi r5,58
call center_client
st r2,[r10],content_x
st r3,[r10],content_y
call drive_info
client_done:
ldi r0,0
st r0,[r10],content_x
st r0,[r10],content_y
ret

; Center the content (R4 x R5) between the 20 px title and 22 px footer.
center_client:
ld r2,[r6],4
sub r2,r4
ld r3,[r6],6
ldi r0,42
sub r3,r0
sub r3,r5
ldi r0,1
shr r2,r0
shr r3,r0
ld r0,[r6]
add r2,r0
ld r0,[r6],2
add r3,r0
ldi r0,20
add r3,r0
ret


; Emit as many complete 64-pixel strips as fit, then one cropped tail.
; Preserve the left edge in R2. Crop takes the same arguments as this call.
repeat_strip:
push r2
next_strip:
ldi r1,64
cmp r4,r1
jle strip_tail
push r0
push r4
push r5
mov r4,r1
call crop
pop r5
pop r4
pop r0
ldi r1,64
add r2,r1
sub r4,r1
jmp next_strip
strip_tail:
call crop
pop r2
ret

; A capacity error occupies the menu strip until the next input.
clear_warning_bar:
ld r1,[r10],warning
test r1,r1
jz no_warning
ldi r1,0
st r1,[r10],warning
inc r1
st r1,[r10],dirty
no_warning:
ret
draw_warning:
ld r4,[r10],page_record
ldi r5,16
ld r0,[r10],warning
st r0,[r4],previous_warning
test r0,r0
jz no_warning
ldi r2,104
ldi r3,1
jmp stamp
