; Bank 18: two FAT pages, directory (2000), data (4000), seen bits (6000).
; R6:R7 points to the ROM workspace, R8:R9 is the console cursor.
.equ cwd,24
.equ volume,26
.equ slot,28
.equ vacant,30
.equ arg2,32
.equ file_size,34
.equ file_high,36
.equ file_head,38
.equ file_tail,40
.equ load_sector,42
.equ last_disk_dir,44
.equ io_save,46
.equ service,48
.equ current,50
.equ new_head,52
.equ file_kind,54
.equ load_kind,56
.equ name_copy,0xfc80

fs_commands:
ldi r10,assign_name&65535
call matches
jz list_assignments
ldi r10,free_prefix&65535
call prefix
jz free_command
ldi r10,assign_prefix&65535
call prefix
jz assign
ldi r10,unassign_prefix&65535
call prefix
jz unassign
ldi r10,diskcopy_prefix&65535
call prefix
jz disk_copy
ldi r10,cmd_volumes&65535
call matches
jz show_volumes
ldi r10,cmd_devices&65535
call matches
jz show_volumes
ldi r10,cmd_eject&65535
call prefix
jz eject_volume
ldi r10,cmd_label&65535
call prefix
jz set_label
ldi r10,cmd_sys&65535
call matches
jz memory
ldi r10,reset_name&65535
call matches
jz soft_reset
ldi r10,format_name&65535
call matches
jz fs_format
ldi r10,format_prefix&65535
call prefix
jz format_external
ldi r10,more_name&65535
call matches
jz fs_help
ldi r10,run_prefix&65535
call prefix
jz fs_run
ldi r10,type_prefix&65535
call prefix
jz fs_type
ldi r10,cd_prefix&65535
call prefix
jz fs_cd
ldi r10,md_prefix&65535
call prefix
jz fs_md
ldi r10,ren_prefix&65535
call prefix
jz fs_rename
ldi r10,del_prefix&65535
call prefix
jz fs_delete
ldi r10,copy_prefix&65535
call prefix
jz fs_copy
ldi r10,unknown&65535
jmp report
fs_help:
ldi r10,more_help&65535
jmp report
soft_reset:
; Clear just the monitor. No loss of the last launch or cold POST.
ldi r0,240
st r0,[r12],D0_SRC_H-MODEL
ldi r14,0
ldi r15,20
push r1
push r2
push r3
push r4
push r5
push r6
push r7
jmp fresh_console

prefix:
ldi r2,0
ldi r3,16
ldi r11,240
prefix_loop:
lpmb r0,[r10]
test r0,r0
jz prefix_done
ldb r1,[r2]
cmp r0,r1
jnz return
inc r2
inc r10
jmp prefix_loop
prefix_done:
mov r10,r2
ldi r11,16
ret

; FAT16 directory and data chains. A new volume starts at root.
; No writes across a media change, including between FAT and directory.
fs_write:
ldi r4,0xd002
jmp fs_io
fs_read:
ldi r4,0x1001
fs_io:
ld r5,[r6],device
test r5,r5
jnz drive_io
st r0,[r12],LBA-MODEL
st r1,[r12],SECTORS-MODEL
st r2,[r12],TARGET-MODEL
st r3,[r12],TARGET_H-MODEL
; Eject clears the staged count. Check generation after staging so
; a swap on either side of this read cannot redirect the command.
ld r5,[r12],MEDIA_GEN-MODEL
push r0
ld r0,[r6],volume
cmp r0,r5
pop r0
jnz fs_bad
st r4,[r12],DISK-MODEL
fs_busy:
ld r0,[r12],DISK_STATUS-MODEL
dec r0
jz fs_busy
dec r0
jnz fs_bad
ret

fs_bad:
ld r0,[r6],service
test r0,r0
jnz api_fail
ld r0,[r12],LOCK-MODEL
test r0,r0
jz load_error
ldi r14,0
ldi r15,20
jmp disk_error
fs_missing:
ldi r10,not_found&65535
jmp fs_report
fs_syntax:
ldi r10,more_help&65535
fs_report:
ld r0,[r6],service
test r0,r0
jnz api_fail
ldi r14,0
ldi r15,20
ldi r0,0
st r0,[r12],TOKEN-MODEL
ldi r0,1
st r0,[r12],PROTECT-MODEL
jmp report

