; The tool row is shared by icons and list view. Key shortcuts and
; button clicks both arrive here with R6 = the focused folder.
file_shortcut:
ldi r1,32
cmp r0,r1
jz open_tools
jmp tool_letter

open_tools:
ldi r0,tools_open
set_action:
st r0,[r10],action_state
ldi r1,confirming
cmp r0,r1
jnz repaint
; Never accept a queued keystroke or the click that opened the strip.
call sync_input
jmp repaint
sync_input:
ld r0,[r12],KEY-MODEL
test r0,r0
jnz sync_input
ld r0,[r12],BUTTONS-MODEL
ldi r1,1
and r0,r1
st r0,[r10],held
ldi r0,0
st r0,[r10],repeat_key
st r0,[r10],escape_down
ret
cancel_action:
ld r6,[r10],order
ldi r7,16
ld r0,[r10],action_state
ldi r1,confirming
cmp r0,r1
jnz dismiss_action
ldi r0,file_cancelled&65535
ldi r1,amber_32
call tell_terminal
dismiss_action:
ldi r0,0
jmp set_action

action_key:
ld r6,[r10],order
ldi r7,16
ldi r2,27
cmp r0,r2
jz cancel_action
ldi r2,failed_action
cmp r1,r2
jz dismiss_action
ldi r2,naming
cmp r1,r2
jz enter_name
ldi r2,tools_open
cmp r1,r2
jz tool_key
ldi r2,confirming
cmp r1,r2
jnz keys_loop
ldi r1,9
cmp r0,r1
jz switch_action
ldi r1,335
cmp r0,r1
jz switch_action
inc r1
cmp r0,r1
jz switch_action
ldi r1,13
cmp r0,r1
jnz keys_loop
ld r0,[r10],file_focus
test r0,r0
jz cancel_action
jmp accept_request
switch_action:
ld r0,[r10],file_focus
ldi r1,1
xor r0,r1
st r0,[r10],file_focus
jmp repaint
tool_key:
ldi r1,97
cmp r0,r1
jl tool_letter
ldi r1,32
sub r0,r1
tool_letter:
ldi r1,67
cmp r0,r1
jz copy_selection
ldi r1,66
cmp r0,r1
jz paste_selection
ldi r1,77
cmp r0,r1
jz make_folder
ldi r1,69
cmp r0,r1
jz edit_name
ldi r1,88
cmp r0,r1
jz delete_selection
ld r1,[r10],action_state
test r1,r1
jnz keys_loop
jmp global_key

; Consume clicks while a strip is open. Coordinates are window relative.
action_click:
ld r6,[r10],order
ldi r7,16
ld r1,[r6]
sub r2,r1
ld r1,[r6],2
sub r3,r1
ldi r1,failed_action
cmp r0,r1
jz dismiss_action
test r2,r2
jl update
test r3,r3
jl update
ldi r1,20
cmp r3,r1
jge action_buttons
cmp r2,r1
jl cancel_action
jmp update
action_buttons:
ld r1,[r6],6
sub r1,r3
ldi r3,6
cmp r1,r3
jl update
ldi r3,22
cmp r1,r3
jg update
ldi r1,tools_open
cmp r0,r1
jz tool_click
ldi r1,waiting_drop
cmp r0,r1
jz update
ld r1,[r6],4
sub r1,r2
ldi r2,10
cmp r1,r2
jle update
ldi r2,90
cmp r1,r2
jle primary_action
ldi r2,96
cmp r1,r2
jle update
ldi r2,156
cmp r1,r2
jle cancel_action
jmp update
primary_action:
ldi r1,naming
cmp r0,r1
jz review_name
jmp accept_request
tool_click:
ldi r1,10
sub r2,r1
jl update
ldi r1,68
mov r0,r2
mod r0,r1
ldi r3,64
cmp r0,r3
jge update
div r2,r1
test r2,r2
jz copy_selection
dec r2
jz paste_selection
dec r2
jz make_folder
dec r2
jz edit_name
dec r2
jz delete_selection
jmp update

