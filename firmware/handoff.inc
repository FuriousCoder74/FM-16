; Versioned INT 5 application launch. The state machine lives between the monitor's cue
; workspace and stack, outside all executable preload regions. Offsets
; relative to session. A record is the first 24 bytes of a directory row.
.equ phase,0xfe40-0xfd00
.equ eligible,phase+2
.equ candidate,phase+4
.equ home,phase+28
.equ launch_target,phase+58

handoff_reset:
call handoff_clear
st r0,[r2],eligible
jmp chime
handoff_clear:
ldi r2,session
ldi r3,19
ldi r0,0
st r0,[r2],phase
ldi r10,prompt&65535
ret

; Preserve the last successful caller even when a later load fails.
handoff_candidate:
push r4
push r5
ldi r2,session+candidate
ldi r3,19
ldi r1,12
call result_word
pop r5
pop r4
jmp fs_chain

; R2:R3 = session. Only a named load of root BOOT.EXE may host a child.
; FuryDesk is larger than the flat v1 fast path.
handoff_commit:
ld r4,[r2],phase
dec r4
jnz new_host
ldi r4,2
st r4,[r2],phase
jmp startup_commit
new_host:
st r0,[r2],eligible
ld r4,[r2],load_kind
test r4,r4
jz startup_commit
ld r4,[r2],cwd
ldi r5,2
cmp r4,r5
jnz startup_commit
push r2
ldi r2,record&65535
ldi r3,240
ldi r4,session+candidate
ldi r5,19
ldi r6,6
call verify
pop r2
ldi r3,19
ldi r0,0
ldi r1,0
jnz startup_commit
ldi r4,1
st r4,[r2],eligible
ldi r4,session+candidate
ldi r5,19
ldi r2,session+home+6
ldi r1,12
call result_word
ldi r2,session
ldi r1,0
ldi r0,0
jmp startup_commit

; R0 = signature, R1 = selector. Unknown calls retain stock behavior.
handoff:
push r1
push r2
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
ldi r4,0xfde5
cmp r0,r4
jnz unsupported_launch
coreid r0
test r0,r0
jnz unsupported_launch
ldi r6,session
ldi r7,19
ld r0,[r6],phase
test r0,r0
jnz unsupported_launch
ld r0,[r6],eligible
dec r0
jnz unsupported_launch
test r1,r1
jnz launch_request
ld r0,[r6],boot_drive
ldi r1,8
shr r0,r1
ldi r1,0xd610
add r0,r1
jmp launch_iret
launch_request:
dec r1
jnz unsupported_launch
ldi r12,0
ldi r13,242
ld r0,[r6],handle
ld r1,[r6],pending_read
or r0,r1
ld r1,[r6],service
or r0,r1
ld r1,[r12],CORE_STATUS-MODEL
or r0,r1
jnz launch_busy
ld r0,[r12],D0_STATUS-MODEL
ld r1,[r12],D1_STATUS-MODEL
or r0,r1
ld r1,[r12],D2_STATUS-MODEL
or r0,r1
ld r1,[r12],D3_STATUS-MODEL
or r0,r1
ld r1,[r12],DISK_STATUS-MODEL
or r0,r1
ldi r1,1
test r0,r1
jnz launch_busy
ldi r4,0
ldi r5,241
check_active:
ld r0,[r4]
ldi r1,8
cmp r0,r1
jnz next_active
ld r0,[r4],L0_FD_FLAGS-L0_ID
ldi r1,4
test r0,r1
jnz launch_busy
next_active:
ldi r1,256
add r4,r1
ldi r1,1024
cmp r4,r1
jnz check_active

