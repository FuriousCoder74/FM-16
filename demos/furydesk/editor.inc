; Do not let a held key cross a focus change or repeat a one-shot action.
; KEY releases arrive with bit 15 set.
key_event:
test r0,r0
jge key_down_event
ldi r1,32767
and r0,r1
ld r1,[r10],repeat_key
cmp r0,r1
jnz released_key
ldi r1,0
st r1,[r10],repeat_key
released_key:
ldi r1,27
cmp r0,r1
jnz keys_loop
ldi r1,0
st r1,[r10],escape_down
jmp keys_loop
key_down_event:
ldi r1,480
cmp r0,r1
jge keys_loop
ld r1,[r10],repeat_key
cmp r0,r1
jnz fresh_key
ld r1,[r10],modal
test r1,r1
jnz keys_loop
ld r1,[r10],repeat_focus
ld r2,[r10],order
cmp r1,r2
jnz keys_loop
ldi r1,terminals
cmp r2,r1
jl keys_loop
ldi r1,folders
cmp r2,r1
jge keys_loop
ldi r1,9
cmp r0,r1
jz keys_loop
ldi r1,13
cmp r0,r1
jz keys_loop
ldi r1,315
cmp r0,r1
jz keys_loop
fresh_key:
st r0,[r10],repeat_key
ld r1,[r10],order
st r1,[r10],repeat_focus
call clear_warning_bar
jmp key_press

dispatch_key:
ld r1,[r10],term_job
test r1,r1
jnz keys_loop
ldi r1,317
cmp r0,r1
jz open_prefs
ldi r1,318
cmp r0,r1
jz open_calculator
ldi r1,319
cmp r0,r1
jz open_help
ldi r1,315
cmp r0,r1
jz new_terminal
ld r1,[r10],open_count
test r1,r1
jz browser_key
ld r6,[r10],order
ldi r7,16
ldi r1,terminals
cmp r6,r1
jl browser_key
ldi r1,folders
cmp r6,r1
jge browser_key
ldi r1,9
cmp r0,r1
jz cycle_focus
ldi r1,314
cmp r0,r1
jz page_older
ldi r1,316
cmp r0,r1
jz page_newer
call term_state
ld r1,[r4],paused
test r1,r1
jnz pager_key
ldi r1,338
cmp r0,r1
jz older_history
ldi r1,337
cmp r0,r1
jz newer_history
ldi r1,336
cmp r0,r1
jz move_left
ldi r1,335
cmp r0,r1
jz move_right
ldi r1,8
cmp r0,r1
jz erase_before
ldi r1,13
cmp r0,r1
jz submit_line
ldi r1,32
cmp r0,r1
jl keys_loop
ldi r1,126
cmp r0,r1
jg keys_loop
ld r1,[r6],edit_len
ldi r2,260
cmp r1,r2
jge line_full
; Insert before the caret, shifting the NUL as well.
mov r2,r6
ldi r3,16
add r2,r1
inc r1
st r1,[r6],edit_len
ld r4,[r6],caret
add r4,r6
shift_suffix:
ldb r1,[r2],editor
stb r1,[r2],editor+1
cmp r2,r4
jz insert_char
dec r2
jmp shift_suffix
insert_char:
stb r0,[r2],editor
move_right:
ld r0,[r6],caret
ld r1,[r6],edit_len
cmp r0,r1
jge keys_loop
inc r0
jmp set_caret
line_full:
call term_state
ldi r0,1
st r0,[r4],input_full
ldi r0,limit_input
jmp show_warning
move_left:
ld r0,[r6],caret
test r0,r0
jz keys_loop
dec r0
jmp set_caret
erase_before:
ld r0,[r6],caret
test r0,r0
jz keys_loop
ldi r1,0
st r1,[r4],input_full
dec r0
ld r1,[r6],edit_len
dec r1
st r1,[r6],edit_len
mov r2,r6
ldi r3,16
add r2,r0
erase_suffix:
ldb r1,[r2],editor+1
stb r1,[r2],editor
inc r2
test r1,r1
jnz erase_suffix
set_caret:
st r0,[r6],caret
edited:
ld r0,[r6],scroll
ld r1,[r6],pan
or r0,r1
jnz edit_scene
ld r0,[r10],dirty
test r0,r0
jnz keys_loop
ldi r0,prompt_change
st r0,[r10],dirty
jmp keys_loop
edit_scene:
call bottom_scroll
call invalidate_client
jmp keys_loop

