; Low bank workspace between the browser history and command staging.
.equ action_state,0x4f00
.equ tools_open,1
.equ naming,2
.equ checking,3
.equ confirming,4
.equ writing,5
.equ failed_action,6
.equ waiting_drop,7
.equ file_op,0x4f02
.equ file_focus,0x4f04
.equ file_error,0x4f06
.equ path_device,0x4f08
.equ from_device,0x4f0a
.equ to_device,0x4f0c
.equ explicit_yes,0x4f0e
.equ second_arg,0x4f10
.equ file_leaf,0x4f12
.equ clip_device,0x4f14
.equ snapshot_valid,0x4f16
.equ name_len,0x4f18
.equ guarded,0x4f1a
.equ search_view,0x4f1c
.equ path_one,0x5000
.equ path_two,0x5080
.equ file_parent,0x5100
.equ clip_path,0x5180
.equ source_info,0x5200
.equ clip_info,0x5220
.equ new_name,0x5240
.equ find_name,0x5250
.equ file_binding,0x5260
.equ target_leaf,0x5322
.equ panel_top,0x5324

.section DRAM
.org 0x100a00
file_help: .string "MD dir  REN path name  COPY from to  DEL file [YES]\0"
file_usage: .string "Use MD dir, REN old name, COPY from to or DEL file [YES].\0"
file_legacy: .string "Read only. Update FuryOS for guarded writes.\0"
file_busy: .string "Folder still loading. Try again shortly.\0"
file_missing: .string "Cannot read source. Check the path and disk.\0"
file_bad_parent: .string "Cannot open the destination folder.\0"
file_exists: .string "Name already in use. Choose another name.\0"
file_protect: .string "Protected file, folder or disk. No changes made.\0"
file_dir: .string "Choose a file. No folder copy or delete.\0"
file_no_row: .string "Select an item first.\0"
file_stale: .string "Source or disk changed. Check both disks.\0"
file_problem: .string "Write failed. Check space and disk integrity.\0"
file_name_error: .string "Use 1-12 characters without spaces, /, : or \\.\0"
file_clip_error: .string "Select a file and choose Copy first.\0"
file_long: .string "Path too long. Limit is 127 characters.\0"
file_done: .string "Done.\0"
file_cancelled: .string "Cancelled.\0"
file_yes: .string "YES\0"
boot_name: .string "BOOT.EXE\0"
file_check: .string "Checking paths and media...\0"
file_work: .string "Writing...  Keep both disks mounted.\0"
copy_work: .string "Copying...  Keep both disks mounted.\0"
file_keys: .string "Tab / Enter\0"
file_enter: .string "Name\0"
file_dismiss: .string "Click or press Esc to dismiss\0"
file_select: .string "Choose a file action   /   Esc to cancel\0"
file_permanent: .string "Permanent delete\0"
file_bytes: .string "bytes\0"
file_from: .string "From\0"
file_to: .string "To\0"
file_path: .string "Path\0"
.section PRAM

init_files:
ldi r0,0
st r0,[r10],action_state
st r0,[r10],clip_device
st r0,[r10],search_view
st r0,[r10],guarded
ldi r0,19
int 3
test r0,r0
jnz files_ready
ldi r0,2
cmp r1,r0
jl files_ready
st r0,[r10],guarded
files_ready:
ret

