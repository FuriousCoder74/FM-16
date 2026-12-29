; Open current directory, or an explicitly qualified absolute path.
fs_open:
ldi r6,session
ldi r7,19
ldi r0,0
st r0,[r6],service
fs_mount:
call check_path
call current_volume
st r0,[r6],device
ld r0,[r6],work_dir
st r0,[r6],cwd
ldi r0,0
st r0,[r6],alias_root
call resolve_volume
mount_selected:
ldi r0,0
st r0,[r6],fat_address
st r0,[r6],fat_dirty
st r0,[r6],fat_page
st r0,[r6],lba_hi
st r0,[r12],SECTORS_H-MODEL
ldi r0,1
st r0,[r12],CHANNEL-MODEL
ld r0,[r6],device
test r0,r0
jnz mount_link
ld r0,[r12],MEDIA_GEN-MODEL
ldi r1,0
jmp mount_gen
mount_link:
call drive_base
ld r1,[r4],L0_FD_GEN_HI-L0_ID
ld r0,[r4],L0_FD_GEN_LO-L0_ID
mount_gen:
; A host swap can arrive between alias resolution and mount. Compare
; the sampled generation before adopting it for any alias-backed I/O.
ld r2,[r6],alias_root
test r2,r2
jz adopt_generation
ld r3,[r6],volume
cmp r0,r3
jnz fs_bad
ld r3,[r6],generation_hi
cmp r1,r3
jnz fs_bad
adopt_generation:
st r0,[r6],volume
st r1,[r6],generation_hi
test r2,r2
jz ordinary_mount
st r2,[r6],cwd
jmp mount_super
ordinary_mount:
ld r2,[r6],work_gen
cmp r0,r2
jnz mount_root
ld r2,[r6],work_hi
cmp r1,r2
jnz mount_root
ld r2,[r6],cwd
test r2,r2
jnz mount_super
mount_root:
ldi r0,2
st r0,[r6],cwd
mount_super:
ldi r0,0
ldi r1,1
ldi r2,0
ldi r3,18
call fs_read
ld r0,[r6],device
test r0,r0
jz mount_f32
call drive_check
ld r0,[r4],L0_FD_TYPE-L0_ID
dec r0
jz mount_f32
dec r0
jnz fs_bad
ldi r2,0
call valid_hd
jz fs_bad
ldi r0,16
ldi r1,32761
ldi r2,3
ldi r3,8192
ldi r4,hd_super&65535
ldi r5,20
jmp mount_geometry
mount_f32:
ldi r0,4
ldi r1,16369
ldi r2,35
ldi r3,2048
ldi r4,super&65535
ldi r5,12
mount_geometry:
st r0,[r6],spc
st r1,[r6],cluster_limit
st r2,[r6],first_user
st r3,[r6],cluster_bytes
ldi r0,transfer_buf
add r0,r3
st r0,[r6],data_end
ldi r0,directory_buf
add r0,r3
st r0,[r6],dir_end
push r6
push r7
mov r6,r5
mov r2,r4
ldi r3,240
ldi r4,0
ldi r5,18
call verify
pop r7
pop r6
jnz fs_bad
jmp path_walk

hd_super:
.string "FURYFS2"
.byte 0
.word 2,512,0,8,16,2,1,0,128,0,144,0,32759,0,0,0

resolve_volume:
mov r2,r10
mov r3,r11
ldi r4,13
resolve_scan:
ldb r0,[r2]
test r0,r0
jz return
ldi r1,47
cmp r0,r1
jz path_root
ldi r1,32
cmp r0,r1
jz return
ldi r1,58
cmp r0,r1
jz path_device
inc r2
dec r4
jnz resolve_scan
ret
path_device:
push r2
call find_device
st r0,[r6],device
pop r2
mov r3,r11
inc r2
ldb r0,[r2]
ldi r1,47
cmp r0,r1
jnz fs_syntax
path_root:
cmp r2,r10
jz strip_root
dec r2
ldb r0,[r2]
inc r2
ldi r1,58
cmp r0,r1
jnz return
strip_root:
mov r10,r2
inc r10
ldi r0,2
st r0,[r6],cwd
ret

; Match prefix against physical names. Return device code in R0.
find_device:
call physical_lookup
ldi r1,1280
cmp r0,r1
jz resolve_alias
ret
physical_lookup:
ldi r4,physical_names&65535
ldi r5,240
ldi r0,0
physical_next:
mov r2,r10
mov r3,r11
push r4
physical_char:
lpmb r1,[r4]
test r1,r1
jz physical_end
push r0
ldb r0,[r2]
cmp r0,r1
pop r0
jnz physical_miss
inc r2
inc r4
jmp physical_char
physical_end:
ldb r1,[r2]
test r1,r1
jz physical_match
push r0
ldi r0,58
cmp r0,r1
pop r0
jz physical_match
physical_miss:
pop r4
ldi r1,6
add r4,r1
ldi r1,256
add r0,r1
ldi r1,1280
cmp r0,r1
jnz physical_next
ret
physical_match:
pop r4
ret
physical_names:
.string "DISK\0\0LINK1\0LINK2\0LINK3\0LINK4\0"
dir_prefix: .string "DIR \0"
cmd_volumes: .string "VOLUMES\0"
cmd_devices: .string "DEVICES\0"
cmd_label: .string "LABEL \0"
cmd_eject: .string "EJECT \0"
cmd_sys: .string "TYPE SYS:/VERSION.TXT\0"

