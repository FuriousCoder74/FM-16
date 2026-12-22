; Live preview at 22:0000, entire take at 24:0000. Audio in DRAM bank
; 17. No filesystem transactions during acquisition.
.equ mic,2
.equ count,4
.equ sound_len,6
.equ mode_key,8
.equ remain,10
.equ operation_io,12
.equ drop_base,14
.section DRAM
.word 0,1024,0,0,0,0,0,0
.org 0x100040
.string "PANEL.IMG\0"
.org 0x100050
.string "CLIP.FCL\0"
.org 0x100060
.string "SNAP00.FIM\0"
.org 0x100200
.word 0,0x314c,160,100,1,20,0,22050,10
.org 0x100400
.section PRAM
call panel
live:
call reset_lamps
; Warm the authorized audio source before Record, as CloverSampler does.
ldi r0,2
call find_port
jnz camera_only
st r0,[r6],10
st r6,[r10],mic
ldi r0,0x47da
ldi r1,97*640+24
call lamp
camera_only:
ldi r0,6
call find_port
jnz fail
ldi r0,1
st r0,[r6],12
st r0,[r6],10
ldi r0,2
st r0,[r6],12
ldi r0,0x47da
ldi r1,47*640+24
call lamp
ldi r0,0x0907
ldi r1,47*640+508
call lamp
ldi r0,0
st r0,[r10],mode_key
live_poll:
ld r0,[r6]
ldi r1,6
cmp r0,r1
jnz fail
ld r0,[r6],38
test r0,r0
jnz fail
ld r0,[r12],KEY-MODEL
ldi r1,27
cmp r0,r1
jz exit_app
ldi r1,76
cmp r0,r1
jz load_clip
ldi r1,82
cmp r0,r1
jz arm
ldi r1,32
cmp r0,r1
jnz check_frame
arm:
st r0,[r10],mode_key
check_frame:
ld r0,[r6],8
test r0,r0
jz live_poll
ld r0,[r10],mode_key
test r0,r0
jnz take
ldi r8,0
ldi r9,34
call capture_frame
jmp live_poll

take:
ld r0,[r6],50
st r0,[r10],drop_base
ldi r8,0
ldi r9,36
ldi r0,0
st r0,[r10],sound_len
ldi r0,1
st r0,[r10],count
ld r0,[r10],mode_key
ldi r1,32
cmp r0,r1
jz still
ldi r0,20
st r0,[r10],count
st r0,[r10],remain
push r6
ldi r0,2
call find_port
st r6,[r10],mic
ldi r1,1024
cmp r6,r1
jz no_sound
ldi r0,14
add r0,r6
st r0,[r12],D3_SRC-MODEL
st r7,[r12],D3_SRC_H-MODEL
ldi r0,0
st r0,[r12],D3_DST-MODEL
st r0,[r12],D3_LEN_H-MODEL
ldi r0,17
st r0,[r12],D3_DST_H-MODEL
ldi r0,44100
st r0,[r12],D3_LEN-MODEL
ldi r0,1
st r0,[r6],10
ldi r0,13
st r0,[r12],D3_CTRL-MODEL
ldi r0,0x67eb
ldi r1,97*640+24
call lamp
no_sound:
pop r6
ldi r0,0xf940
ldi r1,72*640+24
call lamp
record_loop:
call capture_frame
call advance_frame
ld r0,[r10],remain
dec r0
st r0,[r10],remain
jz finish_record
await_frame:
ld r0,[r12],KEY-MODEL
ldi r1,27
cmp r0,r1
jz cancel
ld r0,[r6]
ldi r1,6
cmp r0,r1
jnz cancel
ld r0,[r6],38
test r0,r0
jnz cancel
; A fixed-rate clip must never silently collapse a missing interval.
ld r0,[r6],50
ld r1,[r10],drop_base
cmp r0,r1
jnz cancel
ld r0,[r6],8
test r0,r0
jz await_frame
jmp record_loop
finish_record:
call stop_video
ld r4,[r10],mic
ldi r5,241
ldi r0,1024
cmp r4,r0
jz review
; Allow up to 15 display periods for the last tenth and host latency.
ldi r2,15
audio_tail:
ldi r0,128
st r0,[r12],ACK0-MODEL
wait 128
ld r0,[r12],D3_STATUS-MODEL
ldi r1,1
test r0,r1
jz audio_done
dec r2
jnz audio_tail
jmp audio_lost
audio_done:
ld r0,[r12],D3_ERR-MODEL
test r0,r0
jnz audio_lost
ld r0,[r4],8
ldi r1,32768
test r0,r1
jnz audio_lost
ldi r0,44100
st r0,[r10],sound_len
call stop_audio
jmp review
audio_lost:
call stop_audio
call fault_lamp
jmp review
cancel:
call stop_audio
ldi r0,0
st r0,[r10],count
jmp fail
still:
call capture_frame
review:
call stop_camera
ldi r0,0x67eb
ldi r1,47*640+508
call lamp
idle:
call key_press
ldi r1,27
cmp r0,r1
jz exit_app
ldi r1,86
cmp r0,r1
jz live
ldi r1,76
cmp r0,r1
jz load_clip
ld r1,[r10],count
test r1,r1
jz idle
ldi r1,80
cmp r0,r1
jz playback
ldi r1,83
cmp r0,r1
jz save_take
jmp idle
exit_app:
int 1
fail:
call stop_camera
call fault_lamp
jmp idle
stop_audio:
ldi r0,2
st r0,[r12],D3_CTRL-MODEL
ld r4,[r10],mic
ldi r5,241
ldi r1,1024
cmp r4,r1
jz audio_off
ld r1,[r4]
cmp r1,r0
jnz audio_off
ldi r0,0
st r0,[r4],10
audio_off:
ldi r0,0x0907
ldi r1,97*640+24
jmp lamp
stop_camera:
call stop_audio
stop_video:
ldi r0,6
call find_port
jnz inactive
ldi r0,1
st r0,[r6],12
inactive:
ldi r0,0x0907
ldi r1,47*640+24
call lamp
ldi r0,0x0907
ldi r1,72*640+24
jmp lamp