; Bank 16, aligned, 160 bytes. Version, physical ID, two generation
; words, a 24-byte identity and a bounded NUL-terminated absolute path.
ldi r0,16
cmp r3,r0
jnz launch_invalid
ldi r0,0xff60
cmp r0,r2
jnc launch_invalid
ldi r0,1
test r2,r0
jnz launch_invalid
ld r1,[r2]
cmp r1,r0
jnz launch_invalid
mov r4,r2
inc r4
inc r4
mov r5,r3
ldi r2,session+launch_target
ldi r3,19
ldi r1,15
call result_word
ld r0,[r6],launch_target
ldi r1,5
cmp r0,r1
jc launch_invalid
ldi r1,8
shl r0,r1
st r0,[r6],launch_target
mov r2,r4
mov r3,r5
ldi r10,path_buf
ldi r11,18
ldi r8,128
launch_path:
ldb r0,[r2]
stb r0,[r10]
test r0,r0
jz launch_prefix
ldi r1,33
cmp r0,r1
jl launch_invalid
ldi r1,126
cmp r0,r1
jg launch_invalid
inc r2
inc r10
dec r8
jnz launch_path
jmp launch_invalid
launch_prefix:
ldi r10,path_buf
call physical_lookup
ld r1,[r6],launch_target
cmp r0,r1
jnz launch_invalid
ldb r0,[r2]
ldi r1,58
cmp r0,r1
jnz launch_invalid
ldb r0,[r2],1
ldi r1,47
cmp r0,r1
jnz launch_invalid
inc r2
inc r2
ldi r8,0
launch_component:
ldb r0,[r2]
test r0,r0
jz launch_end
ldi r1,58
cmp r0,r1
jz launch_invalid
ldi r1,92
cmp r0,r1
jz launch_invalid
ldi r1,47
cmp r0,r1
jnz launch_byte
call launch_part
jnz launch_invalid
ldi r8,0
jmp next_byte
launch_byte:
inc r8
ldi r1,13
cmp r8,r1
jc launch_invalid
next_byte:
inc r2
jmp launch_component
launch_end:
call launch_part
jnz launch_invalid
ld r0,[r6],boot_drive
st r0,[r6],home
ld r0,[r6],2
st r0,[r6],home+2
ld r0,[r6],boot_hi
st r0,[r6],home+4
ldi r2,session+home
ldi r3,19
call check_insertion
jnz launch_changed
ldi r2,session+launch_target
call check_insertion
jnz launch_changed
; Takeover. No IRET past here. Existing exit code discards the stack,
; drains video, restores the console and stops interrupts.
ldi r0,1
st r0,[r6],phase
ldi r9,0
jmp exit_primary

; Require canonical physical paths, without empty, dot or parent parts.
launch_part:
test r8,r8
jz insertion_missing
ldi r0,2
cmp r8,r0
jg launch_part_ok
ldi r0,46
ldb r1,[r2],-1
cmp r1,r0
jnz launch_part_ok
ldi r1,1
cmp r8,r1
jz insertion_missing
ldb r1,[r2],-2
cmp r1,r0
jz insertion_missing
launch_part_ok:
cmp r0,r0
ret

check_insertion:
ld r4,[r2]
test r4,r4
jnz check_external
ld r0,[r12],MEDIA-MODEL
test r0,r0
jz insertion_missing
ld r0,[r12],MEDIA_GEN-MODEL
ldi r1,0
jmp compare_insertion
check_external:
ldi r5,256
sub r4,r5
ldi r5,241
ld r0,[r4]
ldi r1,8
cmp r0,r1
jnz return
ld r0,[r4],L0_FD_FLAGS-L0_ID
ldi r1,1
test r0,r1
jz insertion_missing
ld r0,[r4],L0_FD_GEN_LO-L0_ID
ld r1,[r4],L0_FD_GEN_HI-L0_ID
compare_insertion:
ld r4,[r2],2
cmp r0,r4
jnz return
ld r4,[r2],4
cmp r1,r4
ret
insertion_missing:
ldi r0,1
test r0,r0
ret
launch_changed:
ldi r0,3
jmp launch_iret
unsupported_launch:
ldi r0,65535
jmp launch_iret
launch_busy:
ldi r0,2
jmp launch_iret
launch_invalid:
ldi r0,1
launch_iret:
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
pop r2
pop r1
iret

; Reload only on a normal Core 0 exit. Clear the return BEFORE mounting.
handoff_exit:
ldi r6,session
ldi r7,19
ld r0,[r6],phase
test r0,r0
ldi r10,prompt&65535
jz return
ldi r14,0
ldi r15,20
; Skip the READY text but still acknowledge stale completion edges.
ldi r1,6
st r1,[r12],D0_STATUS-MODEL
st r1,[r12],D1_STATUS-MODEL
st r1,[r12],D2_STATUS-MODEL
st r1,[r12],D3_STATUS-MODEL
ldi r1,65535
st r1,[r12],ACK0-MODEL
st r1,[r12],ACK1-MODEL
ldi r1,0
st r1,[r6],alias_root
dec r0
jnz reload_host
ldi r10,path_buf
ldi r11,18
call fs_open
ldi r2,session+launch_target
jmp verify_launch
reload_host:
st r1,[r6],phase
dec r0
jnz no_program
ld r0,[r6],home
st r0,[r6],device
call set_boot_name
call mount_selected
ldi r2,session+home
verify_launch:
ldi r3,19
ld r0,[r6],device
ld r1,[r2]
cmp r0,r1
jnz no_program
ld r0,[r6],volume
ld r1,[r2],2
cmp r0,r1
jnz no_program
ld r0,[r6],generation_hi
ld r1,[r2],4
cmp r0,r1
jnz no_program
push r2
call fs_require
pop r2
ldi r3,19
ldi r1,12
match_launch:
ld r0,[r2],6
ld r5,[r4]
cmp r0,r5
jnz no_program
ldi r5,18
inc r2
inc r2
inc r4
inc r4
dec r1
jnz match_launch
ld r4,[r6],slot
jmp run_entry
handoff_end:
