.equ digit_style,0x5326
; Inline action strip on the front window, after all clients. The tallest
; form fits a 360 x 124 terminal and shows two full 127-byte paths.
draw_actions:
ld r0,[r10],action_state
test r0,r0
jz action_done
ldi r1,waiting_drop
cmp r0,r1
jz action_done
ld r6,[r10],order
ldi r7,16
ld r1,[r6]
st r1,[r10],content_x
ld r1,[r6],2
st r1,[r10],content_y
ldi r5,46
ldi r1,confirming
cmp r0,r1
jnz panel_bounds
ld r0,[r10],file_op
ldi r1,launch_op
cmp r0,r1
jz tall_panel
ldi r5,68
ldi r2,path_one
call long_display
jnz tall_panel
ld r0,[r10],file_op
ldi r1,16
cmp r0,r1
jl panel_bounds
ldi r1,17
cmp r0,r1
jg panel_bounds
ldi r2,path_two
call long_display
jz panel_bounds
tall_panel:
ldi r5,100
panel_bounds:
ld r3,[r6],6
sub r3,r5
st r3,[r10],panel_top
dec r5
dec r5
ld r4,[r6],4
ldi r0,8
sub r4,r0
ldi r2,4
ldi r0,ink_color
call fill_area
ld r4,[r6],4
ldi r0,8
sub r4,r0
ldi r5,2
ldi r0,teal_color
call fill_area
ldi r2,12
ldi r0,8
add r3,r0
ld r0,[r10],action_state
ldi r1,tools_open
cmp r0,r1
jz draw_tools
ldi r1,failed_action
cmp r0,r1
jz draw_file_error
ldi r1,checking
cmp r0,r1
jz draw_check
ldi r1,writing
cmp r0,r1
jz draw_work
ld r0,[r10],file_op
ldi r1,launch_op
cmp r0,r1
jz draw_launch
call operation_offset
ldi r1,heading_new
add r0,r1
call stamp
ld r0,[r10],action_state
ldi r1,naming
cmp r0,r1
jz draw_name_field
ld r0,[r10],file_op
ldi r1,17
cmp r0,r1
jz copy_heading
inc r1
cmp r0,r1
jnz show_paths
ldi r2,110
ldi r0,file_permanent&65535
call amber_label
jmp show_paths
copy_heading:
ld r2,[r6],4
ldi r0,52
sub r2,r0
ld r0,[r10],source_info+16
ld r1,[r10],source_info+18
ldi r4,white_48
call number_style
ld r2,[r6],4
ldi r0,46
sub r2,r0
ldi r0,file_bytes&65535
call white_label
show_paths:
ld r3,[r10],panel_top
ldi r0,20
add r3,r0
ldi r2,12
ld r0,[r10],file_op
ldi r1,16
cmp r0,r1
jl single_path
ldi r1,17
cmp r0,r1
jg single_path
ldi r0,file_from&65535
call mint_label
ldi r0,path_one
call wrapped_path
ldi r0,2
add r3,r0
ldi r2,12
ldi r0,file_to&65535
call mint_label
ldi r0,path_two
call wrapped_path
jmp choice_buttons
single_path:
ldi r0,file_path&65535
call mint_label
ldi r0,path_one
call wrapped_path
choice_buttons:
ldi r2,12
ld r3,[r6],6
ldi r0,18
sub r3,r0
ldi r0,file_keys&65535
call mint_label
call draw_cancel
ld r0,[r10],file_op
ldi r1,launch_op
cmp r0,r1
jz launch_button
call operation_offset
ldi r1,create_tile
add r0,r1
call stamp
mark_choice:
ld r0,[r10],file_focus
test r0,r0
ldi r4,80
jnz mark_button
ldi r0,66
sub r2,r0
ldi r4,60
mark_button:
ldi r0,16
add r3,r0
ldi r0,gold_color
ldi r5,2
call fill_area
jmp client_done
action_done:
ret

