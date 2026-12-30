; INT 3 path calls copy and uppercase bounded input without modifying caller memory.
.equ request_hi,-52
.equ path_buf,0x7800
.equ async_start,-50
.equ sector_high,-48
.equ alias_root,-46
.equ alias_slot,-44
.equ aliases,0x9100
extended_file:
ld r1,[r6],handle
test r1,r1
jnz extended_busy
ldi r1,13
cmp r0,r1
jc management
ldi r1,11
cmp r0,r1
jc volume_service
ldi r1,16
cmp r3,r1
jnz api_fail
ldi r4,path_buf
ldi r5,18
call copy_path
jmp open_copied_path
copy_path:
ldi r8,128
copy_path_byte:
ldb r0,[r2]
test r0,r0
jz path_copied
ldi r1,33
cmp r0,r1
jl api_fail
ldi r1,122
cmp r0,r1
jg api_fail
ldi r1,97
cmp r0,r1
jl copy_ascii
ldi r1,32
sub r0,r1
copy_ascii:
stb r0,[r4]
inc r4
inc r2
jz api_fail
dec r8
jnz copy_path_byte
jmp api_fail
path_copied:
stb r0,[r4]
ret
open_copied_path:
st r0,[r6],position
st r0,[r6],position+2
st r0,[r6],pending_read
ldi r10,path_buf
ldi r11,18
call fs_mount
st r10,[r6],buffer
st r11,[r6],buffer+2
ld r0,[r6],operation
ldi r1,9
cmp r0,r1
jz api_lookup
ld r0,[r6],requested
ld r1,[r6],request_hi
or r0,r1
jz api_fail
jmp api_allocate
extended_busy:
ldi r0,2
jmp api_finish

volume_service:
ldi r1,12
cmp r1,r0
jnc api_fail
ldi r1,5
cmp r2,r1
jc api_fail
ldi r1,8
shl r2,r1
st r2,[r6],device
call probe_volume
ld r1,[r6],operation
ldi r5,12
cmp r1,r5
jnz volume_info
test r0,r0
jz api_fail
call volume_sync
jmp api_ok
volume_info:
ldi r1,0
st r1,[r6],label_input
test r0,r0
jz info_prepare
call check_duplicate
info_prepare:
ld r4,[r6],requested
ld r5,[r6],request_hi
ldi r1,16
cmp r5,r1
jnz api_fail
ldi r1,0xffe0
cmp r1,r4
jnc api_fail
ldi r1,1
test r4,r1
jnz api_fail
push r4
ldi r1,16
ldi r8,0
clear_info:
st r8,[r4]
inc r4
inc r4
dec r1
jnz clear_info
pop r4
test r0,r0
jz no_volume
st r0,[r4]
ld r1,[r6],media_flags
ldi r8,3
and r1,r8
ld r8,[r6],label_input
or r1,r8
st r1,[r4],2
ld r1,[r6],volume
st r1,[r4],8
ld r1,[r6],generation_hi
st r1,[r4],10
ldi r1,1
ldi r8,4
dec r0
jz info_size
ldi r1,8
ldi r8,16
info_size:
st r1,[r4],6
push r4
ldi r1,12
info_label:
ldb r0,[r2]
test r0,r0
jz info_label_done
stb r0,[r4],16
inc r4
inc r2
dec r1
jnz info_label
info_label_done:
pop r4
push r4
ldi r0,1
st r0,[r12],CHANNEL-MODEL
ldi r0,0
st r0,[r12],SECTORS_H-MODEL
ldi r1,1
ldi r2,label_buffer
ldi r3,18
call metadata_read
push r6
push r7
ldi r2,super&65535
ldi r3,240
ldi r4,label_buffer
ldi r5,18
ldi r6,12
ldi r0,4
cmp r0,r8
jz info_verify
ldi r2,hd_super&65535
ldi r6,20
info_verify:
call verify
pop r7
pop r6
pop r4
ldi r5,16
jnz no_volume
ld r0,[r4]
st r0,[r4],12
st r8,[r4],14
ld r0,[r4],2
ldi r1,4
or r0,r1
st r0,[r4],2
no_volume:
ld r1,[r4],4
ld r2,[r4],6
jmp api_ok

