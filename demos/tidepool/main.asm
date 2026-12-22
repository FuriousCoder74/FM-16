; Tidepool. All assets use standard ROM boot segments or contiguous disk resources.
.section PRAM
ldi r12,0
ldi r13,MODEL>>16
ldi r0,0
st r0,[r12],CURSOR-MODEL
; The first two files after BOOT.EXE are GLOW.LUT and SUNSET.IMG.
ldi r0,200
ldi r1,128
ldi r2,50
call stream
ldi r0,328
ldi r1,125
ldi r2,33
call stream
; Combine into the offscreen 320 x 200 framebuffer, then reveal it.
ldi r0,commands&65535
st r0,[r12],LIST-MODEL
ldi r0,12
st r0,[r12],WORDS-MODEL
ldi r0,1
st r0,[r12],SUBMIT-MODEL
busy:
ld r1,[r12],GPU-MODEL
cmp r1,r0
jz busy
ldi r0,2
cmp r1,r0
jnz failed
ldi r0,0
st r0,[r12],PAL-MODEL
ldi r2,palette
ldi r3,0
ldi r4,256
color_loop:
lpm r0,[r2]
st r0,[r12],COLOR-MODEL
inc r2
inc r2
dec r4
jnz color_loop
ldi r0,wave_table&65535
st r0,[r12],TILES-MODEL
ldi r0,1
st r0,[r12],MODE-MODEL
st r0,[r12],FRONT_H-MODEL
st r0,[r12],SPRITE_COUNT-MODEL
st r0,[r12],TILE_COUNT-MODEL
; Preserve the ROM fanfare through its release before reusing ARAM.
wait_score:
ld r1,[r12],SAMPLES_H-MODEL
ldi r0,0
cmp r1,r0
jnz score_ready
ld r1,[r12],SAMPLES-MODEL
ldi r0,50715
cmp r1,r0
jnc wait_score
score_ready:
ldi r0,16
st r0,[r12],D3_SRC_H-MODEL
ldi r0,48
st r0,[r12],D3_DST_H-MODEL
ldi r0,audio_end-audio
st r0,[r12],D3_LEN-MODEL
ldi r0,64
st r0,[r12],ACK0-MODEL
ldi r0,5
st r0,[r12],D3_CTRL-MODEL
wait 64
ld r0,[r12],D3_ERR-MODEL
ldi r1,0
cmp r0,r1
jnz failed
ldi r0,2047
st r0,[r12],V0_SUSTAIN-MODEL
ldi r0,0
st r0,[r12],V0_FILTER-MODEL
st r0,[r12],V0_ATTACK-MODEL
ldi r0,255
st r0,[r12],MASTER-MODEL
ldi r2,lead_patch
ldi r3,0
ldi r4,V1_FREQ_A&65535
ldi r5,V1_FREQ_A>>16
ldi r6,(V1_CRUSH-V1_FREQ_A)//2+1
load_patch:
lpm r0,[r2]
st r0,[r4]
inc r2
inc r2
inc r4
inc r4
dec r6
jnz load_patch
ldi r0,pcm_end-audio
st r0,[r12],V0_END-MODEL
st r0,[r12],SEQ-MODEL
ldi r0,4096
st r0,[r12],V0_RATE-MODEL
ldi r0,5
st r0,[r12],V0_GATE-MODEL
ldi r0,1
st r0,[r12],PLAY-MODEL
; Animate a sprite and the wave scroll with a 32-byte descriptor DMA per frame.
ldi r4,descriptors&65535
ldi r5,descriptors>>16
st r4,[r12],D2_SRC-MODEL
st r5,[r12],D2_SRC_H-MODEL
ldi r0,32
st r0,[r12],D2_DST_H-MODEL
st r0,[r12],D2_LEN-MODEL
ldi r0,0
st r0,[r12],D2_DST-MODEL
st r0,[r12],D2_LEN_H-MODEL
; Core 1 cannot touch the buffer until Core 0 sends the first input word.
ldi r0,simulation&65535
st r0,[r12],BOOT_PC-MODEL
ldi r0,simulation>>16
st r0,[r12],PC_H-MODEL
ldi r0,0
st r0,[r12],BOOT_SP-MODEL
ldi r0,19
st r0,[r12],SP_H-MODEL
ldi r0,1
st r0,[r12],CORE_CTL-MODEL
ldi r6,0
ldi r7,0x600d
frame:
ldi r0,128
st r0,[r12],ACK0-MODEL
wait 128
; Drain key events while polling held state. Combine keys with the physical joystick.
drain:
ld r0,[r12],KEY-MODEL
ldi r1,0
cmp r0,r1
jnz drain
ld r1,[r12],JOY-MODEL
ldi r0,65
st r0,[r12],KEY_INDEX-MODEL
ld r2,[r12],KEY_DOWN-MODEL
ldi r0,336
st r0,[r12],KEY_INDEX-MODEL
ld r3,[r12],KEY_DOWN-MODEL
or r2,r3
jz check_d
ldi r0,4
or r1,r0
check_d:
ldi r0,68
st r0,[r12],KEY_INDEX-MODEL
ld r2,[r12],KEY_DOWN-MODEL
ldi r0,335
st r0,[r12],KEY_INDEX-MODEL
ld r3,[r12],KEY_DOWN-MODEL
or r2,r3
jz input_ready
ldi r0,8
or r1,r0
input_ready:

; One outstanding request. Core 1 owns the DRAM descriptors until it replies.
send r1
recv r2
inc r6
cmp r2,r6
jnz failed
ldi r0,32
st r0,[r12],ACK0-MODEL
ldi r0,5
st r0,[r12],D2_CTRL-MODEL
wait 32
ld r0,[r12],D2_ERR-MODEL
ld r1,[r12],VIDEO_ERR-MODEL
or r0,r1
ld r1,[r12],SOUND_ERR-MODEL
or r0,r1
jnz failed
jmp frame
; Core 1 publishes only after the last store. The next request follows DMA completion.
simulation:
ldi r4,descriptors&65535
ldi r5,descriptors>>16
ldi r6,0
next_input:
recv r1
ld r2,[r4],2
ldi r0,4
test r0,r1
jz right
ldi r0,0
cmp r2,r0
jz right
dec r2
right:
ldi r0,8
test r0,r1
jz moved
ldi r0,288
cmp r2,r0
jge moved
inc r2
moved:
st r2,[r4],2
inc r6
mov r1,r6
ldi r0,2
shr r1,r0
ldi r0,15
and r1,r0
st r1,[r4],18
ldi r0,8
cmp r1,r0
jl rising
ldi r0,15
sub r0,r1
mov r1,r0
rising:
ldi r0,1
shr r1,r0
ldi r0,114
add r1,r0
st r1,[r4],4
send r6
jmp next_input

stream:
st r0,[r12],LBA-MODEL
st r1,[r12],SECTORS-MODEL
st r2,[r12],TARGET_H-MODEL
ldi r0,0
st r0,[r12],TARGET-MODEL
ldi r0,1
st r0,[r12],CHANNEL-MODEL
ldi r1,512
st r1,[r12],ACK0-MODEL
st r0,[r12],DISK-MODEL
wait 512
ld r0,[r12],DISK_STATUS-MODEL
ldi r1,2
cmp r0,r1
jnz failed
ret
failed:
ldi r7,0xdead
halt
lead_patch:
.incbin "lead.patch"
palette:
.incbin "sea.pal"
.section DRAM
audio:
.incbin "pluck.pcm"
pcm_end:
.incbin "tide.seq"
audio_end:
descriptors:
.incbin "boat.sprite"
.word 1,0,-184,waves&65535,0,foam&65535,0,0x012a
.section VRAM
.org 0x200010
wave_table:
.org 0x200020
commands:
.word 3,10,105*320+175,1,64,32,320,glow&65535,0,64,0,2
glow:
.incbin "glow.img"
boat:
.incbin "boat.art"
waves:
.incbin "waves.map"
foam:
.incbin "foam.tiles"
