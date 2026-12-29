; INT 3, Core 0 file service. One handle. The FAT stays in bank 18
; between calls. R0 status (0 success), R1:R2 length/count. Preserve R3+.
.equ saved_sp,192
.equ handle,196
.equ position,198
.equ operation,202
.equ buffer,204
.equ requested,208
.equ pending_read,210
.equ attributes,212
.equ stamp,214
file_service:
push r3
push r4
push r5
push r6
push r7
push r8
push r9
push r10
push r11
push r12
push r13
ldi r6,session
ldi r7,19
ldi r12,0
ldi r13,242
coreid r1
test r1,r1
jnz api_denied
ld r1,[r12],DISK_STATUS-MODEL
dec r1
jz api_busy
ld r1,[r12],D1_STATUS-MODEL
push r5
ldi r5,1
test r1,r5
pop r5
jnz api_busy
ld r1,[r6],service
test r1,r1
jnz api_busy
st r14,[r6],saved_sp
st r15,[r6],saved_sp+2
st r5,[r6],request_hi
ldi r5,1
st r5,[r6],service
st r0,[r6],operation
st r2,[r6],buffer
st r3,[r6],buffer+2
st r4,[r6],requested
ldi r1,9
cmp r0,r1
jc extended_file
ldi r1,0
st r1,[r6],request_hi
test r0,r0
jz api_open
ldi r1,7
cmp r0,r1
jz api_create
ld r1,[r6],handle
test r1,r1
jz api_fail
call check_handle
ldi r1,6
cmp r0,r1
jz api_poll
ld r1,[r6],pending_read
test r1,r1
jnz api_fail
ldi r1,4
cmp r0,r1
jz api_close
ldi r1,8
cmp r0,r1
jz api_stat
ldi r1,3
cmp r0,r1
jz api_seek
ldi r1,5
cmp r0,r1
jc api_check_async
ldi r1,2
cmp r0,r1
jnz api_transfer
call fs_writable
ld r1,[r6],attributes
ldi r0,2
test r1,r0
jnz api_fail
ld r1,[r6],file_head
ld r0,[r6],first_user
cmp r1,r0
jnc api_fail
jmp api_transfer
api_check_async:
jnz api_fail
ldi r0,512
cmp r4,r0
jnz api_fail
ld r1,[r6],position
ldi r0,511
test r0,r1
jnz api_fail
ldi r0,1
test r2,r0
jnz api_fail
api_transfer:
test r4,r4
jz api_fail
mov r0,r2
add r0,r4
jnc buffer_fits
test r0,r0
jnz api_fail
buffer_fits:
ldi r0,16
cmp r3,r0
jz api_range
ld r0,[r6],operation
ldi r1,5
cmp r0,r1
jnz api_fail
ldi r0,32
cmp r3,r0
jnc api_fail
ldi r0,51
cmp r3,r0
jc api_fail
api_range:
ld r0,[r6],position
ld r1,[r6],position+2
add r0,r4
jnc api_end
inc r1
api_end:
call check_end
call seek_position
api_cluster:
ld r1,[r6],spc
cmp r9,r1
jnc seek_more
api_next_cluster:
sub r9,r1
mov r4,r8
call fat_next
mov r8,r4
jmp api_cluster
api_sector:
mov r0,r8
call fs_cluster
add r0,r9
mov r10,r0
ldi r1,1
st r1,[r12],CHANNEL-MODEL
ldi r4,0
st r4,[r12],SECTORS_H-MODEL
ld r4,[r6],operation
ldi r5,5
cmp r4,r5
jz api_async
; A full aligned write replaces every byte. Transfer directly from
; the validated caller buffer, avoiding a redundant read and seek.
ldi r5,2
cmp r4,r5
jnz api_partial
ld r4,[r6],position
ldi r5,511
test r4,r5
jnz api_partial
ld r4,[r6],requested
ldi r11,512
cmp r4,r11
jnc api_partial
ld r2,[r6],buffer
ldi r5,1
test r2,r5
jnz api_partial
ldi r3,16
call fs_write
jmp api_advance
api_partial:
ldi r2,transfer_buf
ldi r3,18
call fs_read
ld r0,[r6],position
ldi r1,511
and r0,r1
add r2,r0
ldi r11,512
sub r11,r0
ld r0,[r6],requested
cmp r0,r11
jc api_chunk
mov r11,r0
api_chunk:
ld r4,[r6],buffer
ld r5,[r6],buffer+2
ld r0,[r6],operation
dec r0
mov r1,r11
jnz api_store
api_load_byte:
ldb r0,[r2]
stb r0,[r4]
inc r2
inc r4
dec r1
jnz api_load_byte
jmp api_advance
api_store:
ldb r0,[r4]
stb r0,[r2]
inc r2
inc r4
dec r1
jnz api_store
mov r0,r10
ldi r1,1
ldi r2,transfer_buf
ldi r3,18
call fs_write
api_advance:
call bump_position
ld r0,[r6],buffer
add r0,r11
st r0,[r6],buffer
ld r0,[r6],requested
sub r0,r11
st r0,[r6],requested
jz api_tell
inc r9
jmp api_cluster
bump_position:
ld r0,[r6],position
add r0,r11
st r0,[r6],position
jnc api_bumped
ld r0,[r6],position+2
inc r0
st r0,[r6],position+2
api_bumped:
ret
api_async:
ld r4,[r6],device
test r4,r4
jnz link_async
st r0,[r12],LBA-MODEL
st r1,[r12],SECTORS-MODEL
st r2,[r12],TARGET-MODEL
st r3,[r12],TARGET_H-MODEL
st r1,[r12],DISK-MODEL
ld r0,[r12],DISK_STATUS-MODEL
dec r0
jnz api_fail
st r1,[r6],pending_read
jmp api_tell
poll_link:
call drive_flags
ldi r1,24
and r0,r1
ldi r1,8
cmp r0,r1
jnz api_fail
ld r0,[r12],D1_STATUS-MODEL
ldi r1,2
cmp r0,r1
jnz api_fail
jmp poll_ok
api_poll:
ld r1,[r6],pending_read
test r1,r1
jz api_fail
ldi r0,0
st r0,[r6],pending_read
ld r0,[r6],device
test r0,r0
jnz poll_link
ld r0,[r12],DISK_STATUS-MODEL
ldi r1,2
cmp r0,r1
jnz api_fail
poll_ok:
ldi r11,512
call bump_position
jmp api_tell
api_seek:
mov r0,r2
mov r1,r3
call check_end
st r0,[r6],position
st r1,[r6],position+2
jmp api_tell
check_end:
ld r4,[r6],file_high
cmp r4,r1
jnc api_fail
jnz api_valid
ld r4,[r6],file_size
cmp r4,r0
jnc api_fail
api_valid:
ret
api_create:
test r4,r4
jz api_fail
api_open:
ld r1,[r6],pending_read
test r1,r1
jnz extended_busy
ldi r0,16
cmp r3,r0
jnz api_fail
ldi r0,65524
cmp r2,r0
jc api_fail
mov r10,r2
mov r11,r3
ldi r0,0
st r0,[r6],handle
st r0,[r6],pending_read
st r0,[r6],position
st r0,[r6],position+2
call mount_program
st r10,[r6],buffer
ld r0,[r6],operation
test r0,r0
jz api_lookup
api_allocate:
ldi r0,0
st r0,[r6],cursor_page
call fs_writable
ld r0,[r6],requested
st r0,[r6],file_size
ld r0,[r6],request_hi
st r0,[r6],file_high
ldi r0,0
st r0,[r6],file_head
st r0,[r6],file_kind
jmp create_file
api_created:
ld r10,[r6],buffer
ld r11,[r6],buffer+2
api_lookup:
call fs_require
ld r0,[r4],12
st r0,[r6],attributes
ld r0,[r4],20
st r0,[r6],stamp
ld r0,[r4],22
st r0,[r6],stamp+2
call fs_chain
ldi r0,1
st r0,[r6],handle
ld r1,[r6],file_size
ld r2,[r6],file_high
jmp api_ok
api_stat:
ld r1,[r6],stamp
ld r2,[r6],stamp+2
ld r0,[r6],attributes
ldi r4,8
shl r0,r4
jmp api_finish
api_close:
call volume_sync
ldi r0,0
st r0,[r6],handle
api_tell:
ld r1,[r6],position
ld r2,[r6],position+2
api_ok:
ldi r0,0
jmp api_finish
api_fail:
; A failing copy may be in the source drive context, with nested calls
; still on the application stack. Unwind via the primary service frame.
ldi r6,session
ldi r7,19
ldi r0,0
st r0,[r6],async_start
ld r1,[r6],handle
test r1,r1
jnz api_restore
st r0,[r6],pending_read
api_restore:
ld r14,[r6],saved_sp
ld r15,[r6],saved_sp+2
ldi r0,1
api_finish:
ldi r4,0
st r4,[r6],service
jmp api_return
api_busy:
ldi r0,2
jmp api_return
api_denied:
ldi r0,1
api_return:
pop r13
pop r12
pop r11
pop r10
pop r9
pop r8
pop r7
pop r6
pop r5
pop r4
pop r3
iret

