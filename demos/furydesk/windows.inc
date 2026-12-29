; Stable low-DRAM window pointers, with a separate front-to-back order.
; R6 identifies the window. R2:R3 are screen or local pointer coordinates.
focus_window:
call raise_window
jmp update

; Insert at the front, shifting until the old occurrence or the end.
; Preserve R2:R3 and R6:R7 for title grabs.
raise_window:
ld r1,[r10],open_count
ldi r0,8
cmp r1,r0
jl has_room
; Check membership before shifting a full stack.
ldi r4,order
ldi r5,16
check_member:
ld r0,[r4]
cmp r0,r6
jz member_found
inc r4
inc r4
dec r1
jnz check_member
ldi r0,limit_windows
st r0,[r10],warning
ldi r0,1
st r0,[r10],dirty
ret
member_found:
ldi r1,8
has_room:
test r1,r1
jz insert_front
ld r0,[r10],order
cmp r0,r6
jz already_front
insert_front:
ldi r0,1
st r0,[r10],dirty
ldi r4,order
ldi r5,16
mov r0,r6
shift_down:
test r1,r1
jz add_new
xchg r0,[r4]
cmp r0,r6
jz already_front
inc r4
inc r4
dec r1
jmp shift_down
add_new:
st r0,[r4]
ld r1,[r10],open_count
inc r1
st r1,[r10],open_count
already_front:
ret

; Remove a known open window. The vacated slot is returned in R4:R5.
remove_window:
ldi r4,order
ldi r5,16
ld r1,[r10],open_count
find_window:
ld r0,[r4]
dec r1
cmp r0,r6
jz found_window
inc r4
inc r4
jmp find_window
found_window:
test r1,r1
jz removed
ld r0,[r4],2
st r0,[r4]
inc r4
inc r4
dec r1
jmp found_window
removed:
ret
close_window:
ldi r0,terminals
cmp r6,r0
jl remove_open
ldi r0,folders
cmp r6,r0
jge remove_open
ldi r7,16
call stop_operation
ldi r0,0
st r0,[r6],in_use
remove_open:
call remove_window
ld r0,[r10],open_count
dec r0
st r0,[r10],open_count
jmp repaint

depth_click:
ld r0,[r10],order
cmp r0,r6
jnz focus_window
cycle_focus:
ld r0,[r10],open_count
ldi r1,2
cmp r0,r1
jl update
ld r6,[r10],order
call remove_window
st r6,[r4]
jmp repaint

; The menu owns the next press. Outside clicks dismiss without clicking
; through to the desktop, including the Quit action.
; Append open folders and terminals to the four fixed menu commands.
.equ menu_count,170
.equ menu_list,172
show_menu:
ldi r2,order
ldi r3,16
ldi r4,menu_list
ldi r5,16
ld r1,[r10],open_count
ldi r6,0
collect_views:
test r1,r1
jz menu_ready
ld r0,[r2]
inc r2
inc r2
dec r1
ldi r7,terminals
cmp r0,r7
jl collect_views
st r0,[r4]
inc r4
inc r4
inc r6
jmp collect_views
menu_ready:
st r6,[r10],menu_count
ldi r0,1
st r0,[r10],menu_open
jmp repaint
dismiss_menu:
ldi r0,0
st r0,[r10],menu_open
jmp repaint
menu_click:
ldi r0,0
st r0,[r10],menu_open
inc r0
st r0,[r10],dirty
ldi r0,232
sub r2,r0
jl update
ldi r0,184
cmp r2,r0
jge update
ldi r0,23
sub r3,r0
jl update
ldi r0,20
cmp r3,r0
jl drives
ldi r0,40
cmp r3,r0
jl about
ldi r0,60
cmp r3,r0
jl cycle_focus
ldi r0,80
sub r3,r0
jl reset_layout
ldi r0,20
div r3,r0
ld r0,[r10],menu_count
cmp r3,r0
jge update
add r3,r3
mov r6,r3
ldi r7,16
ld r6,[r6],menu_list
jmp focus_window
reset_layout:
call layout_terms
call layout_views
ldi r0,drive_x
st r0,[r10],drive_win
ldi r0,drive_y
st r0,[r10],drive_win+2
ldi r0,drive_w
st r0,[r10],drive_win+4
ldi r0,drive_h
st r0,[r10],drive_win+6
ldi r0,about_x
st r0,[r10],about_win
ldi r0,about_y
st r0,[r10],about_win+2
ldi r0,about_w
st r0,[r10],about_win+4
ldi r0,about_h
st r0,[r10],about_win+6
ldi r6,drive_win
call raise_window
ldi r6,about_win
call raise_window
jmp repaint

