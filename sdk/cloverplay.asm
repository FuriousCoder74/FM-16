; Standalone preview disk. One raw file at LBA 200, loaded after the startup chime.
; The builder supplies PREVIEW_SECTORS, PREVIEW_LENGTH and PREVIEW_PCM.
.section PRAM
ldi r12,0
ldi r13,MODEL>>16
release_done:
ld r0,[r12],SAMPLES-MODEL
ldi r1,50715
cmp r0,r1
jnc release_done
ldi r0,200
st r0,[r12],LBA-MODEL
ldi r0,PREVIEW_SECTORS
st r0,[r12],SECTORS-MODEL
ldi r0,0
st r0,[r12],TARGET-MODEL
ldi r0,48
st r0,[r12],TARGET_H-MODEL
ldi r0,512
st r0,[r12],ACK0-MODEL
ldi r0,1
st r0,[r12],CHANNEL-MODEL
st r0,[r12],DISK-MODEL
wait 512
ld r0,[r12],DISK_STATUS-MODEL
ldi r1,2
cmp r0,r1
jnz failed
ldi r0,255
st r0,[r12],MASTER-MODEL
ldi r4,V0_FREQ_A&65535
ldi r5,V0_FREQ_A>>16
ldi r7,4
ldi r2,settings
ldi r3,0
next_voice:
ldi r6,(V0_CRUSH-V0_FREQ_A)//2+1
next_field:
lpm r0,[r2]
st r0,[r4]
inc r2
inc r2
inc r4
inc r4
dec r6
jnz next_field
ldi r0,V1_FREQ_A-V0_CRUSH-2
add r4,r0
dec r7
jnz next_voice
; R2 now points to the four extension tables. Original 38-byte patches
; are followed by zero extensions, preserving the existing register layout.
ldi r4,V0_FX&65535
ldi r7,4
extra_voice:
ldi r6,4
extra_word:
lpm r0,[r2]
st r0,[r4]
inc r2
inc r2
inc r4
inc r4
dec r6
jnz extra_word
ldi r0,V1_FX-V0_FX_BASE-2
add r4,r0
dec r7
jnz extra_voice
; Auto-increment inside one voice, then select the next voice.
ldi r4,0
ldi r7,4
indexed_voice:
st r4,[r12],X_INDEX-MODEL
ldi r6,18
indexed_word:
lpm r0,[r2]
st r0,[r12],X_DATA-MODEL
inc r2
inc r2
dec r6
jnz indexed_word
; The four startup instruments are also available to program-change events.
ldi r0,4
sub r0,r7
st r0,[r12],PROGRAM_ID-MODEL
ldi r1,4
add r0,r1
st r0,[r12],PROGRAM_CMD-MODEL
ldi r0,256
add r4,r0
dec r7
jnz indexed_voice
ldi r0,0
st r0,[r12],SEQ-MODEL
st r0,[r12],SEQ_H-MODEL
ldi r0,PREVIEW_PCM
cmp r0,r3
jz ready
ldi r0,PREVIEW_LENGTH&65535
st r0,[r12],V0_END-MODEL
ldi r0,PREVIEW_LENGTH>>16
st r0,[r12],V0_END_H-MODEL
ready:
; All transfers must finish before this sample boundary.
ld r0,[r12],SAMPLES_H-MODEL
cmp r0,r3
jnz failed
ldi r1,PREVIEW_START
ld r0,[r12],SAMPLES-MODEL
cmp r0,r1
jc failed
start_wait:
ld r0,[r12],SAMPLES-MODEL
cmp r0,r1
jnc start_wait
ldi r0,PREVIEW_PCM
cmp r0,r3
jz play_score
ldi r0,5
st r0,[r12],V0_GATE-MODEL
jmp started
play_score:
ldi r0,1
st r0,[r12],PLAY-MODEL
started:
ldi r7,0x600d
halt
failed:
ldi r7,0xdead
halt
settings:
.incbin "voice.patch"
.incbin "extras.bin"
.incbin "indexed.bin"