; Parse one or two space-separated operands in the monitor's line buffer.
fs_args:
call fs_open
mov r2,r10
mov r3,r11
fs_space:
ldb r0,[r2]
test r0,r0
jz fs_syntax
ldi r1,32
cmp r0,r1
jz fs_split
inc r2
jmp fs_space
fs_split:
ldi r0,0
stb r0,[r2]
inc r2
st r2,[r6],arg2
ret

; R10:R11 names a NUL-terminated string. Save selected and first free slots.
fs_find:
ld r0,[r6],cwd
call select_page
ldi r0,0
st r0,[r6],vacant
st r0,[r6],slot
mov r2,r10
mov r3,r11
ldi r4,0
fs_length:
ldb r0,[r2]
test r0,r0
jz fs_length_done
ldi r1,33
cmp r0,r1
jl fs_syntax
ldi r1,58
cmp r0,r1
jz fs_syntax
ldi r1,47
cmp r0,r1
jz fs_syntax
ldi r1,92
cmp r0,r1
jz fs_syntax
inc r2
inc r4
ldi r1,12
cmp r4,r1
jg fs_syntax
jmp fs_length
fs_length_done:
test r4,r4
jz fs_syntax
scan_page:
ldi r4,directory_buf
ldi r5,18
fs_record:
ld r0,[r4],14
test r0,r0
jnz fs_compare
ld r0,[r6],vacant
test r0,r0
jnz fs_advance
st r4,[r6],vacant
ld r0,[r6],page
st r0,[r6],free_page
jmp fs_advance
fs_compare:
mov r2,r10
mov r3,r11
push r4
ldi r1,12
fs_equal:
ldb r0,[r2]
push r1
ldb r1,[r4]
cmp r0,r1
pop r1
jnz fs_mismatch
test r0,r0
jz fs_found
inc r2
inc r4
dec r1
jnz fs_equal
fs_found:
pop r4
st r4,[r6],slot
ret
fs_mismatch:
pop r4
fs_advance:
ldi r0,32
add r4,r0
ld r0,[r6],dir_end
cmp r4,r0
jnz fs_record
call another_page
jnz scan_page
ret
fs_require:
call fs_find
ld r4,[r6],slot
test r4,r4
jz fs_missing
ldi r5,18
ret
fs_valid_name:
ldb r0,[r10]
ldi r1,46
cmp r0,r1
jnz return
ldb r0,[r10],1
test r0,r0
jz fs_syntax
cmp r0,r1
jnz return
ldb r0,[r10],2
test r0,r0
jz fs_syntax
ret
fs_new:
call fs_valid_name
call fs_find
ld r0,[r6],slot
test r0,r0
jnz already_exists
ld r4,[r6],vacant
test r4,r4
jz fs_extend
ld r0,[r6],free_page
call select_page
ld r4,[r6],vacant
jmp vacant_found
already_exists:
ldi r10,exists_text&65535
jmp fs_report
fs_extend:
call grow_directory
push r4
call space_check
pop r4
ldi r5,18
vacant_found:
ldi r5,18
ret

; Validate cluster count and terminal link before using an extent.
fs_chain:
ld r0,[r4],12
ldi r1,1
test r0,r1
jnz fs_bad
ld r2,[r4],14
st r2,[r6],file_head
ld r0,[r4],16
st r0,[r6],file_size
ld r1,[r4],18
st r1,[r6],file_high
; Count clusters using (length-1) >> 11 or 13, plus one.
mov r5,r0
or r5,r1
jz fs_bad
test r0,r0
jnz chain_minus
dec r1
chain_minus:
dec r0
ld r3,[r6],cluster_bytes
ldi r5,1
shr r3,r5
cmp r1,r3
jc fs_bad
ldi r5,11
ldi r4,5
ldi r2,1024
cmp r3,r2
jz chain_shift
ldi r5,13
ldi r4,3
chain_shift:
shl r1,r4
shr r0,r5
or r1,r0
inc r1
ld r2,[r6],file_head
ldi r3,18
ld r5,[r6],file_head
ld r0,[r6],first_user
cmp r5,r0
ld r5,[r6],first_user
jc fs_link
ldi r5,3
fs_link:
mov r0,r5
cmp r2,r0
jnc fs_bad
ld r0,[r6],cluster_limit
cmp r2,r0
jc fs_bad
call fat_pointer
ld r2,[r2]
dec r1
jnz fs_link
inc r2
jnz fs_bad
ret