; Test front to back, excluding shadows. Only test shelf icons on a miss.
hit_windows:
ld r1,[r10],open_count
ldi r4,order
ldi r5,16
ldi r7,16
hit_next:
test r1,r1
jz desktop_click
ld r6,[r4]
inc r4
inc r4
dec r1
ld r0,[r6]
cmp r2,r0
jl hit_next
ld r0,[r6],2
cmp r3,r0
jl hit_next
ld r0,[r6]
ld r8,[r6],4
add r0,r8
cmp r2,r0
jge hit_next
ld r0,[r6],2
ld r9,[r6],6
add r0,r9
cmp r3,r0
jge hit_next
st r2,[r10],start_x
st r3,[r10],start_y
ld r0,[r6]
sub r2,r0
ld r0,[r6],2
sub r3,r0
ldi r0,20
cmp r3,r0
jge hit_body
cmp r2,r0
jl close_window
sub r8,r0
cmp r2,r8
jge depth_click
ldi r0,1
jmp begin_capture
hit_body:
ldi r0,22
mov r1,r9
sub r1,r0
cmp r3,r1
jl inside_window
mov r1,r8
sub r1,r0
cmp r2,r1
jge begin_size
inside_window:
ldi r0,folders
cmp r6,r0
jge folder_click
ldi r0,terminals
cmp r6,r0
jge term_click
ldi r0,22
sub r9,r0
cmp r3,r9
jl focus_window
call raise_window
ldi r0,drive_win
cmp r6,r0
jnz about_footer
ldi r0,96
cmp r2,r0
jl next_drive
ldi r0,170
cmp r2,r0
jl browse_drive
ldi r0,258
cmp r2,r0
jl refresh
ldi r0,332
cmp r2,r0
jl close_window
jmp update
about_footer:
ldi r0,113
cmp r2,r0
jl cycle_focus
ldi r0,220
cmp r2,r0
jl close_window
jmp update

begin_size:
ldi r0,2
begin_capture:
st r0,[r10],capture
call raise_window
jmp update

; A drag changes only the preview until release. Absolute deltas preserve
; the grab point when the pointer crosses the screen limits and comes back.
drag_pointer:
ldi r0,3
cmp r4,r0
jz file_pointer
ld r0,[r10],held
ld r6,[r10],order
ldi r7,16
ld r1,[r10],start_x
sub r2,r1
ld r1,[r10],start_y
sub r3,r1
ld r1,[r10],tracking
test r1,r1
jnz place_preview
ldi r1,4
cmp r2,r1
jge place_preview
cmp r3,r1
jge place_preview
neg r1
cmp r2,r1
jle place_preview
cmp r3,r1
jle place_preview
test r0,r0
jnz update
st r0,[r10],capture
jmp update
place_preview:
ldi r0,1
st r0,[r10],tracking
ld r0,[r6]
ld r1,[r6],2
ld r4,[r6],4
ld r5,[r6],6
ld r8,[r10],capture
dec r8
jnz resize_preview
add r0,r2
add r1,r3
ldi r2,0
ldi r3,636
sub r3,r4
call clamp
mov r8,r0
mov r0,r1
ldi r2,21
ldi r3,396
sub r3,r5
call clamp
mov r1,r0
mov r0,r8
jmp positioned
resize_preview:
mov r8,r0
mov r0,r4
add r0,r2
mov r9,r3
ldi r2,360
ldi r3,about_win
cmp r6,r3
jnz min_width
ldi r2,288
min_width:
ldi r3,636
sub r3,r8
call clamp
mov r4,r0
mov r0,r5
add r0,r9
ldi r2,124
ldi r3,folders
cmp r6,r3
jl min_height
ldi r2,202
min_height:
ldi r3,396
sub r3,r1
call clamp
mov r5,r0
mov r0,r8
positioned:
ld r2,[r10],held
test r2,r2
jz commit_drag
; Ignore motion events that leave the clamped outline unchanged.
ld r2,[r10],preview
cmp r2,r0
jnz preview_changed
ld r2,[r10],preview+2
cmp r2,r1
jnz preview_changed
ld r2,[r10],preview+4
cmp r2,r4
jnz preview_changed
ld r2,[r10],preview+6
cmp r2,r5
jz update
preview_changed:
st r0,[r10],preview
st r1,[r10],preview+2
st r4,[r10],preview+4
st r5,[r10],preview+6
; A folder job may have finished on this same pass through input.
; Its repaint already includes the outline.
ld r0,[r10],dirty
test r0,r0
jnz update
ldi r0,outline_change
st r0,[r10],dirty
jmp update
commit_drag:
st r0,[r6]
st r1,[r6],2
st r4,[r6],4
st r5,[r6],6
cancel_drag:
call cancel_capture
jmp update
cancel_capture:
ldi r0,0
st r0,[r10],capture
st r0,[r10],tracking
st r0,[r10],preview+4
inc r0
st r0,[r10],dirty
ret

; R0 = clamp(R0, R2, R3) in signed pixel coordinates.
clamp:
cmp r0,r2
jge upper_bound
mov r0,r2
upper_bound:
cmp r0,r3
jle clamped
mov r0,r3
clamped:
ret