; Read the selected name and the record itself before navigation can
; recycle a cache slot. Return a message pointer or zero.
get_selection:
ld r0,[r6],rows
test r0,r0
ldi r0,file_no_row&65535
jz word_done
call selected_entry
mov r2,r4
ldi r4,source_info
call copy_record
mov r2,r6
ldi r1,pathname
add r2,r1
ldi r4,path_buf
call copy_low
ldi r2,source_info
ldi r1,12
; The upper bound is explicit, even when the following flags are nonzero.
ldb r0,[r4],-1
ldi r5,47
cmp r0,r5
jz selection_name
ldi r5,16
ldi r0,47
stb r0,[r4]
inc r4
selection_name:
ldi r5,16
call copy_count
ldi r0,path_buf+127
cmp r4,r0
ldi r0,file_long&65535
jg word_done
ldi r2,path_buf
ldi r4,path_one
call copy_low
ld r0,[r6],device_ptr
st r0,[r10],from_device
st r0,[r10],to_device
ldi r0,1
st r0,[r10],snapshot_valid
dec r0
st r0,[r10],explicit_yes
ret

copy_selection:
call get_selection
test r0,r0
jnz file_failed
ld r0,[r10],source_info+12
ldi r1,1
test r0,r1
ldi r0,file_dir&65535
jnz file_failed
ldi r2,path_one
ldi r4,clip_path
call copy_low
ldi r2,source_info
ldi r4,clip_info
call copy_record
ld r0,[r10],from_device
st r0,[r10],clip_device
ldi r0,0
st r0,[r10],action_state
ldi r0,limit_clip
jmp show_warning
paste_selection:
ld r0,[r10],clip_device
test r0,r0
jz empty_clip
st r0,[r10],from_device
ldi r2,clip_path
ldi r4,path_one
call copy_low
ldi r2,clip_info
ldi r4,source_info
call copy_record
jmp paste_into
empty_clip:
ldi r0,file_clip_error&65535
jmp file_failed
paste_into:
ldi r0,17
st r0,[r10],file_op
ldi r0,0
st r0,[r10],explicit_yes
inc r0
st r0,[r10],snapshot_valid
ld r0,[r6],device_ptr
st r0,[r10],to_device
mov r2,r6
ldi r0,pathname
add r2,r0
ldi r4,path_buf
call copy_low
jmp copy_into
delete_selection:
call get_selection
test r0,r0
jnz file_failed
ldi r0,18
st r0,[r10],file_op
jmp stage_file
edit_name:
call get_selection
test r0,r0
jnz file_failed
ldi r0,16
jmp ask_name
make_folder:
ld r0,[r6],device_ptr
st r0,[r10],from_device
st r0,[r10],to_device
ldi r0,15
ask_name:
st r0,[r10],file_op
ldi r0,0
st r0,[r10],name_len
st r0,[r10],explicit_yes
st r0,[r10],file_focus
stb r0,[r10],new_name
ldi r0,naming
jmp set_action
enter_name:
ld r4,[r10],name_len
ldi r5,16
ldi r1,13
cmp r0,r1
jz review_name
ldi r1,8
cmp r0,r1
jz remove_char
ldi r1,32
cmp r0,r1
jl keys_loop
ldi r1,126
cmp r0,r1
jg keys_loop
ldi r1,12
cmp r4,r1
jge invalid_name
ldi r1,97
cmp r0,r1
jl add_char
ldi r1,122
cmp r0,r1
jg add_char
ldi r1,32
sub r0,r1
add_char:
stb r0,[r4],new_name
inc r4
jmp changed_name
remove_char:
test r4,r4
jz keys_loop
dec r4
changed_name:
st r4,[r10],name_len
ldi r0,0
stb r0,[r4],new_name
ldi r0,scene_change
st r0,[r10],dirty
jmp keys_loop
review_name:
ldi r2,new_name
call valid_name
jnz invalid_name
ld r0,[r10],file_op
ldi r1,16
cmp r0,r1
jz rename_path
mov r2,r6
ldi r1,pathname
add r2,r1
ldi r4,path_buf
call copy_low
ldi r2,new_name
call append_leaf
ldi r0,path_buf+127
cmp r4,r0
jg path_too_long
ldi r2,path_buf
ldi r4,path_one
call copy_low
jmp stage_file

