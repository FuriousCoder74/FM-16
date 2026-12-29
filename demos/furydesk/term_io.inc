; The single foreground job owns the ROM directory cursor or one
; open/seek/read/close cycle. Never return to the event loop with a handle.
shell_step:
ld r6,[r10],term_job
ldi r7,16
call term_state
ld r0,[r4],operation
ldi r1,3
cmp r0,r1
jz type_step
ldi r2,request
ldi r3,16
ldi r0,14
int 3
test r0,r0
jnz shell_failed
call check_medium
jnz shell_done_step
call term_state
ld r0,[r4],operation
dec r0
jnz list_batch
; CD commits only after the target was successfully listed.
ld r0,[r4],target_drive
st r0,[r6],device_ptr
call term_root
mov r2,r6
ldi r3,16
ldi r0,target_path
add r2,r0
mov r4,r6
ldi r5,16
ldi r0,pathname
add r4,r0
call copy_string
sub r4,r6
ldi r0,pathname
sub r4,r0
st r4,[r6],path_len
jmp shell_finished

list_batch:
ld r9,[r10],request+8
ldi r8,request+272
dir_record:
test r9,r9
jz batch_end
mov r2,r8
ldi r3,16
call visible_entry
jz skip_record
call term_state
ld r0,[r4],total_files
inc r0
st r0,[r4],total_files
ldi r4,line_buf
ldi r5,16
ldi r1,12
call copy_count
ldi r1,line_buf+27
call pad_field
ldi r0,0
stb r0,[r4]
mov r2,r8
ld r0,[r2],12
ldi r1,1
test r0,r1
jz dir_size
ldi r2,term_folder&65535
ldi r4,line_buf+22
call copy_string
ldi r1,mint_32
jmp dir_emit
dir_size:
ld r0,[r2],16
ld r1,[r2],18
ldi r2,line_buf+27
call number_string
ldi r1,white_32
dir_emit:
ldi r0,line_buf
call put_line
skip_record:
ldi r0,32
add r8,r0
dec r9
jmp dir_record
batch_end:
ld r0,[r10],request+10
test r0,r0
jz shell_progress
call term_state
ld r0,[r4],total_files
dec r0
ldi r2,term_count&65535
jnz dir_plural
ldi r2,term_single&65535
dir_plural:
ldi r3,16
ldi r4,line_buf+10
ldi r5,16
call copy_string
call term_state
ld r0,[r4],total_files
ldi r1,0
ldi r2,line_buf+10
call number_string
mov r0,r2
ldi r1,amber_32
call put_line
jmp shell_finished

; Right-aligned unsigned decimal, ending just before R2.
number_string:
st r0,[r10],decimal
st r1,[r10],decimal+2
push r6
push r7
number_char:
call decimal_digit
ldi r4,48
add r0,r4
dec r2
stb r0,[r2]
test r1,r1
jnz number_char
pop r7
pop r6
ret

; Check generations after blocking calls, before accepting any bytes.
; update processes the changed volumes before the next composition.
check_medium:
push r6
call watch_media
pop r6
ldi r7,16
call term_state
ld r4,[r4],target_drive
ldi r5,16
ld r0,[r4],medium_changed
test r0,r0
ret

shell_failed:
ldi r0,term_read_error&65535
ldi r1,amber_32
call put_line
shell_finished:
call stop_operation
shell_progress:
call invalidate_client
shell_done_step:
ret

continue_type:
call bottom_scroll
call term_size
ld r0,[r10],term_rows
st r0,[r10],lines_left
call term_state
ldi r0,0
st r0,[r4],paused
jmp queue_term

type_step:
mov r2,r6
ldi r3,16
ldi r0,target_path
add r2,r0
ldi r0,9
int 3
test r0,r0
jnz shell_failed
; Limit the request to min(remaining,512), preserving both offset words.
ld r8,[r4],file_low
ld r9,[r4],file_high
sub r1,r8
jc type_high
dec r2
type_high:
sub r2,r9
jnz full_chunk
ldi r0,512
cmp r0,r1
jnc full_chunk
st r1,[r10],chunk_len
ldi r0,1
st r0,[r10],chunk_end
jmp type_seek
full_chunk:
ldi r0,512
st r0,[r10],chunk_len
ldi r0,0
st r0,[r10],chunk_end
type_seek:
mov r2,r8
mov r3,r9
ldi r0,3
int 3
test r0,r0
jnz close_failed
ldi r2,read_buf
ldi r3,16
ld r4,[r10],chunk_len
ldi r0,1
int 3
test r0,r0
jnz close_failed
ldi r0,4
int 3
test r0,r0
jnz shell_failed
call check_medium
jnz shell_done_step
call term_state
ldi r8,read_buf
ld r9,[r10],chunk_len
type_byte:
test r9,r9
jz chunk_done
mov r2,r8
ldi r3,16
ldb r0,[r2]
ld r1,[r4],last_cr
ldi r2,0
st r2,[r4],last_cr
ldi r2,10
cmp r0,r2
jnz not_lf
test r1,r1
jnz byte_done
jmp finish_line
not_lf:
ldi r2,13
cmp r0,r2
jnz check_column
ldi r1,1
st r1,[r4],last_cr
finish_line:
call flush_partial
jmp byte_done
check_column:
ld r1,[r4],partial_len
ldi r2,80
cmp r1,r2
jl sanitize
call flush_partial
ld r1,[r10],lines_left
test r1,r1
jz pause_type
jmp type_byte
sanitize:
ldi r2,9
cmp r0,r2
jnz printable_byte
ldi r0,32
printable_byte:
ldi r2,32
cmp r0,r2
jl replace_byte
ldi r2,126
cmp r0,r2
jle append_byte
replace_byte:
ldi r0,1
st r0,[r4],binary_seen
ldi r0,46
append_byte:
mov r2,r6
ldi r3,16
add r2,r1
stb r0,[r2],partial
inc r1
st r1,[r4],partial_len
byte_done:
inc r8
ld r0,[r4],file_low
inc r0
st r0,[r4],file_low
jnz next_byte
ld r0,[r4],file_high
inc r0
st r0,[r4],file_high
next_byte:
dec r9
jz chunk_done
ld r0,[r10],lines_left
test r0,r0
jnz type_byte
jmp pause_type
chunk_done:
ld r0,[r10],chunk_end
test r0,r0
jz chunk_more
ld r1,[r4],partial_len
test r1,r1
jz shell_finished
call flush_partial
jmp shell_finished
chunk_more:
ld r0,[r10],lines_left
test r0,r0
jnz shell_done_step
pause_type:
ldi r0,1
st r0,[r4],paused
dec r0
st r0,[r10],term_job
jmp shell_progress
close_failed:
ldi r0,4
int 3
jmp shell_failed

flush_partial:
ld r1,[r4],partial_len
mov r2,r6
ldi r3,16
add r2,r1
ldi r0,0
stb r0,[r2],partial
st r0,[r4],partial_len
mov r0,r6
ldi r1,partial
add r0,r1
ldi r1,white_32
call put_line
ld r0,[r10],lines_left
dec r0
st r0,[r10],lines_left
ret
