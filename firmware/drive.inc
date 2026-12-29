; Core 0 storage context. Slot selector is (index+1)<<8, zero is internal.
; fc90..fcff is below the IRQ handlers and above the saved executable name.
.equ device,-112
.equ generation_hi,-110
.equ spc,-108
.equ cluster_limit,-106
.equ first_user,-104
.equ cluster_bytes,-102
.equ data_end,-100
.equ dir_end,-98
.equ lba_hi,-96
.equ fat_page,-94
.equ fat_dirty,-92
.equ work_drive,-90
.equ work_gen,-88
.equ work_hi,-86
.equ work_dir,-84
.equ boot_drive,-82
.equ boot_hi,-80
.equ directory_buf,0x2000
.equ transfer_buf,0x4000
.equ seen_buf,0x6000
.equ fat_buf,0
.equ copy_buf,0x7000

; R4:R5 = slot base. Check ID before accessing profile registers.
drive_base:
ld r4,[r6],device
ldi r5,256
sub r4,r5
ldi r5,241
ld r0,[r4]
ldi r1,8
cmp r0,r1
jnz fs_bad
ret
drive_check:
call drive_base
ld r0,[r4],L0_FD_GEN_HI-L0_ID
ld r1,[r6],generation_hi
cmp r0,r1
jnz fs_bad
ld r0,[r4],L0_FD_GEN_LO-L0_ID
ld r1,[r6],volume
cmp r0,r1
jnz fs_bad
ld r0,[r4],L0_FD_GEN_HI-L0_ID
ld r1,[r6],generation_hi
cmp r0,r1
jnz fs_bad
ret
drive_flags:
call drive_check
ld r0,[r4],L0_FD_FLAGS-L0_ID
ret

; R0 LBA low, R1 sectors, R2:R3 memory, R4 internal command.
drive_io:
push r8
push r9
push r10
push r11
mov r8,r0
mov r9,r1
mov r10,r4
call drive_flags
ldi r1,4
test r0,r1
jnz fs_bad
st r8,[r4],L0_FD_LBA_LO-L0_ID
ld r0,[r6],lba_hi
st r0,[r4],L0_FD_LBA_HI-L0_ID
st r9,[r4],L0_FD_COUNT-L0_ID
ldi r0,6
st r0,[r12],D1_STATUS-MODEL
ldi r0,0
st r0,[r12],D1_LEN_H-MODEL
ldi r0,9
shl r9,r0
st r9,[r12],D1_LEN-MODEL
ldi r0,1
test r10,r0
jz drive_write
ldi r0,L0_IN-L0_ID
add r0,r4
st r0,[r12],D1_SRC-MODEL
st r5,[r12],D1_SRC_H-MODEL
st r2,[r12],D1_DST-MODEL
st r3,[r12],D1_DST_H-MODEL
ldi r8,13
ldi r9,3
jmp drive_start
drive_write:
ldi r0,L0_OUT-L0_ID
add r0,r4
st r0,[r12],D1_DST-MODEL
st r5,[r12],D1_DST_H-MODEL
st r2,[r12],D1_SRC-MODEL
st r3,[r12],D1_SRC_H-MODEL
ldi r8,37
ldi r9,4
drive_start:
call drive_check
st r9,[r4],L0_CMD-L0_ID
st r8,[r12],D1_CTRL-MODEL
ld r0,[r6],async_start
test r0,r0
jz drive_sync
ldi r0,0
st r0,[r6],async_start
ld r0,[r12],D1_STATUS-MODEL
ldi r1,4
test r0,r1
jnz drive_abort
jmp drive_return
drive_sync:
ldi r10,65535
drive_wait:
ld r0,[r4],L0_FD_FLAGS-L0_ID
ldi r1,16
test r0,r1
jnz drive_abort
ld r9,[r12],D1_STATUS-MODEL
ldi r1,4
test r9,r1
jnz drive_abort
test r0,r1
jnz drive_more
ldi r1,8
test r0,r1
jz drive_abort
ldi r1,2
cmp r9,r1
jz drive_done
drive_more:
dec r10
jnz drive_wait
drive_abort:
ldi r0,2
st r0,[r12],D1_CTRL-MODEL
call drive_check
ldi r0,6
st r0,[r4],L0_CMD-L0_ID
jmp fs_bad
drive_done:
call drive_check
drive_return:
pop r11
pop r10
pop r9
pop r8
ret