long_display:
ldi r3,16
ldi r1,48
measure_path:
ldb r0,[r2]
test r0,r0
jz action_done
inc r2
dec r1
jnz measure_path
ldb r0,[r2]
test r0,r0
ret
wrapped_path:
push r6
mov r6,r0
next_wrap:
ldi r2,48
ldi r0,48
ldi r1,white_32
call draw_text
ldi r0,10
add r3,r0
ldi r0,336
cmp r2,r0
jl wrap_end
ldi r0,48
add r6,r0
ldb r0,[r6]
test r0,r0
jnz next_wrap
wrap_end:
pop r6
ret
operation_offset:
ld r0,[r10],file_op
ldi r1,15
sub r0,r1
ldi r1,3
shl r0,r1
ret
draw_cancel:
ld r2,[r6],4
ldi r0,156
sub r2,r0
ld r3,[r6],6
ldi r0,22
sub r3,r0
ldi r0,cancel_tile
call stamp
ldi r0,66
add r2,r0
ret
draw_name_field:
ldi r2,100
ld r0,[r10],file_op
ldi r1,16
cmp r0,r1
jnz field_input
push r6
ldi r6,source_info
ldi r0,12
ldi r1,white_32
call draw_text
pop r6
field_input:
ldi r2,12
ld r3,[r6],6
ldi r0,18
sub r3,r0
ldi r0,file_enter&65535
call mint_label
ldi r2,48
ldi r0,new_name
call white_label
ldi r0,gold_color
ldi r4,4
ldi r5,9
call fill_area
call draw_cancel
ldi r0,review_tile
call stamp
jmp client_done
draw_tools:
ldi r0,file_select&65535
call amber_label
ldi r2,10
ld r3,[r6],6
ldi r0,22
sub r3,r0
ldi r0,tool_copy
tool_tile:
push r0
call stamp
ldi r1,68
add r2,r1
pop r0
ldi r1,8
add r0,r1
ldi r1,tool_delete
cmp r0,r1
jle tool_tile
jmp client_done
draw_file_error:
ld r0,[r10],file_error
call amber_label
ldi r2,12
ldi r0,20
add r3,r0
ldi r0,file_dismiss&65535
call mint_label
jmp client_done
draw_check:
ldi r0,file_check&65535
jmp draw_work_text
draw_work:
ld r0,[r10],file_op
ldi r1,launch_op
cmp r0,r1
jnz writing_file
ld r0,[r10],launch_host
test r0,r0
ldi r0,launch_leave&65535
jz draw_work_text
ldi r0,launch_start&65535
jmp draw_work_text
writing_file:
ld r0,[r10],file_op
ldi r1,17
cmp r0,r1
ldi r0,file_work&65535
jnz draw_work_text
ldi r0,copy_work&65535
draw_work_text:
ldi r1,11
add r3,r1
call amber_label
jmp client_done
amber_label:
ldi r1,amber_32
jmp panel_label
mint_label:
ldi r1,mint_32
jmp panel_label
white_label:
ldi r1,white_32
panel_label:
push r6
mov r6,r0
ldi r0,52
call draw_text
pop r6
ret

; Show a nonselectable copy placeholder only when the next free slot
; is above the review strip. The cache and actual item count are untouched.
preview_active:
ld r0,[r10],action_state
ldi r1,confirming
cmp r0,r1
jnz action_done
ld r0,[r10],order
cmp r0,r6
jnz action_done
ld r0,[r10],file_op
ldi r1,17
cmp r0,r1
ret
draw_ghost:
call preview_active
jnz action_done
ld r0,[r6],rows
ldi r1,8
cmp r0,r1
jge action_done
st r0,[r10],item_index
call cell_size
ld r0,[r6],details
test r0,r0
jnz ghost_row
call cell_center
ldi r0,20
sub r2,r0
sub r3,r0
ldi r0,copy_ghost
call stamp
ldi r0,34
add r3,r0
ld r2,[r10],item_x
ld r4,[r10],target_leaf
ldi r5,16
ldi r1,3
center_ghost:
ldb r0,[r4]
test r0,r0
jz ghost_name
inc r4
sub r2,r1
jmp center_ghost
jmp ghost_name
ghost_row:
ld r3,[r6],rows
mul r3,r5
ldi r1,44
add r3,r1
ldi r2,8
ldi r0,ice_color
call fill_area
ldi r2,16
inc r3
ghost_name:
push r6
ld r6,[r10],target_leaf
ldi r0,12
ldi r1,glyph_32
call draw_text
pop r6
ret