; File drags use the outline engine. Nothing is written on release.
; Resolve the topmost hit before activating a destination.
start_file_drag:
call selected_entry
ld r0,[r4],12
ldi r1,1
test r0,r1
jnz repaint_client
ldi r0,3
st r0,[r10],capture
jmp repaint_client
file_pointer:
ld r0,[r10],held
test r0,r0
jz file_release
ld r0,[r10],tracking
test r0,r0
jnz move_file
ld r0,[r10],start_x
sub r0,r2
ldi r1,4
cmp r0,r1
jge move_file
neg r0
cmp r0,r1
jge move_file
ld r0,[r10],start_y
sub r0,r3
cmp r0,r1
jge move_file
neg r0
cmp r0,r1
jl update
move_file:
ldi r0,1
st r0,[r10],tracking
ldi r4,80
ldi r5,24
ldi r0,560
cmp r2,r0
jle drag_file_y
mov r2,r0
drag_file_y:
ldi r0,376
cmp r3,r0
jle drag_file_xy
mov r3,r0
drag_file_xy:
mov r0,r2
mov r1,r3
jmp positioned
file_release:
ldi r0,0
st r0,[r10],capture
ld r0,[r10],tracking
test r0,r0
jz update
call cancel_capture
ldi r0,0
st r0,[r10],last_click
ld r6,[r10],order
ldi r7,16
push r2
push r3
call get_selection
pop r3
pop r2
test r0,r0
jnz file_failed
ld r1,[r10],open_count
ldi r4,order
ldi r5,16
drop_window:
test r1,r1
jz drop_shelf
ld r6,[r4]
inc r4
inc r4
dec r1
ld r0,[r6]
cmp r2,r0
jl drop_window
ld r8,[r6],4
add r0,r8
cmp r2,r0
jge drop_window
ld r0,[r6],2
cmp r3,r0
jl drop_window
ld r8,[r6],6
add r0,r8
cmp r3,r0
jge drop_window
ldi r0,folders
cmp r6,r0
jl update
ld r0,[r6],notice
test r0,r0
jnz update
; A directory icon is itself a destination, even in the source view.
; Open it before review, leaving Parent available on cancellation.
ld r0,[r6]
sub r2,r0
ld r0,[r6],2
sub r3,r0
ldi r0,8
sub r2,r0
jl drop_here
ldi r0,44
sub r3,r0
jl drop_here
call cell_size
div r2,r4
div r3,r5
ld r0,[r6],details
test r0,r0
jnz drop_entry
ldi r0,4
cmp r2,r0
jge drop_here
mul r3,r0
add r3,r2
drop_entry:
ld r0,[r6],rows
cmp r3,r0
jge drop_here
mov r4,r3
call entry_address
ld r0,[r4],12
ldi r1,1
test r0,r1
jz drop_here
st r3,[r6],chosen
call raise_window
call selected_entry
ldi r0,waiting_drop
st r0,[r10],action_state
jmp enter_child
drop_here:
ld r0,[r10],order
cmp r0,r6
jz update
call raise_window
jmp paste_into
drop_shelf:
ldi r0,556
cmp r2,r0
jl update
ldi r0,636
cmp r2,r0
jge update
ldi r0,shelf_top-4
sub r3,r0
jl update
ldi r0,shelf_gap
mov r1,r3
mod r1,r0
ldi r2,45
cmp r1,r2
jge update
div r3,r0
ld r1,[r10],icon_count
cmp r3,r1
jge update
mov r0,r3
call icon_address
mov r6,r4
ld r0,[r6],presence
test r0,r0
jz update
ld r0,[r6],probe_error
test r0,r0
jnz update
call volume_view
ld r0,[r10],order
cmp r4,r0
jnz drop_root
ld r0,[r4],path_len
ld r1,[r4],root_len
cmp r0,r1
jz update
drop_root:
ldi r0,waiting_drop
st r0,[r10],action_state
jmp browse_drive
finish_drop:
ld r6,[r10],order
ldi r7,16
ldi r0,folders
cmp r6,r0
jl dismiss_action
ld r0,[r10],warning
test r0,r0
jnz dismiss_action
ld r0,[r6],notice
ld r1,[r6],too_long
or r0,r1
jnz dismiss_action
jmp paste_into