; One 4 KiB FAT window, written back only when modified.
fat_change:
call fat_pointer
push r0
ldi r0,1
st r0,[r6],fat_dirty
pop r0
ret
fat_pointer:
push r0
push r1
push r3
push r4
push r5
mov r0,r2
ldi r1,8
shr r0,r1
ldi r1,0xfff8
and r0,r1
inc r0
ld r1,[r6],fat_page
cmp r0,r1
jz fat_hit
push r2
push r0
call fs_flush_fat
pop r0
st r0,[r6],fat_page
ldi r1,8
ld r2,[r6],fat_address
ldi r3,18
call metadata_read
pop r2
fat_hit:
ldi r0,2047
and r2,r0
add r2,r2
ld r0,[r6],fat_address
add r2,r0
pop r5
pop r4
pop r3
pop r1
pop r0
ret
fat_next:
push r2
push r3
mov r2,r4
call fat_pointer
ldi r3,18
ld r4,[r2]
pop r3
pop r2
ret
fs_flush_fat:
ld r0,[r6],fat_dirty
test r0,r0
jz return
ldi r0,0
st r0,[r6],fat_dirty
st r0,[r6],lba_hi
ld r0,[r6],fat_page
ldi r1,8
ld r2,[r6],fat_address
ldi r3,18
jmp fs_write
metadata_read:
push r0
ldi r0,0
st r0,[r6],lba_hi
pop r0
jmp fs_read

fs_cluster:
ldi r1,2
cmp r0,r1
jnc fs_bad
ld r1,[r6],cluster_limit
cmp r0,r1
jc fs_bad
push r2
ldi r2,0
ldi r1,4
push r0
ld r0,[r6],spc
cmp r0,r1
pop r0
jz floppy_cluster
; HD cluster LBA = (cluster-2)*16+144, with high word.
mov r2,r0
ldi r1,12
shr r2,r1
add r0,r0
add r0,r0
add r0,r0
add r0,r0
ldi r1,112
add r0,r1
jnc cluster_done
inc r2
jmp cluster_done
floppy_cluster:
add r0,r0
add r0,r0
ldi r1,60
add r0,r1
cluster_done:
st r2,[r6],lba_hi
pop r2
ret

; COPY keeps a second pinned source context and an independent FAT window.
.equ source_ctx,0x7200
.equ fat_address,-78
.equ source_offset,-76
.equ source_name,-74
.equ saved_flags,-72
.equ saved_time,-70
prepare_copy:
call fs_args
copy_source:
call fs_require
ld r0,[r4],12
st r0,[r6],saved_flags
ld r0,[r4],20
st r0,[r6],saved_time
ld r0,[r4],22
st r0,[r6],saved_time+2
call fs_chain
st r10,[r6],source_name
ldi r2,session+device
ldi r3,19
ldi r4,source_ctx+device
ldi r5,18
ldi r1,12
save_geometry:
ld r0,[r2]
st r0,[r4]
inc r2
inc r2
inc r4
inc r4
dec r1
jnz save_geometry
ldi r4,source_ctx
ld r0,[r6],volume
st r0,[r4],volume
ldi r0,0
st r0,[r4],fat_page
st r0,[r4],source_offset
st r0,[r4],async_start
ld r0,[r6],service
st r0,[r4],service
ldi r0,0x1000
st r0,[r4],fat_address
ld r10,[r6],arg2
call copy_mount
call fs_writable
ldb r0,[r10]
test r0,r0
jnz copy_named
ld r10,[r6],source_name
copy_named:
ldi r0,0
st r0,[r6],file_kind
jmp create_file

; Fill the destination cluster in 2 KiB pieces. Keep the source cluster
; and sector offset across calls when copying from HD to floppy.
copy_data:
push r10
push r11
ld r10,[r6],current
ldi r11,transfer_buf
copy_slice:
ldi r6,source_ctx
ldi r7,18
mov r0,r10
call fs_cluster
ld r1,[r6],source_offset
add r0,r1
ldi r1,4
mov r2,r11
ldi r3,18
call fs_read
ld r0,[r6],source_offset
ldi r1,4
add r0,r1
ld r1,[r6],spc
cmp r0,r1
jnz slice_more
mov r4,r10
call fat_next
mov r10,r4
ldi r0,0
slice_more:
st r0,[r6],source_offset
ldi r6,session
ldi r7,19
ldi r0,2048
add r11,r0
ld r0,[r6],data_end
cmp r0,r11
jz slice_done
ldi r0,65535
cmp r10,r0
jnz copy_slice
ldi r3,18
mov r2,r11
ldi r1,0
zero_tail:
st r1,[r2]
inc r2
inc r2
ld r0,[r6],data_end
cmp r2,r0
jnz zero_tail
slice_done:
st r10,[r6],current
pop r11
pop r10
jmp write_cluster

; Resolve intermediate directory components, leaving the basename for
; the original monitor and INT 3 operations.
path_walk:
call check_directory
path_more:
mov r2,r10
mov r3,r11
path_char:
ldb r0,[r2]
test r0,r0
jz return
ldi r1,32
cmp r0,r1
jz return
ldi r1,47
cmp r0,r1
jz path_step
inc r2
jmp path_char
path_step:
cmp r2,r10
jz fs_syntax
push r2
ldi r0,0
stb r0,[r2]
call fs_require
call directory_flags
ldi r1,1
test r0,r1
jz fs_missing
ld r0,[r4],14
st r0,[r6],cwd
pop r10
ldi r0,47
stb r0,[r10]
inc r10
call check_directory
jmp path_more

