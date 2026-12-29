
; Save the generation seen by the UI, never one obtained by remounting
; a path during a later stat. Both bindings are immutable until completion.
stage_file:
ld r0,[r10],guarded
test r0,r0
ldi r0,file_legacy&65535
jz file_failed
stage_paths:
ld r0,[r10],job
test r0,r0
ldi r0,file_busy&65535
jnz file_failed
ld r2,[r10],from_device
ldi r4,file_binding
call bind_device
ld r2,[r10],to_device
ldi r4,file_binding+6
call bind_device
ldi r2,path_one
call last_part
st r4,[r10],file_leaf
ld r0,[r10],file_op
ldi r1,16
cmp r0,r1
jz two_names
inc r1
cmp r0,r1
jz two_names
ldi r2,path_one
jmp split_target
two_names:
ldi r2,path_two
split_target:
push r2
call last_part
st r4,[r10],target_leaf
mov r1,r4
pop r2
sub r1,r2
ldb r0,[r4],-2
ldi r4,58
cmp r0,r4
jz parent_root
dec r1
parent_root:
ldi r4,file_parent
call copy_count
ldi r0,0
st r0,[r10],owner
st r0,[r10],file_focus
ldi r0,checking
jmp set_action
bind_device:
ldi r3,16
ldi r5,16
mov r0,r2
ldi r1,volumes
sub r0,r1
ldi r1,6
shr r0,r1
st r0,[r4]
ld r0,[r2],gen_lo
st r0,[r4],2
ld r0,[r2],gen_hi
st r0,[r4],4
ret

; Stat does not distinguish missing entries from I/O failures. The
; mutation itself always requires an unused name, even after this check.
file_stat:
ldi r4,request+16
call copy_low
ldi r0,1
st r0,[r10],request
dec r0
st r0,[r10],request+2
ldi r2,request
ldi r3,16
ldi r0,13
int 3
test r0,r0
ret
validate_request:
ld r0,[r10],file_op
ldi r1,launch_op
cmp r0,r1
jz validate_source
ld r4,[r10],to_device
ldi r5,16
ld r0,[r4],presence
ldi r1,3
cmp r0,r1
jnz protected_item
ld r0,[r4],probe_error
test r0,r0
jnz bad_parent
ld r0,[r10],file_op
ldi r1,15
cmp r0,r1
jz check_target_name
validate_source:
ldi r2,path_one
call file_stat
jnz missing_source
; Compare name, flags, first cluster, size and timestamp with the
; original directory entry (or the first stat for a typed command).
ld r0,[r10],snapshot_valid
test r0,r0
jz keep_source
ldi r2,request+272
ldi r4,source_info
ldi r1,12
compare_record:
ld r0,[r2]
ld r5,[r4]
cmp r0,r5
jnz source_changed
ldi r5,16
inc r2
inc r2
inc r4
inc r4
dec r1
jnz compare_record
jmp source_flags
keep_source:
ldi r2,request+272
ldi r4,source_info
call copy_record
ldi r0,1
st r0,[r10],snapshot_valid
source_flags:
ld r0,[r10],source_info+12
ldi r1,1
test r0,r1
jz regular_source
ld r1,[r10],file_op
ldi r2,16
cmp r1,r2
jnz directory_source
; Avoid breaking another window's current working directory.
call directory_in_use
jnz protected_item
regular_source:
ld r0,[r10],file_op
ldi r1,launch_op
cmp r0,r1
jz validate_launch
ldi r1,17
cmp r0,r1
jz check_target_name
ld r0,[r10],source_info+12
ldi r1,2
test r0,r1
jnz protected_item
ld r2,[r10],file_leaf
ldb r0,[r2],-2
ldi r1,58
cmp r0,r1
jnz check_target_name
ldi r4,boot_name&65535
call same_text
jz protected_item
check_target_name:
; Validate the parent itself, including read-only folders. Root is
; represented by the volume descriptor and has no stat entry.
ldi r2,file_parent
call last_part
cmp r2,r4
jz check_unused
ldi r2,file_parent
call file_stat
jnz bad_parent
ld r0,[r10],request+284
ldi r1,1
test r0,r1
jz bad_parent
inc r1
test r0,r1
jnz protected_item
check_unused:
ld r0,[r10],file_op
ldi r1,18
cmp r0,r1
jz valid_request
ldi r1,15
cmp r0,r1
ldi r2,path_one
jz test_exists
ldi r2,path_two
test_exists:
call file_stat
jz already_exists
valid_request:
ldi r0,0
ret
already_exists:
ldi r0,file_exists&65535
ret
protected_item:
ldi r0,file_protect&65535
ret
bad_parent:
ldi r0,file_bad_parent&65535
ret
directory_source:
ldi r0,file_dir&65535
ret
missing_source:
ldi r0,file_missing&65535
ret
source_changed:
ldi r0,file_stale&65535
ret

