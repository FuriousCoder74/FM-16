; Each candidate uses the same root lookup, FAT validation and PRAM
; protection as qualified RUN. Only absence advances to the next ID.
next_boot:
ld r2,[r6],boot_index
ldb r0,[r6],startup_buf+7-session
cmp r2,r0
jc startup_done
ldi r3,19
ldi r1,startup_buf+8
add r2,r1
ldb r0,[r2]
ld r1,[r6],boot_index
inc r1
st r1,[r6],boot_index
ldi r1,8
shl r0,r1
st r0,[r6],device
jz boot_floppy
mov r4,r0
ldi r5,256
sub r4,r5
ldi r5,241
ld r0,[r4]
ldi r1,8
cmp r0,r1
jnz next_boot
ld r0,[r4],L0_FD_TYPE-L0_ID
ldi r1,2
cmp r0,r1
jnz next_boot
jmp boot_root
boot_floppy:
ld r0,[r12],MEDIA-MODEL
test r0,r0
jz next_boot
boot_root:
ldi r0,boot_fs_error&65535
st r0,[r6],boot_reason
call set_boot_name
call mount_selected
; Both filesystems reserve FAT entries 0 and 1. Check the first page
; explicitly even when the root directory ends on a later FAT page.
ldi r2,0
call fat_pointer
ldi r3,18
ldi r1,65534
ld r0,[r2]
cmp r0,r1
jnz fs_bad
ld r0,[r2],2
cmp r0,r1
jnz fs_bad
call fs_find
ld r4,[r6],slot
test r4,r4
jz next_boot
ldi r5,18
ldi r0,boot_exe_error&65535
st r0,[r6],boot_reason
jmp run_entry
startup_done:
ldi r0,0
st r0,[r6],boot_reason
st r0,[r6],device
st r0,[r12],CHANNEL-MODEL
jmp ready

; Successful cold launch also sets the monitor working directory.
startup_commit:
ld r4,[r2],boot_reason
test r4,r4
jz return
st r0,[r2],boot_reason
ld r4,[r2],device
st r4,[r2],work_drive
ld r4,[r2],volume
st r4,[r2],work_gen
ld r4,[r2],generation_hi
st r4,[r2],work_hi
ldi r4,2
st r4,[r2],work_dir
ret

disk_report:
call disk_buzz
ldi r6,session
ldi r7,19
ld r10,[r6],boot_reason
test r10,r10
jz ordinary_error
ldi r0,0
st r0,[r6],boot_reason
push r10
ld r10,[r6],device
ldi r0,8
shr r10,r0
ldi r0,6
mul r10,r0
ldi r0,physical_names&65535
add r10,r0
call print
pop r10
jmp report
ordinary_error:
ld r0,[r12],MEDIA-MODEL
test r0,r0
jz absent
ldi r10,invalid&65535
jmp report
boot_fs_error: .string " FILESYSTEM OR READ ERROR\n\0"
boot_exe_error: .string " INVALID BOOT.EXE OR LOAD ERROR\n\0"
