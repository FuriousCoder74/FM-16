; Omitted devices and non-UI state are never copied into the snapshot.
save_undo:
call snapshot
ldi r2,staging
ldi r3,16
ldi r4,0
ldi r5,42
ldi r6,32768
call copy
ldi r0,1
st r0,[r10],undo_valid
jmp result
restore_undo:
ld r0,[r10],undo_valid
test r0,r0
jz failed
ldi r0,0
st r0,[r10],undo_valid
ldi r2,0
ldi r3,42
ldi r4,staging
ldi r5,16
ldi r6,32768
call copy
jmp resume_snapshot
save_game:
call snapshot
call sum_slot
neg r0
st r0,[r2],checksum
ldi r0,save_prompt
call ask_slot
jz failed
ldi r4,2
call slot_io
jnz failed
ldi r0,1
jmp result
restore_game:
ldi r0,restore_prompt
call ask_slot
jz failed
ldi r4,1
call slot_io
jnz failed
call sum_slot
test r0,r0
jnz failed
ld r0,[r2],magic
ldi r1,0xbf86
cmp r0,r1
jnz failed
ldi r0,0
st r0,[r10],undo_valid
resume_snapshot:
ldi r2,staging
ldi r3,16
ld r0,[r2],magic
ldi r1,0xbf86
cmp r0,r1
jnz failed
ldi r4,0
ldi r5,16
ldi r6,8192
call copy
ldi r2,staging+8192
ldi r3,16
ldi r4,0
ldi r5,17
ldi r6,24576
call copy
ld r8,[r10],saved_lo
ld r9,[r10],saved_hi
ldi r0,0
st r0,[r10],lines_out
st r0,[r10],pending
st r0,[r10],col
st r0,[r10],win
ld r0,[r10],split
st r0,[r10],row
call clear_all
ldi r0,2
jmp result
failed:
ldi r0,0
jmp result
; Sum 16,384 little-endian words including the check word. Empty
; slots sum to zero too, so always check the story signature.
sum_slot:
ldi r2,staging
ldi r3,16
ldi r0,0
sum_word:
ld r1,[r2]
add r0,r1
inc r2
inc r2
jnz sum_word
ldi r2,staging
ret
snapshot:
ldi r0,0
st r0,[r10],checksum
st r8,[r10],saved_lo
st r9,[r10],saved_hi
ldi r0,0xbf86
st r0,[r10],magic
ldi r2,0
ldi r3,16
ldi r4,staging
ldi r5,16
ldi r6,8192
call copy
ldi r2,0
ldi r3,17
ldi r4,staging+8192
ldi r5,16
ldi r6,24576
copy:
ldi r7,0
ldi r0,4
int 4
ret
ask_slot:
call message
call flush
call get_key
ldi r1,49
sub r0,r1
ldi r1,4
cmp r0,r1
jc cancel_slot
st r0,[r10],slot
ldi r0,13
call emit
ldi r0,1
test r0,r0
ret
cancel_slot:
ldi r0,0
test r0,r0
ret
slot_io:
ld r0,[r10],slot
ldi r1,64
mul r0,r1
ldi r2,488
add r0,r2
ldi r2,staging
ldi r3,16
jmp disk_io

; Stream 3 tables nest up to sixteen levels. The transcript uses
; a sector buffer outside the state image and is flushed at prompts.
output_stream:
ldi r1,3
cmp r0,r1
jz push_output
ldi r1,-3
cmp r0,r1
jz pop_output
ldi r1,1
cmp r0,r1
jz enable
ldi r1,-1
cmp r0,r1
jz disable
ldi r2,0
ldi r3,17
ldb r4,[r2],17
ldi r1,2
cmp r0,r1
jz transcript_on
ldi r1,-2
cmp r0,r1
jnz next_inst
ldi r1,65534
and r4,r1
stb r4,[r2],17
call persist
jmp next_inst
transcript_on:
ld r0,[r12],MEDIA-MODEL
ldi r1,3
cmp r0,r1
jnz next_inst
ldi r0,1
or r4,r0
stb r4,[r2],17
jmp next_inst
enable:
ldi r0,0
st r0,[r10],muted
jmp next_inst
disable:
ldi r0,1
st r0,[r10],muted
jmp next_inst
push_output:
ld r2,[r10],stream
test r2,r2
jnz nest
ldi r2,94
nest:
inc r2
inc r2
ldi r1,128
cmp r2,r1
jc invalid
st r2,[r10],stream
ld r0,[r10],2
ldi r3,16
st r0,[r2]
ldi r1,0
call putw
jmp next_inst
pop_output:
ld r2,[r10],stream
ldi r1,96
cmp r2,r1
jz end_nest
dec r2
dec r2
st r2,[r10],stream
jmp next_inst
end_nest:
ldi r0,0
st r0,[r10],stream
jmp next_inst
script_char:
ldi r2,0
ldi r3,17
ldb r0,[r2],17
ldi r1,1
test r0,r1
jz script_ret
ld r0,[r10],win
test r0,r0
jnz script_ret
ld r2,[r10],script_size
ldi r1,65535
cmp r2,r1
jz script_ret
ldi r1,511
and r2,r1
ldi r3,16
test r2,r2
jnz script_put
ldi r4,256
ldi r0,0
script_clear:
st r0,[r2],8704
inc r2
inc r2
dec r4
jnz script_clear
ldi r2,0
script_put:
ldi r0,13
cmp r6,r0
jnz script_store
ldi r6,10
script_store:
stb r6,[r2],8704
ld r0,[r10],script_size
inc r0
st r0,[r10],script_size
ldi r1,511
test r0,r1
jnz script_ret
persist:
ld r0,[r10],script_size
test r0,r0
jz script_ret
dec r0
ldi r1,9
shr r0,r1
ldi r1,744
add r0,r1
ldi r1,1
ldi r2,8704
ldi r3,16
ldi r4,2
jmp disk_io
script_ret:
ret
save_prompt: .string "Save to slot 1-4 (replaces slot, other key cancels): \0"
restore_prompt: .string "Restore from slot 1-4 (other key cancels): \0"
