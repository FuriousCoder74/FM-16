; Shell literals live below the palette. Commands are recognized only
; as complete words. The first three indices are the disk job codes.
.section DRAM
.org 0x100620
verbs:
.string "CD\0DIR\0TYPE\0HELP\0CLS\0PWD\0VOLUMES\0EXIT\0RUN\0MD\0REN\0COPY\0DEL\0\0"
term_banner:
.string "FuryDesk 0.8   /   FuryOS 2.1     HELP for commands\0"
term_help:
.string "HELP  CLS  PWD  CD path  DIR [path]  VOLUMES  TYPE file  RUN file.EXE  EXIT\0"
term_paths:
.string "CD ..   CD /   CD LINK2:/ART   TYPE NOTES.TXT\0"
term_keys:
.string "Up/Down history   Tab switch   F2 new   Esc cancel\0"
term_unknown:
.string "Unknown command. Try HELP.\0"
term_run:
.string "Use RUN path.EXE to review a program launch.\0"
term_usage:
.string "Check arguments. Use HELP for syntax.\0"
term_bad_path:
.string "Invalid path. Use DISK:/ or LINK1:/ through LINK4:/.\0"
term_read_error:
.string "Cannot read that path. Check the disk and name.\0"
term_changed:
.string "Media changed. Check VOLUMES before continuing.\0"
term_stop:
.string "Stopped.\0"
term_wait:
.string "Folder still loading. Retry when ready.\0"
term_busy:
.string "Reading...   Esc to stop\0"
term_more:
.string "More   Space to continue   Esc to stop\0"
term_binary:
.string "Non-text bytes   Space to continue   Esc to stop\0"
term_folder:
.string "<DIR>\0"
term_single:
.string " entry\0"
term_count:
.string " entries\0"
term_absent:
.string "(empty)\0"
term_invalid:
.string "(unreadable)\0"
term_ro:
.string "read only\0"
term_rw:
.string "writable\0"
.org 0x100a00
.section PRAM

parse_line:
ldi r2,line_buf
ldi r3,16
call skip_space
ldb r0,[r2]
test r0,r0
jz repaint_client
mov r8,r2
ldi r4,verbs&65535
ldi r5,16
ldi r9,1
match_verb:
ldb r0,[r4]
inc r4
ldb r1,[r2]
test r0,r0
jz verb_end
cmp r0,r1
jnz skip_verb
inc r2
jmp match_verb
skip_verb:
ldb r0,[r4]
inc r4
test r0,r0
jnz skip_verb
next_verb:
ldb r0,[r4]
test r0,r0
ldi r0,term_unknown&65535
jz command_error
mov r2,r8
inc r9
jmp match_verb
verb_end:
test r1,r1
jz verb_args
ldi r0,32
cmp r1,r0
jnz next_verb
verb_args:
call skip_space
ldi r0,9
cmp r9,r0
jz launch_command
jg file_command
ldi r0,3
cmp r9,r0
jle disk_verb
ldb r0,[r2]
test r0,r0
jnz usage_error
ldi r0,4
cmp r9,r0
jz shell_help
inc r0
cmp r9,r0
jz shell_cls
inc r0
cmp r9,r0
jz shell_pwd
inc r0
cmp r9,r0
jz shell_volumes
jmp close_window
skip_space:
ldb r0,[r2]
ldi r1,32
cmp r0,r1
jnz spaces_done
inc r2
jmp skip_space
spaces_done:
ret
usage_error:
ldi r0,term_usage&65535
command_error:
ldi r1,amber_32
call put_line
jmp repaint_client
shell_help:
ldi r0,term_help&65535
ldi r1,mint_32
call put_line
ldi r0,term_paths&65535
ldi r1,white_32
call put_line
ldi r0,file_help&65535
ldi r1,white_32
call put_line
ldi r0,term_keys&65535
ldi r1,white_32
call put_line
jmp repaint_client
shell_cls:
ldi r0,0
st r0,[r6],line_count
jmp repaint_client
shell_pwd:
mov r0,r6
ldi r1,pathname
add r0,r1
ldi r1,white_32
call put_line
jmp repaint_client

shell_volumes:
ldi r8,0
volume_line:
mov r2,r8
ldi r3,16
ldi r0,roots
add r2,r0
ldi r4,line_buf
ldi r5,16
call copy_string
ldi r1,line_buf+10
call pad_field
mov r2,r8
ldi r0,3
shl r2,r0
ldi r0,volumes
add r2,r0
ld r0,[r2],presence
test r0,r0
jz empty_volume
ld r0,[r2],probe_error
test r0,r0
jnz invalid_volume
push r2
ldi r0,16
add r2,r0
ldi r1,12
call copy_count
pop r2
ldi r1,line_buf+25
call pad_field
ld r0,[r2],2
ldi r1,2
test r0,r1
ldi r2,term_ro&65535
jz volume_text
ldi r2,term_rw&65535
jmp volume_text
empty_volume:
ldi r2,term_absent&65535
jmp volume_text
invalid_volume:
ldi r2,term_invalid&65535
volume_text:
call copy_string
ldi r0,line_buf
ldi r1,white_32
call put_line
ldi r0,8
add r8,r0
ldi r0,40
cmp r8,r0
jl volume_line
jmp repaint_client
pad_field:
cmp r4,r1
jge padded
ldi r0,32
stb r0,[r4]
inc r4
jmp pad_field
padded:
ret

disk_verb:
ldb r0,[r2]
test r0,r0
jnz trim_arg
ldi r0,2
cmp r9,r0
jnz usage_error
trim_arg:
push r2
arg_end:
ldb r0,[r2]
test r0,r0
jz arg_done
ldi r1,32
cmp r0,r1
jz trailing
inc r2
jmp arg_end
trailing:
ldi r0,0
stb r0,[r2]
inc r2
call skip_space
ldb r0,[r2]
test r0,r0
jz arg_done
pop r2
jmp usage_error
arg_done:
pop r2
mov r0,r9

; R0 job, R2 ASCII argument. Normalize in a 512-byte scratch area before
; applying the ROM limit. R8 is the first byte after the physical root.
resolve_command:
mov r9,r0
ld r0,[r10],job
test r0,r0
ldi r0,term_wait&65535
jnz command_error
call normalize_path
test r0,r0
jz path_error
call term_state
st r0,[r4],target_drive
jmp start_read
path_error:
ldi r0,term_bad_path&65535
jmp command_error

; R6 = base window, R2 = path. Return descriptor (or zero) in R0.
; Leave the absolute, canonical name in path_buf. Preserve R6:R7,R9.
normalize_path:
ldi r3,16
st r2,[r10],arg_ptr
find_colon:
ldb r0,[r2]
test r0,r0
jz relative_path
ldi r1,58
cmp r0,r1
jz qualified
inc r2
jmp find_colon
qualified:
ldi r8,0
try_drive:
ld r2,[r10],arg_ptr
mov r4,r8
ldi r5,16
match_drive:
ldb r0,[r2]
ldb r1,[r4],roots
cmp r0,r1
jnz try_next
inc r2
inc r4
ldi r1,58
cmp r0,r1
jnz match_drive
st r2,[r10],arg_ptr
mov r2,r8
ldi r0,roots
add r2,r0
ldi r4,path_buf
call copy_string
mov r0,r8
ldi r1,3
shl r0,r1
ldi r1,volumes
add r0,r1
mov r8,r4
jmp resolved_base
try_next:
ldi r0,8
add r8,r0
ldi r0,40
cmp r8,r0
jl try_drive
jmp bad_path
relative_path:
mov r2,r6
ldi r0,pathname
add r2,r0
ldi r4,path_buf
ldi r5,16
call copy_string
ld r2,[r10],arg_ptr
ldi r8,path_buf
ld r0,[r6],root_len
add r8,r0
ldb r0,[r2]
ldi r1,47
cmp r0,r1
jnz relative_base
mov r4,r8
relative_base:
ld r0,[r6],device_ptr
resolved_base:
st r0,[r10],path_device
ldi r5,16
ld r2,[r10],arg_ptr
component:
ldb r0,[r2]
test r0,r0
jz resolved
ldi r1,47
cmp r0,r1
jnz dot_test
inc r2
jmp component
dot_test:
ldi r1,46
cmp r0,r1
jnz start_name
ldb r0,[r2],1
test r0,r0
jz skip_dot
ldi r1,47
cmp r0,r1
jz skip_dot
ldi r1,46
cmp r0,r1
jnz start_name
ldb r0,[r2],2
test r0,r0
jz up_level
ldi r1,47
cmp r0,r1
jnz start_name
up_level:
inc r2
remove_name:
cmp r4,r8
jle skip_dot
dec r4
ldb r0,[r4]
ldi r1,47
cmp r0,r1
jnz remove_name
skip_dot:
inc r2
jmp component
start_name:
cmp r4,r8
jz name_first
ldi r0,47
stb r0,[r4]
inc r4
name_first:
ldi r1,12
name_byte:
ldb r0,[r2]
test r0,r0
jz resolved
ldi r5,47
cmp r0,r5
ldi r5,16
jz component
test r1,r1
jz bad_path
dec r1
ldi r5,33
cmp r0,r5
jl bad_path
ldi r5,122
cmp r0,r5
jg bad_path
ldi r5,92
cmp r0,r5
jz bad_path
ldi r5,58
cmp r0,r5
jz bad_path
ldi r5,16
stb r0,[r4]
inc r4
inc r2
jmp name_byte
bad_path:
ldi r0,0
ret
resolved:
ldi r0,path_buf+127
cmp r4,r0
jg bad_path
ldi r0,0
stb r0,[r4]
ld r0,[r10],path_device
ret
start_read:
ldi r5,16
ldi r2,path_buf
mov r4,r6
ldi r0,target_path
add r4,r0
call copy_string
call term_state
st r9,[r4],operation
ldi r0,0
st r0,[r4],total_files
st r0,[r4],file_low
st r0,[r4],file_high
st r0,[r4],last_cr
st r0,[r4],partial_len
st r0,[r4],binary_seen
ldi r0,3
cmp r9,r0
jz continue_type
; The browser will replay from its logical position on its next miss.
ldi r0,0
st r0,[r10],owner
st r0,[r10],request+2
st r0,[r10],request+4
st r0,[r10],request+6
inc r0
st r0,[r10],request
ldi r4,request+16
ldi r5,16
ldi r2,path_buf
call copy_string
queue_term:
st r6,[r10],term_job
jmp repaint_client