; Split up to two arguments in the private uppercase command buffer.
file_command:
ldi r0,5
add r9,r0
st r9,[r10],file_op
ldi r0,0
st r0,[r10],explicit_yes
st r0,[r10],snapshot_valid
ldb r0,[r2]
test r0,r0
jz file_syntax
mov r8,r2
call take_word
st r2,[r10],second_arg
call take_word
ldb r0,[r2]
test r0,r0
jnz file_syntax
ld r2,[r10],second_arg
ldb r1,[r2]
ldi r0,18
cmp r9,r0
jnz count_args
test r1,r1
jz first_path
ldi r4,file_yes&65535
call same_text
jnz file_syntax
ldi r0,1
st r0,[r10],explicit_yes
jmp first_path
count_args:
ldi r0,15
test r1,r1
jz single_argument
cmp r9,r0
jz file_syntax
jmp first_path
single_argument:
cmp r9,r0
jnz file_syntax
first_path:
mov r2,r8
call valid_tail
jnz file_syntax
mov r2,r8
call normalize_path
test r0,r0
jz path_error
st r0,[r10],from_device
st r0,[r10],to_device
ldi r2,path_buf
ldi r4,path_one
call copy_low
ldi r0,16
cmp r9,r0
jz terminal_rename
inc r0
cmp r9,r0
jnz stage_file
ld r2,[r10],second_arg
mov r4,r2
copy_last:
ldb r0,[r4]
inc r4
test r0,r0
jnz copy_last
ldb r0,[r4],-2
ldi r1,47
cmp r0,r1
jz copy_directory
call valid_tail
jnz file_syntax
ld r2,[r10],second_arg
call normalize_path
test r0,r0
jz path_error
st r0,[r10],to_device
ldi r2,path_buf
ldi r4,path_two
call copy_low
jmp stage_file
copy_directory:
call normalize_path
test r0,r0
jz path_error
st r0,[r10],to_device
jmp copy_into
terminal_rename:
ld r2,[r10],second_arg
call valid_name
jnz invalid_name
ld r2,[r10],second_arg
ldi r4,new_name
call copy_low
jmp rename_path
file_syntax:
ldi r0,file_usage&65535
jmp command_error
take_word:
ldb r0,[r2]
test r0,r0
jz word_done
ldi r1,32
cmp r0,r1
jz end_word
inc r2
jmp take_word
end_word:
ldi r0,0
stb r0,[r2]
inc r2
jmp skip_space
word_done:
ret

; Reject an empty final name, . and .. before path normalization.
valid_tail:
call last_part
mov r2,r4
valid_name:
ldi r3,16
mov r4,r2
ldi r5,16
name_scan:
ldb r0,[r4]
test r0,r0
jz check_dots
ldi r1,33
cmp r0,r1
jl name_invalid
ldi r1,122
cmp r0,r1
jg name_invalid
ldi r1,47
cmp r0,r1
jz name_invalid
ldi r1,58
cmp r0,r1
jz name_invalid
ldi r1,92
cmp r0,r1
jz name_invalid
inc r4
jmp name_scan
name_invalid:
ldi r0,1
test r0,r0
ret
check_dots:
sub r4,r2
jz name_invalid
ldi r1,12
cmp r4,r1
jg name_invalid
ldi r1,46
ldb r0,[r2]
cmp r0,r1
jnz name_valid
ldb r0,[r2],1
test r0,r0
jz name_invalid
cmp r0,r1
jnz name_valid
ldb r0,[r2],2
test r0,r0
jz name_invalid
name_valid:
ldi r0,0
test r0,r0
ret

; Return the last component in R4 and the terminator in R2.
last_part:
ldi r3,16
mov r4,r2
ldi r5,16
part_scan:
ldb r0,[r2]
test r0,r0
jz word_done
inc r2
ldi r1,47
cmp r0,r1
jnz part_scan
mov r4,r2
jmp part_scan
copy_low:
ldi r3,16
ldi r5,16
jmp copy_string
same_text:
ldi r3,16
ldi r5,16
same_byte:
ldb r0,[r2]
ldb r1,[r4]
cmp r0,r1
jnz word_done
inc r2
inc r4
test r0,r0
jnz same_byte
ret

; Compose in path_buf first, never append into a fixed 128-byte slot.
rename_path:
ldi r2,path_one
ldi r4,path_buf
call copy_low
ldi r2,path_buf
call last_part
ldi r2,new_name
call copy_low
jmp store_second
copy_into:
ldi r2,path_one
call last_part
mov r2,r4
ldi r4,path_buf
call append_leaf
store_second:
ldi r0,path_buf+127
cmp r4,r0
jg path_too_long
ldi r2,path_buf
ldi r4,path_two
call copy_low
jmp stage_file
append_leaf:
ldi r5,16
leaf_end:
ldb r0,[r4]
test r0,r0
jz leaf_slash
inc r4
jmp leaf_end
leaf_slash:
ldb r0,[r4],-1
ldi r1,47
cmp r0,r1
jz copy_low
stb r1,[r4]
inc r4
jmp copy_low
path_too_long:
ldi r0,file_long&65535
jmp file_failed
invalid_name:
ldi r0,file_name_error&65535
jmp file_failed