capture_frame:
mov r4,r8
mov r5,r9
ldi r0,32000
call read_card
jz show_frame
pop r0
jmp cancel
show_frame:
mov r2,r8
mov r3,r9
ldi r4,36*640+160
ldi r5,32
push r6
ldi r6,100
row_loop:
ldi r0,320
call copy_words
ldi r0,320
add r2,r0
jnc next_display
inc r3
next_display:
ldi r0,640
add r4,r0
jnc next_row
inc r5
next_row:
dec r6
jnz row_loop
pop r6
ret
advance_frame:
ldi r0,32000
add r8,r0
jnc advanced
inc r9
advanced:
ret

playback:
ld r0,[r10],sound_len
test r0,r0
jz silent
ldi r2,0
ldi r3,17
ldi r4,0
ldi r5,48
call copy_words
ldi r0,0
st r0,[r12],V0_START-MODEL
st r0,[r12],V0_START_H-MODEL
st r0,[r12],V0_END_H-MODEL
st r0,[r12],V0_FILTER-MODEL
st r0,[r12],V0_ATTACK-MODEL
st r0,[r12],V0_DECAY-MODEL
st r0,[r12],V0_RELEASE-MODEL
ldi r0,44100
st r0,[r12],V0_END-MODEL
ldi r0,4096
st r0,[r12],V0_RATE-MODEL
ldi r0,2047
st r0,[r12],V0_SUSTAIN-MODEL
ldi r0,128
st r0,[r12],V0_PAN-MODEL
ldi r0,255
st r0,[r12],MASTER-MODEL
ldi r0,5
st r0,[r12],V0_GATE-MODEL
silent:
ldi r8,0
ldi r9,36
ld r6,[r10],count
play_frame:
call show_frame
call advance_frame
ldi r2,6
delay:
ldi r0,128
st r0,[r12],ACK0-MODEL
wait 128
dec r2
jnz delay
dec r6
jnz play_frame
jmp idle

