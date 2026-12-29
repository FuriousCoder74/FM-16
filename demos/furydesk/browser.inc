; Click identity is a descriptor or a cached entry address. Time both
; presses against Clover's free-running sample clock (18 frames at 60 Hz).
; Return Z for a double click, including across a low-word rollover.
click_item:
ld r0,[r12],SAMPLES_H-MODEL
ld r1,[r12],SAMPLES-MODEL
ld r2,[r12],SAMPLES_H-MODEL
cmp r0,r2
jnz click_item
ld r2,[r10],prior_click
cmp r2,r4
jnz single_item
ld r2,[r10],click_high
sub r2,r0
mov r3,r1
ld r5,[r10],click_low
sub r3,r5
jc click_delta
inc r2
click_delta:
test r2,r2
jnz single_item
ldi r2,6616
cmp r3,r2
jc single_item
ldi r2,0
test r2,r2
ret
single_item:
st r4,[r10],last_click
st r0,[r10],click_high
st r1,[r10],click_low
test r4,r4
ret

; Dispatch raw keys before case folding. Only the front folder can act
; on a row. Return elsewhere opens the selected drive.
browser_key:
ld r1,[r10],open_count
test r1,r1
jz outside_folder
ld r6,[r10],order
ldi r7,16
ldi r1,folders
cmp r6,r1
jge folder_key
outside_folder:
ldi r1,13
cmp r0,r1
jz browse_drive
jmp global_key
folder_key:
ldi r1,97
cmp r0,r1
jl folder_shortcuts
ldi r1,122
cmp r0,r1
jg folder_shortcuts
ldi r1,32
sub r0,r1
folder_shortcuts:
ldi r1,82
cmp r0,r1
jz refresh_view
ld r1,[r6],notice
test r1,r1
jnz global_key
ldi r1,13
cmp r0,r1
jz open_item
ldi r1,8
cmp r0,r1
jz parent_path
ldi r1,78
cmp r0,r1
jz next_page
ldi r1,80
cmp r0,r1
jz previous_page
ldi r1,86
cmp r0,r1
jz toggle_view
ldi r1,335
sub r0,r1
ldi r1,4
cmp r0,r1
jc restore_key
; Right/left move one. Down/up move one icon row or one detail line.
ldi r1,1
ldi r2,2
test r0,r2
jz arrow_direction
ld r2,[r6],details
test r2,r2
jnz arrow_direction
ldi r1,4
arrow_direction:
ldi r2,1
test r0,r2
jz arrow_move
neg r1
arrow_move:
ld r0,[r6],chosen
add r0,r1
jl previous_page
ld r1,[r6],rows
cmp r0,r1
jge next_page
st r0,[r6],chosen
jmp clear_warning
restore_key:
ldi r1,335
add r0,r1
jmp file_shortcut

refresh_view:
ld r0,[r6],notice
ldi r1,msg_changed
cmp r0,r1
jz update
ldi r0,1
st r0,[r10],rescan
ld r0,[r6],chosen
st r0,[r6],restore_row
jmp restart_list

; Window-relative coordinates, before subtracting the footer and grip.
folder_click:
call raise_window
ld r0,[r6],notice
test r0,r0
jz folder_controls
ldi r1,msg_retry
cmp r0,r1
jz refresh_view
jmp update
folder_controls:
ldi r0,42
cmp r3,r0
jge test_footer
ldi r0,62
cmp r2,r0
jl parent_path
ldi r0,54
sub r8,r0
cmp r2,r8
jge toggle_view
ldi r0,94
sub r8,r0
cmp r2,r8
jge new_terminal
jmp update
test_footer:
ldi r0,22
sub r9,r0
cmp r3,r9
jl test_grid
ldi r0,54
cmp r2,r0
jl previous_page
ldi r0,98
cmp r2,r0
jl update
ldi r0,145
cmp r2,r0
jl next_page
ldi r0,86
sub r8,r0
cmp r2,r8
jl update
ldi r0,64
add r8,r0
cmp r2,r8
jl open_tools
jmp update
test_grid:
call cell_size
ldi r0,8
sub r2,r0
jl update
ldi r0,44
sub r3,r0
jl update
div r2,r4
div r3,r5
ld r0,[r6],details
test r0,r0
jnz hit_row
ldi r0,4
cmp r2,r0
jge update
mul r3,r0
add r3,r2
hit_row:
ld r0,[r6],rows
cmp r3,r0
jge update
st r3,[r6],chosen
ldi r0,0
st r0,[r6],too_long
call selected_entry
call click_item
jnz start_file_drag
open_item:
ld r0,[r6],rows
test r0,r0
jz update
call selected_entry
ld r0,[r4],12
ldi r1,1
test r0,r1
jnz enter_child
jmp launch_selection
toggle_view:
ld r0,[r6],details
ldi r1,1
xor r0,r1
st r0,[r6],details
clear_warning:
ldi r0,0
st r0,[r6],too_long
jmp repaint_client

; Shared layout for hit testing and drawing.
cell_size:
ld r4,[r6],4
ldi r0,16
sub r4,r0
ld r5,[r6],6
ldi r0,86
sub r5,r0
ld r0,[r6],details
test r0,r0
jnz list_size
ldi r0,2
shr r4,r0
ldi r0,1
shr r5,r0
ret
list_size:
ldi r0,3
shr r5,r0
ret
selected_entry:
ld r4,[r6],chosen
entry_address:
ldi r5,5
shl r4,r5
add r4,r6
ldi r5,entries
add r4,r5
ldi r5,16
ret