fs_type:
call fs_open
call fs_require
call fs_chain
ld r10,[r6],file_head
type_chunk:
mov r0,r10
call fs_cluster
ld r1,[r6],spc
ldi r2,transfer_buf
ldi r3,18
call fs_read
mov r4,r10
call fat_next
mov r10,r4
ldi r5,18
ldi r4,transfer_buf
type_char:
ldb r0,[r4]
inc r4
push r4
push r5
push r6
push r7
ldi r1,10
cmp r0,r1
jz type_lf
ldi r1,32
cmp r0,r1
jl type_skip
ldi r1,97
cmp r0,r1
jl type_print
ldi r1,32
sub r0,r1
type_print:
ldi r1,95
cmp r0,r1
jg type_skip
call glyph
mov r0,r9
ldi r1,32
sub r0,r1
ldi r1,256
mul r0,r1
mov r2,r8
ldi r1,8
shr r2,r1
add r0,r2
ldi r1,30
mod r0,r1
ldi r1,2
cmp r0,r1
jl type_skip
ldi r1,255
mov r0,r8
and r0,r1
ldi r1,96
cmp r0,r1
jl type_skip
type_lf:
call newline
type_skip:
pop r7
pop r6
pop r5
pop r4
ld r0,[r6],file_size
test r0,r0
jnz type_sub
ld r1,[r6],file_high
dec r1
st r1,[r6],file_high
type_sub:
dec r0
st r0,[r6],file_size
ld r1,[r6],file_high
or r0,r1
jz type_end
ld r0,[r6],data_end
cmp r0,r4
jnz type_char
jmp type_chunk
type_end:
call newline
jmp ready

fs_cd:
call fs_open
ldb r0,[r10]
test r0,r0
jz remember_cwd
cd_child:
call fs_require
ld r0,[r4],12
ldi r1,1
test r0,r1
jz fs_bad
ld r0,[r4],14
ldi r1,2
cmp r0,r1
jz parent_ok
ld r1,[r6],first_user
cmp r0,r1
jnc fs_bad
parent_ok:
call fs_cluster
ld r0,[r4],14
st r0,[r6],cwd
remember_cwd:
ld r0,[r6],cwd
st r0,[r6],work_dir
ld r0,[r6],device
st r0,[r6],work_drive
ld r0,[r6],volume
st r0,[r6],work_gen
ld r0,[r6],generation_hi
st r0,[r6],work_hi
jmp ready

fs_flush_directory:
ld r0,[r6],page
call fs_cluster
ld r1,[r6],spc
ldi r2,directory_buf
ldi r3,18
call fs_write
call volume_sync
ld r0,[r6],service
test r0,r0
jnz management_written
ld r0,[r6],file_head
test r0,r0
jz ready
ldi r10,copy_text&65535
jmp report
fs_writable:
ld r0,[r6],device
test r0,r0
jz internal_writable
call drive_flags
ldi r1,3
and r0,r1
jmp check_writable
internal_writable:
ld r0,[r12],MEDIA-MODEL
check_writable:
ldi r1,3
cmp r0,r1
jz return
ldi r10,protect_text&65535
jmp fs_report
fs_edit:
call fs_valid_name
call fs_require
ld r0,[r4],12
ldi r1,2
test r0,r1
jnz fs_bad
ld r0,[r4],14
ld r1,[r6],first_user
cmp r0,r1
jnc fs_bad
ret
fs_rename:
call fs_args
rename_entry:
ldi r0,0
st r0,[r6],file_head
call fs_writable
call fs_edit
ld r0,[r6],page
st r0,[r6],edit_page
push r4
ld r10,[r6],arg2
call fs_valid_name
call fs_find
ld r0,[r6],slot
test r0,r0
jnz fs_bad
ld r0,[r6],edit_page
call select_page
pop r4
ldi r5,18
call fs_name
jmp fs_flush_directory
fs_delete:
call fs_args
call fs_writable
push r10
ld r2,[r6],arg2
ldi r3,16
ldi r10,confirm&65535
ldi r11,240
call compare
jnz fs_syntax
pop r10
ldi r11,16
delete_entry:
call fs_edit
push r4
call fs_chain
ld r2,[r6],file_head
ldi r3,18
free_next:
ld r0,[r6],first_user
cmp r2,r0
jnc fs_bad
call fat_change
ld r4,[r2]
ldi r0,0
st r0,[r2]
mov r2,r4
inc r4
jnz free_next
pop r4
ldi r5,18
call fs_zero_record
; Unpublish the name before freeing sectors.
ld r0,[r6],page
call fs_cluster
ld r1,[r6],spc
ldi r2,directory_buf
ldi r3,18
call fs_write
call fs_flush_fat
call volume_sync
ld r0,[r6],service
test r0,r0
jnz api_ok
jmp ready