; Session names use 16 bytes per physical device (two generation words
; followed by twelve name bytes). HD labels are always read from sector 0.
.equ label_table,0x9000
.equ label_buffer,0x7600
.equ lookup_result,-66
.equ scan_device,-64
.equ media_flags,-62
.equ media_type,-60
.equ label_ptr,-58
.equ label_input,-56
.equ name_length,-54
.byte 0
probe_volume:
ld r0,[r6],device
ldi r1,4
shr r0,r1
ldi r1,label_table
add r0,r1
st r0,[r6],label_ptr
ldi r0,0
st r0,[r6],media_type
st r0,[r6],media_flags
st r0,[r6],lba_hi
ld r4,[r6],device
test r4,r4
jnz probe_slot
ld r0,[r12],MEDIA-MODEL
st r0,[r6],media_flags
test r0,r0
jz probe_empty
ld r0,[r12],MEDIA_GEN-MODEL
ldi r1,0
jmp probe_floppy
probe_slot:
ldi r5,256
sub r4,r5
ldi r5,241
ld r0,[r4]
ldi r1,8
cmp r0,r1
jnz probe_empty
ld r0,[r4],L0_FD_FLAGS-L0_ID
st r0,[r6],media_flags
ld r0,[r4],L0_FD_GEN_LO-L0_ID
ld r1,[r4],L0_FD_GEN_HI-L0_ID
ld r2,[r4],L0_FD_TYPE-L0_ID
test r2,r2
jz probe_empty
dec r2
jz probe_floppy
st r0,[r6],volume
st r1,[r6],generation_hi
ldi r0,0
ldi r1,1
ldi r2,label_buffer
ldi r3,18
call fs_read
ldi r2,label_buffer
call valid_hd
jz probe_empty
ld r0,[r2],8
ldi r1,2
cmp r0,r1
jnz probe_empty
st r0,[r6],media_type
ldi r2,label_buffer+40
ret
probe_floppy:
st r0,[r6],volume
st r1,[r6],generation_hi
ldi r3,18
ld r2,[r6],label_ptr
ld r4,[r2]
cmp r0,r4
jnz reset_label
ld r4,[r2],2
cmp r1,r4
jz label_ready
reset_label:
st r0,[r2]
st r1,[r2],2
ldi r0,0
st r0,[r2],4
label_ready:
ldi r0,4
add r2,r0
ldi r0,1
st r0,[r6],media_type
ret
probe_empty:
ldi r0,0
ret

lookup_label:
call search_label
ldi r1,65535
cmp r0,r1
jz fs_missing
dec r1
cmp r0,r1
jz ambiguous
ret
search_label:
ldi r0,65535
st r0,[r6],lookup_result
ldi r0,0
lookup_next:
st r0,[r6],device
call probe_volume
test r0,r0
jz lookup_skip
mov r4,r10
mov r5,r11
ldi r1,12
lookup_char:
ldb r0,[r2]
test r0,r0
jz lookup_end
push r1
ldb r1,[r4]
cmp r0,r1
pop r1
jnz lookup_skip
inc r4
inc r2
dec r1
jnz lookup_char
lookup_end:
cmp r4,r10
jz lookup_skip
ldb r0,[r4]
test r0,r0
jz lookup_match
ldi r1,58
cmp r0,r1
jnz lookup_skip
lookup_match:
ld r0,[r6],lookup_result
inc r0
jnz multiple_labels
ld r0,[r6],device
st r0,[r6],lookup_result
lookup_skip:
ld r0,[r6],device
ldi r1,256
add r0,r1
ldi r1,1280
cmp r0,r1
jnz lookup_next
ld r0,[r6],lookup_result
ret
multiple_labels:
ldi r0,65534
ret
ambiguous:
ldi r10,duplicate_text&65535
jmp fs_report