; High file positions on HD-256 require 19 sector bits.
seek_position:
ld r8,[r6],position
ld r9,[r6],position+2
mov r0,r9
ldi r1,9
shr r0,r1
st r0,[r6],sector_high
ldi r0,7
shl r9,r0
ldi r0,9
shr r8,r0
or r9,r8
ld r8,[r6],file_head
ret
seek_more:
ld r0,[r6],sector_high
test r0,r0
jz api_sector
dec r0
st r0,[r6],sector_high
jmp api_next_cluster

; Pin aliases to device, generation and directory. Only HOME and SAVE
; are assignable. BOOT resolves to the launch volume's root.
alias_lookup:
ldi r4,alias_names&65535
ldi r5,240
ldi r0,aliases
alias_next:
mov r2,r10
mov r3,r11
push r4
ldi r1,4
alias_char:
push r0
push r1
lpmb r0,[r4]
ldb r1,[r2]
cmp r0,r1
pop r1
pop r0
jnz alias_miss
inc r4
inc r2
dec r1
jnz alias_char
ldb r1,[r2]
test r1,r1
jz alias_found
push r0
ldi r0,58
cmp r1,r0
pop r0
jz alias_found
alias_miss:
pop r4
ldi r1,4
add r4,r1
ldi r1,8
add r0,r1
ldi r1,aliases+24
cmp r0,r1
jnz alias_next
ldi r0,0
ret
alias_found:
pop r4
ret
alias_names: .string "SAVEHOMEBOOT"
resolve_alias:
call alias_lookup
test r0,r0
jz lookup_label
ldi r1,aliases+16
cmp r0,r1
jz boot_alias
mov r2,r0
ldi r3,18
ld r0,[r2],6
test r0,r0
jz unavailable
st r0,[r6],alias_root
ld r0,[r2]
st r0,[r6],device
ld r0,[r2],2
st r0,[r6],volume
ld r0,[r2],4
st r0,[r6],generation_hi
jmp alias_check
boot_alias:
ld r0,[r6],boot_drive
st r0,[r6],device
ld r0,[r6],2
st r0,[r6],volume
ld r0,[r6],boot_hi
st r0,[r6],generation_hi
ld r0,[r6]
test r0,r0
jz alias_ok
; Pin BOOT:/ to the launched insertion through the subsequent mount.
ldi r0,2
st r0,[r6],alias_root
alias_check:
ld r0,[r6],device
test r0,r0
jz alias_disk
call drive_check
jmp alias_ok
alias_disk:
ld r0,[r12],MEDIA_GEN-MODEL
ld r1,[r6],volume
cmp r0,r1
jnz unavailable
alias_ok:
ld r0,[r6],device
ret
unavailable:
ldi r10,unavailable_text&65535
jmp fs_report

assign:
ldi r6,session
ldi r7,19
ldi r0,0
st r0,[r6],service
mov r2,r10
mov r3,r11
call fs_space
call user_alias
st r0,[r6],alias_slot
ld r10,[r6],arg2
call alias_lookup
test r0,r0
jnz fs_syntax
call fs_open
ldb r0,[r10]
test r0,r0
jz assign_dir
call fs_require
ld r0,[r4],12
ldi r1,1
test r0,r1
jz fs_missing
ld r0,[r4],14
st r0,[r6],cwd
call check_directory
assign_dir:
ld r2,[r6],alias_slot
ldi r3,18
ld r0,[r6],device
st r0,[r2]
ld r0,[r6],volume
st r0,[r2],2
ld r0,[r6],generation_hi
st r0,[r2],4
ld r0,[r6],cwd
st r0,[r2],6
jmp ready
unassign:
ldi r6,session
ldi r7,19
ldi r0,0
st r0,[r6],service
call user_alias
mov r2,r0
ldi r3,18
ldi r0,0
st r0,[r2],6
jmp ready
user_alias:
call alias_lookup
test r0,r0
jz fs_syntax
ldi r1,aliases+16
cmp r0,r1
jz fs_syntax
ret

; Exact raw duplication only between two different F32 devices.
disk_copy:
ldi r6,session
ldi r7,19
ldi r0,0
st r0,[r6],service
mov r2,r10
mov r3,r11
call fs_space
call find_device
st r0,[r6],device
call probe_volume
dec r0
jnz fs_bad
ld r10,[r6],arg2
mov r2,r10
ldi r3,16
call fs_space
push r10
ld r2,[r6],arg2
ldi r3,16
ldi r10,confirm&65535
ldi r11,240
call compare
jnz fs_syntax
pop r10
ldi r11,16
ld r0,[r6],device
push r0
ld r0,[r6],volume
push r0
ld r0,[r6],generation_hi
push r0
call find_device
st r0,[r6],device
call probe_volume
dec r0
jnz fs_bad
call fs_writable
ldi r4,source_ctx
ldi r5,18
pop r0
st r0,[r4],generation_hi
pop r0
st r0,[r4],volume
pop r0
ld r1,[r6],device
cmp r0,r1
jz fs_bad
st r0,[r4],device
ldi r0,0
st r0,[r4],lba_hi
st r0,[r4],async_start
st r0,[r4],service
call clear_bindings
ldi r0,0
st r0,[r6],work_dir
st r0,[r12],SECTORS_H-MODEL
ldi r0,1
st r0,[r12],CHANNEL-MODEL
ldi r10,0
raw_chunk:
ldi r6,source_ctx
ldi r7,18
mov r0,r10
ldi r1,16
ldi r2,transfer_buf
ldi r3,18
call fs_read
ldi r6,session
ldi r7,19
mov r0,r10
ldi r1,16
ldi r2,transfer_buf
ldi r3,18
call fs_write
ldi r0,16
add r10,r0
jnz raw_chunk
call volume_sync
jmp ready
unavailable_text: .string "ALIAS UNAVAILABLE.\n\0"
assign_prefix: .string "ASSIGN \0"
unassign_prefix: .string "UNASSIGN \0"
diskcopy_prefix: .string "DISKCOPY \0"
; Scan only as far as needed for an allocation, or the whole FAT for FREE.
; R10 is the requested cluster count (FFFF for a full scan).
space_check:
push r10
push r11
ld r10,[r6],file_size
ld r11,[r6],file_high
test r10,r10
jnz space_nonzero
dec r11
space_nonzero:
dec r10
ld r1,[r6],cluster_bytes
ldi r0,1
shr r1,r0
cmp r11,r1
jc no_space
ldi r0,11
ldi r2,5
ldi r3,1024
cmp r1,r3
jz space_shift
ldi r0,13
ldi r2,3
space_shift:
shr r10,r0
shl r11,r2
or r10,r11
inc r10
call scan_free
cmp r0,r10
jnz no_space
pop r11
pop r10
ret
no_space:
ldi r10,full_text&65535
jmp fs_report
scan_free:
ld r4,[r6],first_user
ldi r3,18
ldi r0,0
scan_fat_page:
mov r2,r4
call fat_pointer
ld r5,[r6],cluster_limit
ldi r1,4096
scan_fat_word:
push r1
ld r1,[r2]
test r1,r1
pop r1
jnz scan_used
inc r0
cmp r0,r10
jz return
scan_used:
inc r4
cmp r4,r5
jz return
inc r2
inc r2
cmp r2,r1
jnz scan_fat_word
jmp scan_fat_page

free_command:
ldi r6,session
ldi r7,19
ldi r0,0
st r0,[r6],service
st r0,[r6],alias_root
call find_device
st r0,[r6],device
ldi r0,2
st r0,[r6],cwd
ldi r10,4
ldi r11,16
ldi r0,0
stb r0,[r10]
call mount_selected
ldi r10,65535
call scan_free
ld r1,[r6],cluster_limit
ld r2,[r6],first_user
sub r1,r2
push r1
call print_bytes
ldi r10,free_text&65535
call print
pop r0
call print_bytes
ldi r10,total_text&65535
jmp report

; Multiply clusters by cluster size, then divide by ten in base 256.
print_bytes:
ldi r6,session
ldi r7,19
ld r1,[r6],spc
ldi r2,11
ldi r3,4
cmp r1,r3
jz byte_shift
ldi r2,13
byte_shift:
mov r1,r0
shl r0,r2
ldi r3,16
sub r3,r2
shr r1,r3
ldi r10,0
ldi r5,10
decimal_next:
mov r2,r1
mod r2,r5
div r1,r5
ldi r3,8
shl r2,r3
mov r4,r0
shr r4,r3
or r2,r4
mov r4,r2
div r4,r5
mod r2,r5
shl r2,r3
shl r4,r3
ldi r3,255
and r0,r3
or r2,r0
mov r0,r2
mod r2,r5
div r0,r5
or r0,r4
ldi r3,48
add r2,r3
push r2
inc r10
mov r3,r0
or r3,r1
jnz decimal_next
decimal_emit:
pop r0
call glyph
dec r10
jnz decimal_emit
ret
free_prefix: .string "FREE \0"
free_text: .string " FREE / \0"
total_text: .string " BYTES\n\0"
full_text: .string "INSUFFICIENT SPACE.\n\0"
format_prefix: .string "FORMAT \0"
yes_prefix: .string "YES \0"
.byte 0
format_external:
ldi r6,session
ldi r7,19
ldi r0,0
st r0,[r6],service
mov r2,r10
mov r3,r11
call fs_space
call physical_lookup
ldi r1,1280
cmp r0,r1
jz fs_syntax
st r0,[r6],device
test r0,r0
jz fs_bad
call drive_base
ld r0,[r4],L0_FD_GEN_LO-L0_ID
st r0,[r6],volume
ld r0,[r4],L0_FD_GEN_HI-L0_ID
st r0,[r6],generation_hi
call fs_writable
ld r0,[r4],L0_FD_TYPE-L0_ID
st r0,[r6],media_type
dec r0
jnz format_hd
ld r2,[r6],arg2
ldi r3,16
ldi r10,confirm&65535
ldi r11,240
call compare
jnz fs_syntax
ldi r10,72
jmp format_clear
format_hd:
ld r2,[r6],arg2
ldi r3,16
ldi r10,yes_prefix&65535
ldi r11,240
format_yes:
lpmb r0,[r10]
test r0,r0
jz format_label
ldb r1,[r2]
cmp r0,r1
jnz fs_syntax
inc r2
inc r10
jmp format_yes
format_label:
st r2,[r6],arg2
call validate_label
ldi r10,160
format_clear:
call clear_bindings
ldi r0,0
st r0,[r6],work_dir
st r0,[r6],lba_hi
st r0,[r6]
ldi r2,0
ldi r3,18
ldi r1,4096
format_zero_page:
st r0,[r2]
inc r2
inc r2
dec r1
jnz format_zero_page
ldi r11,16
format_chunk:
mov r0,r11
ldi r1,16
add r11,r1
cmp r10,r11
jc format_full
sub r1,r11
add r1,r10
format_full:
ldi r2,0
ldi r3,18
call fs_write
cmp r11,r10
jnc format_chunk
ldi r2,512
ldi r0,65534
st r0,[r2]
st r0,[r2],2
inc r0
st r0,[r2],4
ldi r2,0
ldi r4,super&65535
ldi r5,240
ldi r1,12
ld r0,[r6],media_type
dec r0
jz format_header
ldi r4,hd_super&65535
ldi r1,20
ldi r0,1
st r0,[r2],52
push r4
push r5
ldi r2,40
call store_label
pop r5
pop r4
ldi r2,0
ldi r3,18
ldi r1,20
format_header:
lpm r0,[r4]
st r0,[r2]
inc r2
inc r2
inc r4
inc r4
dec r1
jnz format_header
ldi r0,0
ldi r1,16
ldi r2,0
call fs_write
call volume_sync
jmp ready