volume_sync:
ld r0,[r6],device
test r0,r0
jz return
call drive_check
ldi r0,5
st r0,[r4],L0_CMD-L0_ID
call drive_flags
ldi r1,24
and r0,r1
ldi r1,8
cmp r0,r1
jnz fs_bad
ret
check_handle:
push r0
push r2
push r3
push r4
; On a stale handle release it so a fresh open can proceed.
ldi r0,0
st r0,[r6],handle
ld r1,[r6],device
test r1,r1
jz check_internal
call drive_check
jmp handle_ok
check_internal:
ld r1,[r6],volume
ld r5,[r12],MEDIA_GEN-MODEL
cmp r1,r5
jnz api_fail
handle_ok:
ldi r0,1
st r0,[r6],handle
pop r4
pop r3
pop r2
pop r0
ret
link_async:
st r1,[r6],async_start
call fs_read
ldi r1,1
st r1,[r6],pending_read
jmp api_tell
repeat_program:
ldi r6,session
ldi r7,19
ldi r0,0
st r0,[r6],service
ld r0,[r6],58
test r0,r0
jnz repeat_named
ld r0,[r6],2
ld r1,[r12],MEDIA_GEN-MODEL
cmp r0,r1
jnz no_program
jmp diskload
repeat_named:
ldi r10,session+8
ldi r11,19
call mount_program
jmp run_mounted
mount_program:
ldi r0,0
st r0,[r6],alias_root
ld r0,[r6],boot_drive
st r0,[r6],device
ld r0,[r6],last_disk_dir
st r0,[r6],cwd
ld r0,[r6],2
st r0,[r6],volume
ld r0,[r6],boot_hi
st r0,[r6],generation_hi
ld r0,[r6],device
test r0,r0
jz program_internal
call drive_check
jmp program_mounted
program_internal:
ld r0,[r12],MEDIA_GEN-MODEL
ld r1,[r6],volume
cmp r0,r1
jz program_mounted
; Legacy applications deliberately swap the internal disk to save.
; A fresh open uses its root. Rerun and BOOT: remain pinned.
ld r0,[r6],service
test r0,r0
jz no_program
ldi r0,2
st r0,[r6],cwd
jmp mount_selected
program_mounted:
call mount_selected
ld r0,[r6],last_disk_dir
ld r1,[r6],cwd
cmp r0,r1
jz return
st r0,[r6],cwd
jmp check_directory

; Expand the four dither rows in the file-service scratch area during POST.
expand_spectrum:
ldi r2,spectrum&65535
ldi r3,240
ldi r6,0
ldi r7,18
ldi r8,4
spectrum_row:
ldi r4,20
ldi r5,0
spectrum_repeat:
ldi r1,4
spectrum_pair:
lpm r0,[r2]
add r0,r5
st r0,[r6]
lpm r0,[r2],2
add r0,r5
st r0,[r6],2
lpm r0,[r2],4
add r0,r5
st r0,[r6],4
lpm r0,[r2],6
add r0,r5
st r0,[r6],6
ldi r0,8
add r6,r0
add r2,r0
dec r1
jnz spectrum_pair
ldi r0,0x303
add r5,r0
ldi r0,32
sub r2,r0
dec r4
jnz spectrum_repeat
add r2,r0
dec r8
jnz spectrum_row
st r7,[r12],D0_SRC_H-MODEL
ret
expand_title:
push r4
push r5
ldi r5,240
title_nibble:
mov r4,r0
ldi r1,12
shr r4,r1
add r4,r4
add r4,r4
ldi r1,nibbles&65535
add r4,r1
lpm r1,[r4]
st r1,[r10]
lpm r1,[r4],2
st r1,[r10],2
ldi r1,4
shl r0,r1
add r10,r1
dec r8
jnz title_nibble
pop r5
pop r4
ret

; Continue long paths on the following text row. Preserve the two-cell
; prompt margin, including when backspacing across a wrap after a scroll.
input_char:
ldi r1,97
cmp r0,r1
jl monitor_ascii
ldi r1,122
cmp r0,r1
jg loop
ldi r1,32
sub r0,r1
monitor_ascii:
ldi r1,95
cmp r0,r1
jg loop
ldi r1,260
cmp r11,r1
jge loop
mov r2,r11
ldi r3,16
stb r0,[r2]
inc r11
call glyph
mov r0,r11
ldi r1,68
mod r0,r1
test r0,r0
jnz loop
call newline
ldi r0,16
add r8,r0
jnc loop
inc r9
jmp loop
input_erase:
mov r0,r11
ldi r1,68
mod r0,r1
test r0,r0
jnz erase_cell
ldi r0,640*12-68*8
sub r8,r0
jc erase_cell
dec r9
jmp erase_cell