; Check whole components so /ART does not match /ARTWORK.
directory_in_use:
ldi r8,order
ld r9,[r10],open_count
check_window_path:
test r9,r9
jz word_done
mov r4,r8
ldi r5,16
ld r4,[r4]
ldi r0,terminals
cmp r4,r0
jl next_window_path
ldi r0,pathname
add r4,r0
ldi r2,path_one
ldi r3,16
prefix_byte:
ldb r0,[r2]
ldb r1,[r4]
test r0,r0
jz prefix_end
cmp r0,r1
jnz next_window_path
inc r2
inc r4
jmp prefix_byte
prefix_end:
test r1,r1
jz name_invalid
ldi r0,47
cmp r0,r1
jz name_invalid
next_window_path:
inc r8
inc r8
dec r9
jmp check_window_path

copy_record:
ldi r3,16
ldi r5,16
ldi r1,16
copy_word:
ld r0,[r2]
st r0,[r4]
inc r2
inc r2
inc r4
inc r4
dec r1
jnz copy_word
ret

check_request:
call validate_request
test r0,r0
jnz file_failed
ld r0,[r10],explicit_yes
test r0,r0
jnz accept_request
ldi r0,confirming
jmp set_action
accept_request:
ldi r0,writing
jmp set_action
commit_request:
call validate_request
test r0,r0
jnz file_failed
call watch_media
ld r0,[r10],rescan
test r0,r0
jnz stale_action
ld r0,[r10],file_op
ldi r1,launch_op
cmp r0,r1
jz commit_launch
ldi r2,path_one
ldi r4,request+16
call copy_low
ld r0,[r10],file_op
ldi r1,16
cmp r0,r1
ldi r2,new_name
jz second_name
ldi r2,path_two
second_name:
ldi r4,request+144
call copy_low
ldi r0,2
st r0,[r10],request
ldi r2,file_binding
ldi r4,request+4
ldi r1,6
call copy_word
ld r0,[r10],file_op
ldi r1,18
cmp r0,r1
ldi r1,0
jnz issue_file
inc r1
issue_file:
st r1,[r10],request+2
ldi r2,request
ldi r3,16
int 3
push r0
call watch_media
pop r1
ld r0,[r10],rescan
test r0,r0
jnz stale_action
ld r6,[r10],order
ldi r7,16
ldi r0,0
st r0,[r10],action_state
st r0,[r10],last_click
st r0,[r10],search_view
test r1,r1
jnz write_failed
; Creating a folder or pasting a copy leaves the clipboard usable.
ld r0,[r10],file_op
ldi r1,16
cmp r0,r1
jz clear_file_clip
ldi r1,18
cmp r0,r1
jnz written_ok
clear_file_clip:
ldi r0,0
st r0,[r10],clip_device
written_ok:
ldi r0,file_done&65535
ldi r1,mint_32
call tell_terminal
ld r0,[r10],file_op
ldi r1,18
cmp r0,r1
jz refresh_target
ld r2,[r10],target_leaf
ldi r4,find_name
call copy_low
ld r6,[r10],to_device
call volume_view
st r4,[r10],search_view
jmp refresh_target
write_failed:
ldi r0,file_problem&65535
call show_file_error
refresh_target:
; Discard buffered input after a blocking write. Never replay a
; confirmation or turn a release into a new click.
call sync_input
ld r6,[r10],to_device
ldi r7,16
call volume_view
mov r6,r4
ld r0,[r6],notice
test r0,r0
jnz no_target
mov r2,r6
ldi r0,pathname
add r2,r0
ldi r4,file_parent
call same_text
jnz no_target
ldi r0,scene_change
st r0,[r10],dirty
ld r0,[r10],search_view
test r0,r0
jz keep_page
ldi r0,1
st r0,[r6],page_num
jmp restart_list
keep_page:
ld r0,[r6],chosen
st r0,[r6],restore_row
jmp restart_list
no_target:
ldi r0,0
st r0,[r10],search_view
jmp repaint
stale_action:
ldi r0,file_stale&65535
file_failed:
call show_file_error
jmp repaint
show_file_error:
ld r6,[r10],order
ldi r7,16
ldi r1,terminals
cmp r6,r1
jl dismiss_stale
ldi r1,folders
cmp r6,r1
jge folder_error
ldi r1,0
st r1,[r10],action_state
ldi r1,amber_32
jmp put_line
dismiss_stale:
ldi r0,0
st r0,[r10],action_state
ret
folder_error:
st r0,[r10],file_error
ldi r0,failed_action
st r0,[r10],action_state
ret
tell_terminal:
ldi r2,folders
cmp r6,r2
jl put_line
ret

; Discard a clipboard reference only if its own medium changed. Any
; hardware change during a drag or confirmation cancels the gesture.
cancel_changed_files:
ld r4,[r10],clip_device
ldi r5,16
test r4,r4
jz cancel_drag_file
ld r0,[r4],medium_changed
test r0,r0
jz cancel_drag_file
ldi r0,0
st r0,[r10],clip_device
cancel_drag_file:
ld r0,[r10],capture
ldi r1,3
cmp r0,r1
jnz check_pending
call cancel_capture
check_pending:
ld r0,[r10],action_state
test r0,r0
jz word_done
ldi r1,failed_action
cmp r0,r1
jz word_done
ldi r0,file_stale&65535
jmp show_file_error