load_clip:
call stop_camera
ldi r0,1
jmp clip_io
save_take:
ld r0,[r10],count
dec r0
jz save_photo
ldi r0,2
clip_io:
st r0,[r10],operation_io
call reset_lamps
ldi r8,684612&65535
ldi r9,684612>>16
call open_slot
jnz io_failed
ld r0,[r10],operation_io
dec r0
jz load_header
call invalidate
jnz io_failed
jmp start_transfer
load_header:
ldi r2,stage_buf
ldi r3,16
ldi r4,512
ldi r0,1
int 3
test r0,r0
jnz io_failed
ld r0,[r10],stage_buf
ldi r1,0x4346
cmp r0,r1
jnz io_failed
ld r0,[r10],stage_buf+2
ldi r1,0x314c
cmp r0,r1
jnz io_failed
ld r0,[r10],stage_buf+4
ldi r1,160
cmp r0,r1
jnz io_failed
ld r0,[r10],stage_buf+6
ldi r1,100
cmp r0,r1
jnz io_failed
ld r0,[r10],stage_buf+8
dec r0
jnz io_failed
ld r0,[r10],stage_buf+10
ldi r1,20
cmp r0,r1
jnz io_failed
ld r0,[r10],stage_buf+14
ldi r1,22050
cmp r0,r1
jnz io_failed
ld r0,[r10],stage_buf+16
ldi r1,10
cmp r0,r1
jnz io_failed
ld r0,[r10],stage_buf+12
test r0,r0
jz valid_audio
ldi r1,44100
cmp r0,r1
jnz io_failed
valid_audio:
st r0,[r10],sound_len
ldi r0,0
st r0,[r10],count
start_transfer:
ldi r8,0
ldi r9,36
ldi r6,20
transfer_frames:
ldi r7,32000
call transfer_block
jnz io_failed
call advance_frame
dec r6
jnz transfer_frames
ld r7,[r10],sound_len
test r7,r7
jnz transfer_audio
; A silent replacement must not leave a previous microphone track in
; the unused tail of the exported slot. Clear through normal guest I/O.
ld r0,[r10],operation_io
dec r0
jz loaded
ldi r2,stage_buf
ldi r3,16
ldi r0,0
ldi r1,22050
zero_tail:
st r0,[r2]
inc r2
inc r2
dec r1
jnz zero_tail
ldi r7,44100
ldi r0,2
call disk_block
jnz io_failed
jmp transferred
transfer_audio:
ldi r8,0
ldi r9,17
call transfer_block
jnz io_failed
transferred:
ld r0,[r10],operation_io
dec r0
jz loaded
ldi r0,0x314c
st r0,[r10],header+2
ldi r0,20
st r0,[r10],header+10
ld r0,[r10],sound_len
st r0,[r10],header+12
ldi r0,0x4346
jmp publish
loaded:
call close_file
ldi r0,20
st r0,[r10],count
jmp playback

; Always create a fresh SNAP00..99 resource.
save_photo:
call reset_lamps
ld r0,[r12],MEDIA_GEN-MODEL
ld r1,[r10],generation
cmp r0,r1
jnz io_failed
ldi r6,0
photo_name:
mov r0,r6
mov r1,r6
ldi r2,10
div r0,r2
mod r1,r2
ldi r2,48
add r0,r2
add r1,r2
stb r0,[r10],100
stb r1,[r10],101
ldi r0,0
ldi r2,96
ldi r3,16
int 3
test r0,r0
jnz create_photo
call close_file
inc r6
ldi r0,100
cmp r6,r0
jl photo_name
jmp io_failed
create_photo:
ldi r0,7
ldi r2,96
ldi r3,16
ldi r4,32512
int 3
test r0,r0
jnz io_failed
call invalidate
jnz io_failed
ldi r0,2
st r0,[r10],operation_io
ldi r8,0
ldi r9,36
ldi r7,32000
call transfer_block
jnz io_failed
ldi r0,0x314d
st r0,[r10],header+2
ldi r0,1
st r0,[r10],header+10
ldi r0,0
st r0,[r10],header+12
ldi r0,0x4946
publish:
call commit_header
jnz io_failed
call close_file
jnz io_failed
call saved_lamp
jmp idle
io_failed:
call close_file
jmp fail

; R8:R9 capture memory, R7 length. Always stage INT 3 through bank 16.
transfer_block:
ld r0,[r10],operation_io
dec r0
jz read_block
mov r2,r8
mov r3,r9
ldi r4,stage_buf
ldi r5,16
mov r0,r7
call copy_words
jnz block_end
ldi r0,2
jmp disk_block
read_block:
ldi r0,1
call disk_block
jnz block_end
ldi r2,stage_buf
ldi r3,16
mov r4,r8
mov r5,r9
mov r0,r7
jmp copy_words
disk_block:
ldi r2,stage_buf
ldi r3,16
mov r4,r7
int 3
test r0,r0
block_end:
ret
.include "image.inc"
.include "common.inc"