show_volumes:
ldi r6,session
ldi r7,19
ldi r0,0
st r0,[r6],service
st r0,[r6],device
ldi r10,physical_names&65535
show_next:
ldi r0,0
st r0,[r6],label_input
push r10
call print
ldi r0,32
call glyph
ldi r6,session
ldi r7,19
call probe_volume
test r0,r0
jz show_empty
call check_duplicate
push r2
dec r0
ldi r10,f32_text&65535
jz show_kind
ldi r10,hd_text&65535
show_kind:
call print
ldi r6,session
ldi r7,19
ld r0,[r6],media_flags
ldi r1,2
test r0,r1
ldi r10,ro_text&65535
jz show_mode
ldi r10,rw_text&65535
show_mode:
call print
pop r10
ldi r11,18
ldi r4,12
show_char:
ldb r0,[r10]
ldi r1,32
cmp r0,r1
jl show_end
ldi r1,95
cmp r0,r1
jg show_end
push r4
call glyph
pop r4
inc r10
dec r4
jnz show_char
jmp show_end
show_empty:
ld r2,[r6],device
test r2,r2
jz show_none
ldi r3,256
sub r2,r3
ldi r3,241
ld r0,[r2]
inc r0
jz show_none
dec r0
ldi r1,8
cmp r0,r1
jz show_no_media
ldi r1,48
add r0,r1
push r0
ldi r10,other_text&65535
call print
pop r0
call glyph
jmp show_end
show_no_media:
ldi r10,no_media_text&65535
jmp show_status
show_none:
ldi r10,empty_text&65535
show_status:
call print
show_end:
ldi r6,session
ldi r7,19
ld r0,[r6],label_input
test r0,r0
jz show_newline
ldi r10,ambiguous_text&65535
call print
show_newline:
call newline
pop r10
ldi r0,6
add r10,r0
ldi r6,session
ldi r7,19
ld r0,[r6],device
ldi r1,256
add r0,r1
st r0,[r6],device
ldi r1,1280
cmp r0,r1
jnz show_next
jmp ready
f32_text: .string " F32      32 MIB  \0"
hd_text: .string " HD-256  256 MIB  \0"
ro_text: .string "RO  \0"
rw_text: .string "RW  \0"
empty_text: .string " -\0"
duplicate_text: .string "AMBIGUOUS VOLUME. USE DEVICE NAME.\n\0"
.byte 0
eject_volume:
ldi r6,session
ldi r7,19
ldi r0,0
st r0,[r6],service
call find_device
st r0,[r6],device
test r0,r0
jz fs_bad
call probe_volume
test r0,r0
jz fs_missing
call volume_sync
ldi r0,7
st r0,[r4],L0_CMD-L0_ID
ld r0,[r4],L0_FD_ERROR-L0_ID
test r0,r0
jnz fs_bad
call clear_bindings
ld r0,[r6],device
ld r1,[r6],work_drive
cmp r0,r1
jnz ready
ldi r0,0
st r0,[r6],work_drive
st r0,[r6],work_dir
jmp ready
set_label:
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
test r0,r0
jz fs_missing
ld r0,[r6],device
st r0,[r6],scan_device
call validate_label
call search_label
ld r1,[r6],scan_device
cmp r0,r1
jz same_label
inc r0
jnz already_exists
same_label:
st r1,[r6],device
call probe_volume
test r0,r0
jz fs_missing
call store_label
ld r0,[r6],media_type
dec r0
jz temporary_label
call fs_writable
ldi r0,0
ldi r1,1
ldi r2,label_buffer
ldi r3,18
call fs_write
call volume_sync
jmp ready
validate_label:
ld r10,[r6],arg2
ldi r11,16
call physical_lookup
ldi r1,1280
cmp r0,r1
jnz fs_syntax
call alias_lookup
test r0,r0
jnz fs_syntax
mov r2,r10
ldi r3,16
ldi r10,sys_name&65535
ldi r11,240
call compare
jz fs_syntax
ld r10,[r6],arg2
ldi r11,16
mov r4,r10
ldi r5,16
ldb r0,[r4]
test r0,r0
jz fs_syntax
ldi r1,12
label_char:
ldb r0,[r4]
test r0,r0
jz label_pad
push r1
ldi r1,65
cmp r0,r1
jl label_other
ldi r1,90
cmp r0,r1
jg label_other
jmp label_valid
label_other:
ld r1,[r6],arg2
cmp r4,r1
jz fs_syntax
ldi r1,45
cmp r0,r1
jz label_valid
ldi r1,95
cmp r0,r1
jz label_valid
ldi r1,48
cmp r0,r1
jl fs_syntax
ldi r1,57
cmp r0,r1
jg fs_syntax
label_valid:
pop r1
inc r4
label_pad:
dec r1
jnz label_char
ldb r0,[r4]
test r0,r0
jnz fs_syntax
ret
store_label:
ld r4,[r6],arg2
ldi r5,16
ldi r3,18
ldi r1,12
store_next:
ldb r0,[r4]
stb r0,[r2]
test r0,r0
jz store_pad
inc r4
store_pad:
inc r2
dec r1
jnz store_next
ret
temporary_label:
ldi r10,temp_text&65535
jmp report
temp_text: .string "SESSION LABEL ONLY.\n\0"
sys_name: .string "SYS\0"
other_text: .string " DEVICE ID \0"
no_media_text: .string " FURYDRIVE EMPTY OR INVALID\0"
ambiguous_text: .string " AMBIGUOUS\0"
