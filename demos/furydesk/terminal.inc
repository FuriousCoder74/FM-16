; Four terminal records in low DRAM. R6:R7 always addresses the current
; record. The directory and volume fields are shared with folder views.
.equ terminals,0x1200
.equ term_stride,896
.equ end_terms,0x2000
.equ arena,10             ; bank 17, 16 KiB per terminal
.equ in_use,12
.equ next_line,14
.equ line_count,16
.equ scroll,18
.equ pan,20
.equ edit_len,26
.equ caret,28
.equ editor,160           ; 260 bytes + NUL
.equ draft,editor+261
.equ target_path,draft+261      ; canonical path for a pending operation
.equ partial,target_path+128  ; 80-byte unfinished TYPE row + NUL
.equ history_next,892
.equ history_count,894
; Per-terminal auxiliary words in bank 17, after cells, styles and history.
.equ styles,10240
.equ history,10496        ; 12 slots of 262 bytes
.equ hist_pos,13640
.equ draft_pos,13642
.equ operation,13644      ; 1 CD, 2 DIR, 3 TYPE, 0 idle
.equ target_drive,13646
.equ total_files,13648
.equ file_low,13650
.equ file_high,13652
.equ paused,13654
.equ partial_len,13656
.equ last_cr,13658
.equ binary_seen,13660
.equ input_full,13662
.equ term_job,188
.equ warning,190
.equ repeat_key,192
.equ repeat_focus,194
.equ prompt_buf,0x3800
.equ path_buf,0x3a00
.equ line_buf,0x3c00
.equ read_buf,0x3e00
.equ term_cols,196
.equ term_rows,198
.equ row_index,200
.equ row_style,202
.equ arg_ptr,204
.equ lines_left,206
.equ chunk_len,208
.equ chunk_end,210

init_terms:
ldi r4,terminals
ldi r5,16
ldi r0,0
init_term:
st r0,[r4],in_use
ldi r1,term_stride
add r4,r1
ldi r1,end_terms
cmp r4,r1
jl init_term
layout_terms:
ldi r4,terminals
ldi r5,16
ldi r0,0
ldi r2,24
ldi r3,32
term_layout:
st r2,[r4]
st r3,[r4],2
ldi r1,426
st r1,[r4],4
ldi r1,176
st r1,[r4],6
st r0,[r4],arena
ldi r1,0x4000
add r0,r1
ldi r1,179
add r3,r1
ldi r1,300
cmp r3,r1
jl stagger
ldi r3,40
ldi r1,110
sub r2,r1
stagger:
ldi r1,74
add r2,r1
ldi r1,term_stride
add r4,r1
ldi r1,end_terms
cmp r4,r1
jl term_layout
ret

; Display the same bounded warning for all launch paths. Dismiss it
; on the next press. Existing windows can still be raised at capacity.
window_limit:
ldi r0,limit_windows
jmp show_warning
term_limit:
ldi r0,limit_terms
show_warning:
st r0,[r10],warning
jmp repaint

new_terminal:
ld r0,[r10],open_count
ldi r1,8
cmp r0,r1
jge window_limit
ldi r6,terminals
ldi r7,16
free_term:
ld r0,[r6],in_use
test r0,r0
jz open_term
ldi r0,term_stride
add r6,r0
ldi r0,end_terms
cmp r6,r0
jl free_term
jmp term_limit
open_term:
ldi r0,1
st r0,[r6],in_use
dec r0
st r0,[r6],next_line
st r0,[r6],line_count
st r0,[r6],history_next
st r0,[r6],history_count
call clear_edit
call term_state
st r0,[r4],operation
st r0,[r4],paused
ldi r0,term_banner&65535
ldi r1,amber_32
call put_line
ld r0,[r10],open_count
test r0,r0
jz from_drive
ld r4,[r10],order
ldi r5,16
ldi r0,terminals
cmp r4,r0
jl from_drive
ldi r0,folders
cmp r4,r0
jl inherit_dir
ld r0,[r4],notice
test r0,r0
jnz from_drive
inherit_dir:
ld r0,[r4],device_ptr
st r0,[r6],device_ptr
ld r0,[r4],root_len
st r0,[r6],root_len
ld r0,[r4],path_len
st r0,[r6],path_len
mov r2,r4
ldi r3,16
push r4
ldi r0,pathname
add r2,r0
mov r4,r6
add r4,r0
call copy_string
pop r4
ldi r0,folders
cmp r4,r0
jl term_focus
ld r0,[r4],rows
test r0,r0
jz term_focus
push r6
mov r6,r4
call selected_entry
pop r6
ld r0,[r4],12
ldi r1,1
test r0,r1
jz term_focus
; Copy a full-width selected basename before resolving it as a CD.
mov r2,r4
ldi r3,16
ldi r4,line_buf
ldi r5,16
ldi r1,12
call copy_count
call raise_window
ldi r2,line_buf
ldi r0,1
jmp resolve_command
from_drive:
ld r0,[r10],active
st r0,[r6],device_ptr
call term_root
term_focus:
jmp focus_window