; Keep the unfinished draft and caret when walking back from history.
older_history:
ld r0,[r4],input_full
test r0,r0
jnz line_full
ld r0,[r4],hist_pos
ld r1,[r6],history_count
cmp r0,r1
jge keys_loop
test r0,r0
jnz history_back
ld r0,[r6],caret
st r0,[r4],draft_pos
mov r2,r6
ldi r3,16
ldi r0,editor
add r2,r0
mov r4,r6
ldi r5,16
ldi r0,draft
add r4,r0
call copy_string
call term_state
ldi r0,0
history_back:
inc r0
jmp recall
newer_history:
ld r0,[r4],input_full
test r0,r0
jnz line_full
ld r0,[r4],hist_pos
test r0,r0
jz keys_loop
dec r0
jnz recall
st r0,[r4],hist_pos
mov r2,r6
ldi r3,16
ldi r0,draft
add r2,r0
call load_editor
call term_state
ld r0,[r4],draft_pos
jmp set_caret
recall:
st r0,[r4],hist_pos
ld r1,[r6],history_next
sub r1,r0
jge recall_slot
ldi r0,12
add r1,r0
recall_slot:
call history_slot
mov r2,r4
ldi r3,17
call load_editor
ld r0,[r6],edit_len
jmp set_caret
load_editor:
mov r4,r6
ldi r5,16
ldi r0,editor
add r4,r0
push r4
call copy_string
pop r0
sub r4,r0
st r4,[r6],edit_len
ret
history_slot:
call term_state
ldi r0,262
mul r1,r0
add r4,r1
ldi r0,history
add r4,r0
ret

submit_line:
ld r0,[r4],input_full
test r0,r0
jnz line_full
ld r0,[r6],edit_len
test r0,r0
jz keys_loop
ld r1,[r6],history_next
call history_slot
mov r2,r6
ldi r3,16
ldi r0,editor
add r2,r0
call copy_string
ld r0,[r6],history_next
inc r0
ldi r1,12
mod r0,r1
st r0,[r6],history_next
ld r0,[r6],history_count
cmp r0,r1
jge echo_line
inc r0
st r0,[r6],history_count
echo_line:
call build_prompt
ldi r0,prompt_buf
ldi r1,mint_32
call put_line
; Parse a private uppercase copy. File output is never parsed.
mov r2,r6
ldi r3,16
ldi r0,editor
add r2,r0
ldi r4,line_buf
ldi r5,16
upper_line:
ldb r0,[r2]
ldi r1,97
cmp r0,r1
jl upper_byte
ldi r1,122
cmp r0,r1
jg upper_byte
ldi r1,32
sub r0,r1
upper_byte:
stb r0,[r4]
inc r2
inc r4
test r0,r0
jnz upper_line
call clear_edit
jmp parse_line

terminal_escape:
call term_state
ld r0,[r4],operation
test r0,r0
jnz abort_output
ld r0,[r6],edit_len
ld r1,[r6],scroll
or r0,r1
jz close_window
call clear_edit
jmp repaint_client
abort_output:
call stop_operation
ldi r0,term_stop&65535
jmp command_error
pager_key:
ldi r1,32
cmp r0,r1
jz continue_type
ldi r1,13
cmp r0,r1
jz continue_type
jmp keys_loop

; The footer has page, horizontal pan and live prompt controls.
term_click:
call raise_window
ldi r0,22
sub r9,r0
cmp r3,r9
jl update
ldi r0,58
cmp r2,r0
jl page_older
ldi r0,112
cmp r2,r0
jl page_newer
ldi r0,140
cmp r2,r0
jl pan_left
ldi r0,168
cmp r2,r0
jl pan_right
ldi r0,220
cmp r2,r0
jl live_prompt
call term_state
ld r0,[r4],paused
test r0,r0
jz update
ldi r0,286
cmp r2,r0
jl continue_type
jmp abort_output
page_older:
call term_size
ld r0,[r6],scroll
ld r1,[r10],term_rows
add r0,r1
jmp set_scroll
page_newer:
call term_size
ld r0,[r6],scroll
ld r1,[r10],term_rows
sub r0,r1
jge set_scroll
ldi r0,0
set_scroll:
st r0,[r6],scroll
jmp repaint_client
pan_left:
ld r0,[r6],pan
ldi r1,10
sub r0,r1
jge set_pan
ldi r0,0
jmp set_pan
pan_right:
ld r0,[r6],pan
ldi r1,10
add r0,r1
set_pan:
st r0,[r6],pan
jmp repaint_client
live_prompt:
call bottom_scroll
jmp repaint_client