; Validate an HD superblock before writing the label or using its name.
valid_hd:
push r2
push r3
push r4
push r5
push r6
push r7
mov r4,r2
ldi r5,18
ldi r2,hd_super&65535
ldi r3,240
ldi r6,20
call verify
jnz invalid_hd
ldi r0,16
add r4,r0
ldi r1,228
reserved_word:
ld r0,[r4]
test r0,r0
jnz invalid_hd
inc r4
inc r4
dec r1
jnz reserved_word
ldi r0,1
jmp valid_result
invalid_hd:
ldi r0,0
valid_result:
pop r7
pop r6
pop r5
pop r4
pop r3
pop r2
test r0,r0
ret

; Reject overlong individual operands before walking any directories.
check_path:
mov r2,r10
mov r3,r11
ldi r1,128
check_char:
ldb r0,[r2]
test r0,r0
jz return
ldi r4,32
cmp r0,r4
jz return
inc r2
dec r1
jnz check_char
jmp fs_syntax

; Show bound physical names, never a misleading replacement volume label.
list_assignments:
ldi r10,save_text&65535
call print
ldi r2,aliases
call print_binding
ldi r10,home_text&65535
call print
ldi r2,aliases+8
call print_binding
jmp ready
print_binding:
ldi r3,18
ld r0,[r2],6
test r0,r0
jz binding_none
ld r0,[r2]
ldi r1,8
shr r0,r1
ldi r1,6
mul r0,r1
ldi r10,physical_names&65535
add r10,r0
call print
jmp newline
binding_none:
ldi r10,none_text&65535
jmp print

; An explicit physical format invalidates bindings to that medium.
clear_bindings:
ldi r2,aliases
ldi r3,18
ld r0,[r6],device
ldi r4,0
ld r1,[r2]
cmp r0,r1
jnz keep_save
st r4,[r2],6
keep_save:
ld r1,[r2],8
cmp r0,r1
jnz return
st r4,[r2],14
ret
save_text: .string "SAVE: \0"
home_text: .string "HOME: \0"
none_text: .string "UNASSIGNED\n\0"
assign_name: .string "ASSIGN\0"
exists_text: .string "DESTINATION EXISTS.\n\0"
protect_text: .string "WRITE PROTECTED OR NO MEDIA.\n\0"
copy_text: .string "1 FILE COPIED.\n\0"

; A scratch copy survives the probes of other drives. Restore the selected
; context before publishing its descriptor.
check_duplicate:
push r10
push r11
ld r0,[r6],device
st r0,[r6],scan_device
ldi r10,path_buf
ldi r11,18
ldi r1,12
dup_copy:
ldb r0,[r2]
stb r0,[r10]
inc r2
inc r10
dec r1
jnz dup_copy
ldi r0,0
stb r0,[r10]
ldi r10,path_buf
ldb r0,[r10]
test r0,r0
jz dup_done
call search_label
ldi r1,65534
cmp r0,r1
jnz dup_done
ldi r0,8
st r0,[r6],label_input
dup_done:
pop r11
pop r10
ld r0,[r6],scan_device
st r0,[r6],device
jmp probe_volume
; A removed current medium must not silently redirect an unqualified write
; to its replacement. Reset to the internal root on a changed generation.
current_volume:
ld r0,[r6],work_drive
test r0,r0
jz return
mov r2,r0
ldi r3,256
sub r2,r3
ldi r3,241
ld r4,[r2]
ldi r1,8
cmp r4,r1
jnz reset_current
ld r4,[r2],L0_FD_GEN_LO-L0_ID
ld r1,[r6],work_gen
cmp r4,r1
jnz reset_current
ld r4,[r2],L0_FD_GEN_HI-L0_ID
ld r1,[r6],work_hi
cmp r4,r1
jz return
reset_current:
ldi r0,0
st r0,[r6],work_drive
st r0,[r6],work_dir
ret
