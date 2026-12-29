; INT 3 selectors 13..18. The entire 528-byte request, including the
; result array, must fit in bank 16. Only copy paths into private storage.
.equ second_path,path_buf+128
.equ cursor_page,226
.equ cursor_slot,228
.equ cursor_device,230
.equ cursor_dir,232
.equ cursor_gen,234
.equ cursor_id,238
.equ cursor_sum,242
.equ resume_page,246
.equ resume_slot,248

management:
; Selector 19 advertises the highest supported mutation request version.
ldi r1,19
cmp r0,r1
jnz management_block
ldi r1,2
jmp api_ok
management_block:
ldi r1,18
cmp r1,r0
jnc api_fail
ldi r1,16
cmp r3,r1
jnz api_fail
ldi r1,0xfdf0
cmp r1,r2
jnc api_fail
ldi r1,1
test r2,r1
jnz api_fail
ld r4,[r2]
cmp r4,r1
jz management_flags
inc r1
cmp r4,r1
jnz api_fail
ldi r1,15
cmp r0,r1
jl api_fail
management_flags:
ld r4,[r2],2
ldi r1,18
cmp r0,r1
jnz check_flags
dec r4
check_flags:
test r4,r4
jnz api_fail
ldi r1,16
add r2,r1
ldi r4,path_buf
ldi r5,18
call copy_path
ld r0,[r6],operation
ldi r1,16
cmp r0,r1
jz two_paths
inc r1
cmp r0,r1
jnz mount_first
two_paths:
ld r2,[r6],buffer
ldi r1,144
add r2,r1
ldi r4,second_path
st r4,[r6],arg2
call copy_path
mount_first:
ld r0,[r6],operation
ldi r1,15
cmp r0,r1
jnc management_read
; A mutation can change the FAT even on an I/O failure.
ldi r1,0
st r1,[r6],cursor_page
ldi r1,17
cmp r0,r1
jz management_read
ldi r1,2
st r1,[r6],service
management_read:
ldi r10,path_buf
ldi r11,18
call fs_mount
ldi r4,4
call check_binding
ld r0,[r6],operation
ldi r1,13
cmp r0,r1
jz stat_entry
inc r1
cmp r0,r1
jz list_directory
inc r1
cmp r0,r1
jz make_directory
ldi r1,17
cmp r0,r1
jz copy_source
; Protect the boot name on both filesystems, even when BOOT.EXE has
; ordinary data clusters on an HD. The F32 loader area is also protected
; by fs_edit. Rename takes just a basename, checked by fs_find.
ld r0,[r6],cwd
ldi r1,2
cmp r0,r1
jnz edit_allowed
mov r2,r10
mov r3,r11
push r10
ldi r10,record&65535
ldi r11,240
call compare
jz api_fail
pop r10
ldi r11,18
edit_allowed:
ld r0,[r6],operation
ldi r1,16
cmp r0,r1
jz rename_entry
call fs_writable
jmp delete_entry

; Keep the monitor's normal status messages. Service 1 opens the new
; handle for CREATE, service 2 returns directly after publication.
management_written:
dec r0
jz api_created
jmp api_ok
copy_mount:
ld r0,[r6],service
test r0,r0
jz fs_mount
ldi r0,2
st r0,[r6],service
call fs_mount
ldi r4,10
; V2 binds each path to the physical medium actually mounted. Check
; the destination independently, before copy touches allocation state.
; The I/O routines recheck that same generation on every transfer.
check_binding:
ld r2,[r6],buffer
ldi r3,16
ld r0,[r2]
dec r0
jz return
add r2,r4
ld r0,[r2]
ld r1,[r6],device
ldi r4,8
shr r1,r4
cmp r0,r1
jnz api_fail
ld r0,[r2],2
ld r1,[r6],volume
cmp r0,r1
jnz api_fail
ld r0,[r2],4
ld r1,[r6],generation_hi
cmp r0,r1
jnz api_fail
ret
directory_flags:
ld r0,[r6],service
ldi r1,2
cmp r0,r1
ld r0,[r4],12
jnz return
test r0,r1
jnz fs_bad
ret

stat_entry:
call fs_require
call result_start
call result_record
ldi r10,1
jmp results_end

; One live continuation. Recheck the directory's physical identity and
; both generation words. Validate the full chain on mount, then scan the
; entries in physical order, including the pages before and after the
; requested window. Two running sums detect changed directory contents.
list_directory:
ldb r0,[r10]
test r0,r0
jz list_mounted
call fs_require
ld r0,[r4],12
ldi r1,1
test r0,r1
jz api_fail
ld r0,[r4],14
st r0,[r6],cwd
call check_directory
list_mounted:
ld r2,[r6],buffer
ldi r3,16
ld r0,[r2],4
ld r1,[r2],6
or r0,r1
jz list_begin
ld r0,[r6],cursor_page
test r0,r0
jz api_fail
st r0,[r6],resume_page
ld r0,[r6],cursor_slot
st r0,[r6],resume_slot
ld r0,[r2],4
ld r1,[r6],cursor_id
cmp r0,r1
jnz api_fail
ld r0,[r2],6
ld r1,[r6],cursor_id+2
cmp r0,r1
jnz api_fail
ld r0,[r6],device
ld r1,[r6],cursor_device
cmp r0,r1
jnz api_fail
ld r0,[r6],cwd
ld r1,[r6],cursor_dir
cmp r0,r1
jnz api_fail
ld r0,[r6],volume
ld r1,[r6],cursor_gen
cmp r0,r1
jnz api_fail
ld r0,[r6],generation_hi
ld r1,[r6],cursor_gen+2
cmp r0,r1
jnz api_fail
jmp list_scan
list_begin:
st r0,[r6],resume_page
list_scan:
ldi r8,0
ldi r9,0
ldi r10,0
st r8,[r6],cursor_page
ld r11,[r6],resume_page
call result_start
list_page:
ldi r4,directory_buf
ldi r5,18
ld r0,[r6],page
add r8,r0
add r9,r8
list_item:
test r11,r11
jz list_active
ld r0,[r6],page
cmp r0,r11
jnz list_skip
ld r0,[r6],resume_slot
cmp r0,r4
jnz list_skip
ldi r11,0
list_active:
ld r0,[r4],14
test r0,r0
jz list_skip
ldi r0,8
cmp r10,r0
jz list_full
push r4
call result_record
pop r4
inc r10
jmp list_skip
list_full:
ld r0,[r6],cursor_page
test r0,r0
jnz list_skip
ld r0,[r6],page
st r0,[r6],cursor_page
st r4,[r6],cursor_slot
list_skip:
ldi r1,16
list_word:
ld r0,[r4]
add r8,r0
add r9,r8
inc r4
inc r4
dec r1
jnz list_word
ld r0,[r6],dir_end
cmp r4,r0
jnz list_item
push r2
call another_page
pop r2
ldi r3,16
jnz list_page
test r11,r11
jnz list_invalid
ld r0,[r6],resume_page
test r0,r0
jz list_valid
ld r0,[r6],cursor_sum
cmp r8,r0
jnz list_invalid
ld r0,[r6],cursor_sum+2
cmp r9,r0
jnz list_invalid
list_valid:
ld r0,[r6],cursor_page
test r0,r0
jz results_end
st r8,[r6],cursor_sum
st r9,[r6],cursor_sum+2
ld r0,[r6],device
st r0,[r6],cursor_device
ld r0,[r6],cwd
st r0,[r6],cursor_dir
ld r0,[r6],volume
st r0,[r6],cursor_gen
ld r0,[r6],generation_hi
st r0,[r6],cursor_gen+2
ld r0,[r6],cursor_id
ld r1,[r6],cursor_id+2
inc r0
jnz list_token
inc r1
jnz list_token
inc r0
list_token:
st r0,[r6],cursor_id
st r1,[r6],cursor_id+2
ldi r4,0
jmp results_header
list_invalid:
ldi r0,0
st r0,[r6],cursor_page
jmp api_fail

result_start:
ld r2,[r6],buffer
ldi r3,16
ldi r0,272
add r2,r0
ret
result_record:
ldi r1,16
result_word:
ld r0,[r4]
st r0,[r2]
inc r4
inc r4
inc r2
inc r2
dec r1
jnz result_word
ret
results_end:
ldi r0,0
ldi r1,0
ldi r4,1
results_header:
ld r2,[r6],buffer
st r0,[r2],4
st r1,[r2],6
st r10,[r2],8
st r4,[r2],10
ld r0,[r6],volume
st r0,[r2],12
ld r0,[r6],generation_hi
st r0,[r2],14
jmp api_ok
