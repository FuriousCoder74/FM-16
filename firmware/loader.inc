; Fast path for flat boot disks. Fall back to the FAT walker for other layouts.
diskload:
ldi r2,session
ldi r3,19
ldi r0,0
st r0,[r2],56
st r0,[r2],alias_root
st r0,[r2],device
st r0,[r2],generation_hi
ld r0,[r12],MEDIA_GEN-MODEL
st r0,[r2],26
ldi r0,2
st r0,[r2],24
push r8
push r9
ldi r0,1
st r0,[r12],TOKEN-MODEL
st r0,[r12],CHANNEL-MODEL
st r0,[r12],SECTORS-MODEL
ldi r4,0
ldi r5,17
st r4,[r12],TARGET-MODEL
st r5,[r12],TARGET_H-MODEL
ldi r0,0
call sector
jnz reject
ldi r2,super&65535
ldi r3,240
ldi r6,12
call verify
jnz reject
ldi r0,68
call sector
jnz reject
ldi r2,record&65535
ldi r6,8
call verify
jnz find_boot
ld r10,[r4]
ld r0,[r4],2
ldi r1,0
cmp r0,r1
jnz find_boot
; File size is a multiple of 512 in [1024,65024].
mov r7,r10
ldi r0,511
test r7,r0
jnz reject
ldi r0,9
shr r7,r0
ldi r0,2
cmp r7,r0
jl reject
ldi r0,3
add r7,r0
ldi r0,2
shr r7,r0
ldi r0,1
call sector
jnz reject
ld r0,[r4],4
inc r0
jnz reject
ldi r4,6
ldi r6,4
fat_loop:
ld r0,[r4]
dec r7
jz last_cluster
cmp r6,r0
jnz find_boot
inc r6
inc r4
inc r4
jmp fat_loop
last_cluster:
inc r0
jnz reject
ldi r0,72
call sector
jnz reject
; R7:R10 = directory length (high:low). The flat path exhausted R7.
check_header:
ldi r3,240
ldi r2,header&65535
ldi r6,2
call verify
jnz reject
ld r0,[r4]
dec r0
jnz check_v2
test r7,r7
jnz reject
jmp version_ok
check_v2:
dec r0
jnz reject
version_ok:
ld r0,[r4],2
ldi r1,32
cmp r0,r1
jnz reject
ldi r4,8
ld r0,[r4],2
ldi r1,4
cmp r0,r1
jc reject
ld r0,[r4]
ld r1,[r4],4
or r0,r1
ldi r1,1
test r0,r1
jnz reject
ld r0,[r4],6
ldi r1,16
cmp r0,r1
jnc reject
ldi r1,20
cmp r0,r1
jnc stack_ok
jnz reject
ld r0,[r4],4
test r0,r0
jnz reject
stack_ok:
ld r11,[r4],8
test r11,r11
jz reject
ldi r1,21
cmp r11,r1
jc reject
ldi r4,18
ldi r2,trailer&65535
ldi r6,3
call verify
jnz reject
ld r0,[r4]
cmp r0,r10
jnz reject
ld r0,[r4],2
cmp r0,r7
jnz reject
ldi r4,28
ldi r6,2
call verify
jnz reject
; Sorted disjoint destination ranges. R3:R8 is the first unused source byte,
; R9 the previous kind, R6 the previous end bank, R2 the end offset.
ldi r8,512
ldi r9,0
ldi r6,0
ldi r2,0
ldi r3,0
validate:
ld r0,[r4],2
ld r1,[r4],20
or r0,r1
ld r1,[r4],22
or r0,r1
jnz reject
ld r0,[r4]
ldi r1,255
and r0,r1
ldi r1,5
cmp r0,r1
jc reject
cmp r0,r9
jnc reject
jnz new_region
ld r1,[r4],6
cmp r1,r6
jnc reject
jnz new_region
ld r1,[r4],4
cmp r1,r2
jnc reject
new_region:
mov r9,r0
ld r2,[r4],16
ld r6,[r4],18
mov r1,r2
or r1,r6
jz reject
ld r1,[r4],6
add r6,r1
jc reject
ld r1,[r4],4
add r2,r1
jnc no_bank_carry
inc r6
jz reject
no_bank_carry:
ldi r0,capacities&65535
ldi r1,240
add r0,r9
add r0,r9
push r2
push r3
mov r2,r0
mov r3,r1
lpm r0,[r2]
pop r3
pop r2
cmp r6,r0
jnc fits
jnz reject
test r2,r2
jnz reject
fits:
ld r0,[r4]
sub r0,r9
jz stored_segment
ldi r1,256
cmp r0,r1
jnz reject
ld r0,[r4],12
ld r1,[r4],14
or r0,r1
ld r1,[r4],10
or r0,r1
jnz reject
jmp validated
stored_segment:
; Compare full offsets before adding. Length already fits its region.
ld r0,[r4],10
cmp r0,r3
jnc reject
jnz source_ok
ld r1,[r4],8
cmp r1,r8
jnc reject
source_ok:
mov r3,r0
ld r8,[r4],8
ld r0,[r4],14
ld r1,[r4],18
cmp r0,r1
jnz reject
add r3,r0
jc reject
ld r0,[r4],12
ld r1,[r4],16
cmp r0,r1
jnz reject
add r8,r0
jnc source_end
inc r3
jz reject
source_end:
cmp r7,r3
jnc reject
jnz within_file
cmp r10,r8
jnc reject
within_file:
test r9,r9
jnz validated
; Mark entry only if its instruction is contained in stored code.
push r3
ldi r0,0
ldi r1,17
ld r3,[r0],10
ld r0,[r0],8
ld r1,[r4],6
cmp r3,r1
jnc entry_done
jnz entry_end
ld r1,[r4],4
cmp r0,r1
jnc entry_done
entry_end:
inc r0
jnz entry_hi
inc r3
entry_hi:
cmp r3,r6
jnc mark_entry
jnz entry_done
cmp r0,r2
jc entry_done
mark_entry:
ldi r0,30
ldi r1,17
st r1,[r0]
entry_done:
pop r3
validated:
ldi r1,24
add r4,r1
dec r11
jnz validate
ldi r0,30
ldi r1,17
ld r0,[r0]
test r0,r0
jz reject
call cue_handoff
ldi r4,16
ldi r5,17
ld r7,[r4]
ldi r4,32
ldi r0,0
st r0,[r12],PROTECT-MODEL
load_segment:
ld r0,[r4]
ldi r1,255
and r0,r1
add r0,r0
ldi r2,banks&65535
ldi r3,240
add r2,r0
lpm r3,[r2]
ld r2,[r4],4
ld r0,[r4],6
add r3,r0
ld r6,[r4],16
ld r9,[r4],18
ld r10,[r4],8
ld r8,[r4],10
ld r0,[r4]
ldi r1,256
test r0,r1
jnz zero_range
; Direct transfers for aligned full sectors, one scratch sector for edges.
payload:
mov r0,r10
ldi r1,9
shr r0,r1
mov r11,r8
ldi r1,7
shl r11,r1
or r0,r11
ldi r11,511
and r11,r10
jnz partial
ldi r1,1
test r2,r1
jnz partial
; Cap a direct transfer at 127 sectors so its byte count fits R11.
ldi r1,127
test r9,r9
jnz direct_chunk
ldi r1,512
cmp r6,r1
jnc partial
mov r1,r6
ldi r11,9
shr r1,r11
direct_chunk:
mov r11,r1
push r2
push r3
call read_payload
pop r3
pop r2
ldi r1,9
shl r11,r1
jmp advance_payload
partial:
push r2
push r3
ldi r1,1
ldi r2,512
ldi r3,17
call read_payload
pop r3
pop r2
ldi r0,512
add r0,r11
st r0,[r12],D2_SRC-MODEL
ldi r0,17
st r0,[r12],D2_SRC_H-MODEL
ldi r0,512
sub r0,r11
mov r11,r0
test r9,r9
jnz copy_bytes
cmp r6,r0
jc copy_bytes
mov r11,r6
copy_bytes:
ldi r0,0
st r0,[r12],D2_LEN_H-MODEL
st r11,[r12],D2_LEN-MODEL
ldi r0,1
call payload_dma
advance_payload:
add r2,r11
jnc same_bank
inc r3
same_bank:
add r10,r11
jnc same_source_bank
inc r8
same_source_bank:
sub r6,r11
jc remaining
dec r9
remaining:
mov r0,r9
or r0,r6
jnz payload
jmp segment_done
zero_range:
ldi r0,blank&65535
st r0,[r12],D2_SRC-MODEL
ldi r0,240
st r0,[r12],D2_SRC_H-MODEL
st r6,[r12],D2_LEN-MODEL
st r9,[r12],D2_LEN_H-MODEL
ldi r0,9
call payload_dma
segment_done:
ldi r1,24
add r4,r1
dec r7
jnz load_segment
; Media can change during a final scratch copy or a long zero fill.
ldi r6,session
ldi r7,19
ld r0,[r6],device
test r0,r0
jz launch_internal
call drive_check
jmp launch_ok
launch_internal:
ld r0,[r6],volume
ld r1,[r12],MEDIA_GEN-MODEL
cmp r0,r1
jnz reject
launch_ok:
ldi r0,1
st r0,[r12],PROTECT-MODEL
ldi r0,0
ldi r1,0
st r0,[r12],TOKEN-MODEL
st r0,[r12],CHANNEL-MODEL
ldi r2,session
ldi r3,19
ldi r4,0x4616
st r4,[r2]
ld r4,[r2],volume
st r4,[r2],2
ld r4,[r2],device
st r4,[r2],boot_drive
ld r4,[r2],generation_hi
st r4,[r2],boot_hi
st r0,[r2],196
st r0,[r2],210
st r0,[r2],48
call clear_handlers
ld r4,[r2],56
st r4,[r2],58
ld r4,[r2],24
st r4,[r2],44
ldi r4,0xfc80
ldi r5,19
ldi r6,7
save_last:
ld r7,[r4]
st r7,[r2],8
inc r2
inc r2
inc r4
inc r4
dec r6
jnz save_last
pop r9
pop r8
ldi r4,0
ldi r5,17
ld r0,[r4],8
ld r1,[r4],10
ld r14,[r4],12
ld r15,[r4],14
jmpr [r0]
reject:
pop r9
pop r8
disk_error:
ldi r0,1
st r0,[r12],PROTECT-MODEL
ldi r0,0
st r0,[r12],TOKEN-MODEL
st r0,[r12],CHANNEL-MODEL
call disk_buzz
ld r0,[r12],MEDIA-MODEL
ldi r1,0
cmp r0,r1
jz absent
ldi r10,invalid&65535
jmp report
find_boot:
pop r9
pop r8
ldi r6,session
ldi r7,19
ldi r0,2
st r0,[r6],cwd
ldi r2,record&65535
ldi r3,240
ldi r4,name_copy
ldi r5,19
ldi r1,5
boot_name:
lpm r0,[r2]
st r0,[r4]
inc r2
inc r2
inc r4
inc r4
dec r1
jnz boot_name
ldi r10,name_copy
ldi r11,19
; The fallback must resolve the same medium as the fast path.
ld r0,[r6],volume
push r0
call mount_selected
pop r0
ld r1,[r6],volume
cmp r0,r1
jnz disk_error
jmp run_mounted
sector:
push r2
push r3
ldi r2,session
ldi r3,19
ld r1,[r2],26
ld r2,[r12],MEDIA_GEN-MODEL
cmp r1,r2
pop r3
pop r2
jnz return
st r0,[r12],LBA-MODEL
; DISKLOAD already holds the overlay token across the whole operation.
ld r0,[r12],TOKEN-MODEL
ldi r1,0
cmp r0,r1
ldi r0,1
jnz sector_start
ldi r0,0x1001
sector_start:
st r0,[r12],DISK-MODEL
poll:
ld r0,[r12],DISK_STATUS-MODEL
ldi r1,1
cmp r0,r1
jz poll
ldi r4,0
ldi r1,2
cmp r0,r1
ret
verify:
lpm r0,[r2]
ld r1,[r4]
cmp r0,r1
jnz return
inc r2
inc r2
inc r4
inc r4
dec r6
jnz verify
ret
super:
.string "FURYFS1"
.byte 0
.word 1,512,0,1,1,64,2,68
record:
.string "BOOT.EXE"
.word 0,0,0,3
header:
.string "FM16"
trailer: .word 0,32,0,0,0
banks: .word 0,16,32,48,50
payload_dma:
st r2,[r12],D2_DST-MODEL
st r3,[r12],D2_DST_H-MODEL
ldi r1,6
st r1,[r12],D2_STATUS-MODEL
st r0,[r12],D2_CTRL-MODEL
dma_poll:
ld r0,[r12],D2_STATUS-MODEL
dec r0
jz dma_poll
dec r0
jnz load_error
ret
read_payload:
st r2,[r12],TARGET-MODEL
st r3,[r12],TARGET_H-MODEL
st r1,[r12],SECTORS-MODEL
push r4
ldi r2,session
ldi r3,19
ld r1,[r2],56
test r1,r1
jnz named_extent
ldi r1,72
add r0,r1
call sector
jmp extent_done
named_extent:
call load_chain
extent_done:
pop r4
jnz load_error
ret
load_error:
ldi r14,65532
ldi r15,19
jmp reject
; DRAM banks 17..19 hold the header, FAT and live ROM stack.
capacities: .word 4,1,16,2,1