fs_zero_record:
push r4
ldi r0,0
ldi r1,16
fs_zero:
st r0,[r4]
inc r4
inc r4
dec r1
jnz fs_zero
pop r4
ret
fs_name:
stamp_record:
ld r0,[r12],RTC_H-MODEL
ld r1,[r12],RTC-MODEL
st r1,[r4],20
ld r1,[r12],RTC_H-MODEL
cmp r0,r1
jnz stamp_record
st r0,[r4],22
mov r2,r10
mov r3,r11
ldi r1,12
write_name:
ldb r0,[r2]
stb r0,[r4]
test r0,r0
jz name_pad
inc r2
name_pad:
inc r4
dec r1
jnz write_name
ret

fs_md:
call fs_open
make_directory:
call fs_writable
ldi r0,1
st r0,[r6],file_kind
ld r0,[r6],cluster_bytes
st r0,[r6],file_size
ldi r0,0
st r0,[r6],file_high
st r0,[r6],file_head
jmp create_file
fs_copy:
jmp prepare_copy
create_file:
call space_check
call fs_new
st r4,[r6],vacant
call fs_zero_record
call fs_name
ld r0,[r6],file_kind
st r0,[r4]
ld r0,[r6],file_size
st r0,[r4],4
ld r0,[r6],file_high
st r0,[r4],6
ld r0,[r6],file_head
st r0,[r6],current
test r0,r0
jz allocation_start
ld r0,[r6],saved_flags
st r0,[r4]
ld r0,[r6],saved_time
st r0,[r4],8
ld r0,[r6],saved_time+2
st r0,[r4],10
allocation_start:
ldi r0,0
st r0,[r6],file_tail
ld r10,[r6],first_user
allocate:
ld r0,[r6],cluster_limit
cmp r10,r0
jc fs_bad
mov r2,r10
call fat_pointer
ldi r3,18
ld r0,[r2]
test r0,r0
jz allocated
inc r10
jmp allocate
allocated:
ld r4,[r6],file_tail
test r4,r4
jnz append_cluster
ld r4,[r6],vacant
ldi r5,18
st r10,[r4],14
jmp new_tail
append_cluster:
mov r2,r4
call fat_change
st r10,[r2]
new_tail:
mov r2,r10
call fat_change
st r10,[r6],file_tail
ldi r0,65535
st r0,[r2]
ld r0,[r6],file_kind
test r0,r0
jnz make_dir
ld r0,[r6],current
test r0,r0
jz make_dir
jmp copy_data
make_dir:
ldi r2,transfer_buf
ldi r3,18
ld r1,[r6],cluster_bytes
ldi r0,1
shr r1,r0
ldi r0,0
clear_directory:
st r0,[r2]
inc r2
inc r2
dec r1
jnz clear_directory
ld r0,[r6],file_kind
test r0,r0
jnz directory_parent
jmp write_cluster
directory_parent:
ldi r2,transfer_buf
ldi r0,0x2e2e
st r0,[r2]
ldi r0,1
st r0,[r2],12
ld r0,[r6],cwd
st r0,[r2],14
ld r0,[r6],cluster_bytes
st r0,[r2],16
ldi r0,65535
st r0,[r6],current
write_cluster:
mov r0,r10
call fs_cluster
ld r1,[r6],spc
ldi r2,transfer_buf
ldi r3,18
call fs_write
; The record already holds the original size. Count bytes remaining,
; including a partial destination cluster on HD-to-F32 copies.
ld r0,[r6],file_size
ld r1,[r6],cluster_bytes
ld r4,[r6],file_high
test r4,r4
jnz more_data
cmp r1,r0
jc allocation_done
more_data:
sub r0,r1
jc no_borrow
dec r4
st r4,[r6],file_high
no_borrow:
st r0,[r6],file_size
jmp allocate
allocation_done:
call fs_flush_fat
jmp fs_flush_directory

