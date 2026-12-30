; Descriptor bytes 0..31 belong to INT 3/11. Keep a separate hardware
; snapshot so idle frames never issue a sector read or depend on activity bits.
.equ presence,32
.equ gen_lo,34
.equ gen_hi,36
.equ kind,38
.equ probe_error,40
.equ medium_changed,42

watch_media:
ldi r6,volumes
ldi r7,16
ld r0,[r12],MEDIA-MODEL
ld r1,[r12],MEDIA_GEN-MODEL
ldi r2,0
ldi r3,1
call compare_media
ldi r4,L0_ID&65535
ldi r5,L0_ID>>16
watch_link:
ld r0,[r4]
ldi r1,8
cmp r0,r1
jnz other_card
ld r0,[r4],L0_FD_FLAGS-L0_ID
ldi r1,3
and r0,r1
ld r1,[r4],L0_FD_GEN_LO-L0_ID
ld r2,[r4],L0_FD_GEN_HI-L0_ID
ld r3,[r4],L0_FD_TYPE-L0_ID
jmp watch_next
other_card:
ldi r0,0
ldi r1,0
ldi r2,0
ldi r3,0
watch_next:
call compare_media
ldi r0,256
add r4,r0
ldi r0,end_volumes
cmp r6,r0
jnz watch_link
ret

compare_media:
push r4
ld r4,[r6],gen_lo
cmp r1,r4
jnz changed
ld r4,[r6],gen_hi
cmp r2,r4
jnz changed
ld r4,[r6],kind
cmp r3,r4
jnz changed
ld r4,[r6],presence
cmp r0,r4
jz compared
; Invalidate any stale Prefs feedback when system access changes.
push r5
ld r5,[r10],pref_source
cmp r6,r5
jnz access_changed
ldi r5,0
st r5,[r10],pref_status
access_changed:
pop r5
; Only the write-protect switch changed. Refresh the ROM descriptor
; without resetting this medium's open folders, clipboard or terminals.
xor r4,r0
push r1
ldi r1,2
cmp r4,r1
pop r1
jnz changed
st r0,[r6],presence
ldi r4,1
st r4,[r10],rescan
jmp compared
changed:
push r5
ld r5,[r10],pref_source
cmp r6,r5
jnz change_view
ldi r5,0
st r5,[r10],pref_source
st r5,[r10],pref_status
change_view:
pop r5
st r0,[r6],presence
st r1,[r6],gen_lo
st r2,[r6],gen_hi
st r3,[r6],kind
push r5
call invalidate_view
pop r5
ldi r4,1
st r4,[r6],medium_changed
st r4,[r10],rescan
compared:
ldi r4,64
add r6,r4
pop r4
ret

read_volumes:
ldi r6,volumes
ldi r7,16
ldi r8,icons
ldi r9,16
ldi r0,0
st r0,[r10],rescan
st r0,[r10],icon_count
; If the selected external medium disappeared, fall back to the internal slot.
ld r2,[r10],active
ldi r3,16
ld r0,[r2],presence
test r0,r0
jnz probe
st r6,[r10],active
probe:
ldi r0,volumes
cmp r6,r0
jz visible_drive
ld r0,[r6],presence
test r0,r0
jz advance_drive
visible_drive:
st r6,[r8]
inc r8
inc r8
ld r0,[r10],icon_count
inc r0
st r0,[r10],icon_count
mov r2,r6
ldi r0,volumes
sub r2,r0
ldi r0,6
shr r2,r0
mov r4,r6
ldi r5,16
ldi r0,11
int 3
st r0,[r6],probe_error
test r0,r0
jnz advance_drive
; An unrecognized HD header can produce an empty ROM descriptor.
ld r0,[r6],presence
test r0,r0
jz advance_drive
ld r0,[r6],2
ldi r1,4
test r0,r1
jnz advance_drive
ldi r0,3
st r0,[r6],probe_error
advance_drive:
ldi r0,64
add r6,r0
ldi r0,end_volumes
cmp r6,r0
jnz probe
; Older ROMs cannot identify the system disk. With an empty internal
; drive, start those desktops on the first installed medium.
ld r0,[r10],pref_source
test r0,r0
jnz scanned
ld r0,[r10],unpainted
ldi r1,2
cmp r0,r1
jnz scanned
ld r0,[r10],volumes+presence
test r0,r0
jnz scanned
ld r0,[r10],icon_count
cmp r0,r1
jl scanned
ld r0,[r10],icons+2
st r0,[r10],active
scanned:
call cancel_changed_files
call term_media
ldi r0,1
st r0,[r10],dirty
ret