; INT 4. Core 0 device helpers. R0=status, R1:R2=result. Preserve R3+.
device_service:
push r12
push r13
ldi r12,0
ldi r13,242
coreid r1
test r1,r1
jnz device_error
test r0,r0
jz media_status
dec r0
jz read_clock
dec r0
jz identify
dec r0
jz set_timer
dec r0
jz copy_memory
dec r0
jz init_display
dec r0
jz init_audio
dec r0
jnz device_error
ld r1,[r12],KEY-MODEL
jmp device_ok
media_status:
ld r1,[r12],MEDIA-MODEL
ld r2,[r12],DISK_STATUS-MODEL
jmp device_ok
read_clock:
ld r2,[r12],RTC_H-MODEL
ld r1,[r12],RTC-MODEL
ld r0,[r12],RTC_H-MODEL
cmp r0,r2
jnz read_clock
jmp device_ok
identify:
ldi r1,4
cmp r2,r1
jc device_error
ldi r1,8
shl r2,r1
mov r12,r2
ldi r13,241
ld r1,[r12]
ld r2,[r12],6
jmp device_ok
set_timer:
ldi r1,0
st r1,[r12],TIMER_CTL0-MODEL
st r1,[r12],TIMER_STATUS0-MODEL
st r2,[r12],TIMER0-MODEL
st r3,[r12],PERIOD_H0-MODEL
or r2,r3
jz device_ok
ldi r0,1
st r0,[r12],TIMER_CTL0-MODEL
jmp device_ok
copy_memory:
ld r0,[r12],D2_STATUS-MODEL
ldi r1,1
test r0,r1
jnz device_error
st r2,[r12],D2_SRC-MODEL
st r3,[r12],D2_SRC_H-MODEL
st r4,[r12],D2_DST-MODEL
st r5,[r12],D2_DST_H-MODEL
st r6,[r12],D2_LEN-MODEL
st r7,[r12],D2_LEN_H-MODEL
ldi r0,6
st r0,[r12],D2_STATUS-MODEL
st r1,[r12],D2_CTRL-MODEL
device_copy:
ld r0,[r12],D2_STATUS-MODEL
dec r0
jz device_copy
dec r0
jnz device_error
jmp device_ok
init_display:
ldi r1,6
cmp r2,r1
jc device_error
ldi r0,0
st r0,[r12],FLIP-MODEL
st r0,[r12],SPRITE_COUNT-MODEL
st r0,[r12],TILE_COUNT-MODEL
st r0,[r12],RASTER_SLOTS-MODEL
st r0,[r12],STRIDE-MODEL
st r0,[r12],FRONT-MODEL
st r0,[r12],FRONT_H-MODEL
st r2,[r12],MODE-MODEL
jmp device_ok
init_audio:
ldi r0,0
st r0,[r12],PLAY-MODEL
ldi r0,2
st r0,[r12],V0_GATE-MODEL
st r0,[r12],V1_GATE-MODEL
st r0,[r12],V2_GATE-MODEL
st r0,[r12],V3_GATE-MODEL
st r2,[r12],MASTER-MODEL
device_ok:
ldi r0,0
jmp device_return
device_error:
ldi r0,1
device_return:
pop r13
pop r12
iret

; The FAT is authoritative for directory length. Check every link before
; modifying a page. Use one bit per cluster in bank 18 for cycle detection.
.equ page,220
.equ free_page,222
.equ edit_page,224
check_directory:
ldi r2,seen_buf
ldi r3,18
ldi r1,2048
ldi r0,0
clear_seen:
st r0,[r2]
inc r2
inc r2
dec r1
jnz clear_seen
ld r4,[r6],cwd
check_page:
mov r0,r4
call fs_cluster
mov r2,r4
ldi r0,4
shr r2,r0
add r2,r2
ldi r0,seen_buf
add r2,r0
ldi r0,1
shl r0,r4
ld r1,[r2]
test r1,r0
jnz fs_bad
or r1,r0
st r1,[r2]
call fat_next
ldi r0,65535
cmp r4,r0
jz first_page
ld r0,[r6],first_user
cmp r4,r0
jnc fs_bad
jmp check_page
first_page:
ld r0,[r6],cwd
fetch_page:
st r0,[r6],page
call fs_cluster
ld r1,[r6],spc
ldi r2,directory_buf
ldi r3,18
call fs_read
ret
select_page:
ld r1,[r6],page
cmp r0,r1
jnz fetch_page
ret
another_page:
ld r2,[r6],page
call fat_pointer
ldi r3,18
ld r0,[r2]
ldi r1,65535
cmp r0,r1
jz return
call fetch_page
ldi r0,1
test r0,r0
ret
grow_directory:
ld r4,[r6],first_user
ldi r3,18
find_page:
ld r1,[r6],cluster_limit
cmp r4,r1
jc fs_bad
mov r2,r4
call fat_pointer
ld r0,[r2]
test r0,r0
jz page_available
inc r4
jmp find_page
page_available:
mov r2,r4
call fat_change
ldi r0,65535
st r0,[r2]
ld r2,[r6],page
call fat_change
st r4,[r2]
st r4,[r6],page
ldi r2,directory_buf
ldi r0,0
ld r1,[r6],cluster_bytes
ldi r5,1
shr r1,r5
page_clear:
st r0,[r2]
inc r2
inc r2
dec r1
jnz page_clear
; Initialize on disk before the FAT makes the extension reachable.
mov r0,r4
call fs_cluster
ld r1,[r6],spc
ldi r2,directory_buf
ldi r3,18
call fs_write
ldi r4,directory_buf
ret