; Rebuild only the allocation and root metadata on an explicitly confirmed disk.
fs_format:
ldi r6,session
ldi r7,19
ld r0,[r6],work_drive
test r0,r0
jnz fs_bad
st r0,[r6],device
call fs_writable
call clear_bindings
ldi r0,0
st r0,[r6],work_dir
ld r0,[r12],MEDIA_GEN-MODEL
st r0,[r6],volume
ldi r0,2
st r0,[r6],cwd
ldi r0,1
st r0,[r12],CHANNEL-MODEL
ldi r0,0
st r0,[r6]
st r0,[r12],SECTORS_H-MODEL
ldi r2,0
ldi r3,18
ldi r1,0x4400
format_zero:
st r0,[r2]
inc r2
inc r2
dec r1
jnz format_zero
ldi r2,0
ldi r0,65534
st r0,[r2]
st r0,[r2],2
inc r0
st r0,[r2],4
ldi r0,1
ldi r1,64
call fs_write
ldi r2,0x8000
ldi r3,18
ldi r0,68
ldi r1,4
call fs_write
ldi r4,super&65535
ldi r5,240
ldi r1,12
format_super:
lpm r0,[r4]
st r0,[r2]
inc r2
inc r2
inc r4
inc r4
dec r1
jnz format_super
ldi r0,0
ldi r1,1
ldi r2,0x8000
call fs_write
jmp ready

; Resolve a named executable in the working directory. Save the candidate
; name outside low DRAM, which can be replaced by an executable segment.
fs_run:
call fs_open
run_mounted:
call fs_require
run_entry:
call handoff_candidate
ld r0,[r6],file_size
ldi r1,511
test r0,r1
jnz fs_bad
ld r2,[r6],file_high
test r2,r2
jnz large_file
ldi r1,1024
cmp r0,r1
jnc fs_bad
jmp length_ok
large_file:
; 24 banks of payload plus the header sector.
ldi r1,24
cmp r2,r1
jnc length_ok
jnz fs_bad
ldi r1,512
cmp r1,r0
jnc fs_bad
length_ok:
ld r4,[r6],slot
ldi r5,18
ldi r2,name_copy
ldi r3,19
ldi r1,6
save_name:
ld r0,[r4]
st r0,[r2]
inc r2
inc r2
inc r4
inc r4
dec r1
jnz save_name
ldi r0,0
st r0,[r2]
ldi r0,1
st r0,[r6],load_kind
st r0,[r12],TOKEN-MODEL
push r8
push r9
ld r10,[r6],file_size
ld r0,[r6],file_head
; Reuse the copy workspace as a forward FAT cursor during launch.
st r0,[r6],file_tail
ldi r1,0
st r1,[r6],load_sector
call fs_cluster
ldi r1,1
ldi r2,0
ldi r3,17
call fs_read
ld r7,[r6],file_high
ldi r4,0
ldi r5,17
jmp check_header

; R0 = file sector, R4:R5 = descriptor. Split at FAT boundaries.
load_chain:
push r6
push r7
push r8
push r9
push r10
push r11
ldi r6,session
ldi r7,19
ld r8,[r6],file_tail
mov r9,r0
ld r1,[r6],load_sector
sub r9,r1
jnc fs_bad
ld r10,[r12],SECTORS-MODEL
ld r2,[r12],TARGET-MODEL
ld r3,[r12],TARGET_H-MODEL
seek_cluster:
ld r1,[r6],spc
cmp r9,r1
jnc read_cluster
sub r9,r1
next_cluster:
ld r0,[r6],load_sector
ld r1,[r6],spc
add r0,r1
st r0,[r6],load_sector
mov r4,r8
call fat_next
mov r8,r4
jmp seek_cluster
read_cluster:
mov r0,r8
call fs_cluster
add r0,r9
ld r1,[r6],spc
sub r1,r9
cmp r10,r1
jc read_extent
mov r1,r10
read_extent:
sub r10,r1
mov r11,r1
call fs_read
test r10,r10
jz chain_done
ldi r0,9
shl r11,r0
add r2,r11
jnc chain_same_bank
inc r3
chain_same_bank:
ldi r9,0
jmp next_cluster
chain_done:
st r8,[r6],file_tail
pop r11
pop r10
pop r9
pop r8
pop r7
pop r6
ldi r5,17
ldi r0,0
st r0,[r12],TARGET-MODEL
test r0,r0
ret
reset_name: .string "RESET\0"
format_name: .string "FORMAT YES\0"
confirm: .string "YES\0"
more_name: .string "HELP FILES\0"
type_prefix: .string "TYPE \0"
run_prefix: .string "RUN \0"
cd_prefix: .string "CD \0"
md_prefix: .string "MD \0"
ren_prefix: .string "REN \0"
del_prefix: .string "DEL \0"
copy_prefix: .string "COPY \0"
more_help: .string "CD NAME   CD ..   CD /   MD NAME   TYPE FILE   RUN FILE\nCOPY A B   REN A B   DEL FILE YES   FORMAT YES   RESET\n\0"
not_found: .string "FILE NOT FOUND.\n\0"