; Rebind only to the physical root on a media change. Never keep a
; partial command or a paused TYPE pointing into the old filesystem.
term_root:
push r6
ld r6,[r6],device_ptr
call device_offset
pop r6
mov r2,r0
ldi r3,16
ldi r1,7
test r2,r2
jnz term_root_length
dec r1
term_root_length:
st r1,[r6],root_len
st r1,[r6],path_len
ldi r0,roots
add r2,r0
mov r4,r6
ldi r5,16
ldi r0,pathname
add r4,r0
jmp copy_string

term_media:
ldi r6,terminals
ldi r7,16
media_loop:
ld r0,[r6],in_use
test r0,r0
jz media_next
ld r4,[r6],device_ptr
ldi r5,16
ld r0,[r4],medium_changed
test r0,r0
jz check_target
call term_root
jmp media_abort
check_target:
call term_state
ld r0,[r4],operation
test r0,r0
jz media_next
ld r4,[r4],target_drive
ldi r5,16
ld r0,[r4],medium_changed
test r0,r0
jz media_next
media_abort:
call stop_operation
call clear_edit
ldi r0,term_changed&65535
ldi r1,amber_32
call put_line
media_next:
ldi r0,term_stride
add r6,r0
ldi r0,end_terms
cmp r6,r0
jl media_loop
ldi r4,volumes
ldi r5,16
clear_media_flags:
ldi r0,0
st r0,[r4],medium_changed
ldi r0,64
add r4,r0
ldi r0,end_volumes
cmp r4,r0
jl clear_media_flags
ret

term_state:
ld r4,[r6],arena
ldi r5,17
ret
stop_operation:
call term_state
ldi r0,0
st r0,[r4],paused
st r0,[r4],operation
ld r1,[r10],term_job
cmp r1,r6
jnz stopped
st r0,[r10],term_job
stopped:
ret

; Low or high bank NUL copy, R2 source, R4 destination. Return the
; destination terminator in R4. copy_count also stops after R1 bytes.
copy_string:
ldi r1,65535
copy_count:
test r1,r1
jz copied
ldb r0,[r2]
test r0,r0
jz copied
stb r0,[r4]
inc r4
inc r2
dec r1
jmp copy_count
copied:
ldi r0,0
stb r0,[r4]
ret

; Append low DRAM string R0 to the circular transcript in color R1.
; A full 80-byte row is delimited by its width. Clear the unused tail
; so panning past a shorter row never exposes an older line.
put_line:
push r2
push r3
push r4
push r5
mov r2,r0
ldi r3,16
st r1,[r10],row_style
append_row:
call term_state
ld r0,[r6],next_line
ldi r1,127
and r0,r1
add r0,r0
add r4,r0
ld r1,[r10],row_style
st r1,[r4],styles
call term_state
ld r0,[r6],next_line
ldi r1,127
and r0,r1
ldi r1,80
mul r0,r1
add r4,r0
row_copy:
ldb r0,[r2]
stb r0,[r4]
test r0,r0
jz row_pad
inc r2
row_pad:
inc r4
dec r1
jnz row_copy
ld r0,[r6],next_line
inc r0
st r0,[r6],next_line
ldi r1,127
ld r0,[r6],line_count
cmp r0,r1
jg row_counted
inc r0
st r0,[r6],line_count
row_counted:
ldb r0,[r2]
test r0,r0
jnz append_row
pop r5
pop r4
pop r3
pop r2
ret

; Low DRAM prompt + editable text, up to 127 + 2 + 260 bytes.
build_prompt:
mov r2,r6
ldi r3,16
ldi r0,pathname
add r2,r0
ldi r4,prompt_buf
ldi r5,16
call copy_string
ldi r0,62
stb r0,[r4]
inc r4
ldi r0,32
stb r0,[r4]
inc r4
mov r2,r6
ldi r0,editor
add r2,r0
jmp copy_string

clear_edit:
ldi r0,0
st r0,[r6],edit_len
st r0,[r6],caret
stb r0,[r6],editor
call term_state
st r0,[r4],hist_pos
st r0,[r4],input_full
bottom_scroll:
ldi r0,0
st r0,[r6],scroll
st r0,[r6],pan
ret
