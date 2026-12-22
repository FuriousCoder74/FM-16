; CloverSampler. Stage the new take in DRAM bank 17. Only a complete
; recording replaces ARAM. Bank 18 holds the waveform raster.
; DRAM state. Marks are relative to the unmodified take in ARAM.
.equ frames,4
.equ mark_in,6
.equ mark_out,8
.equ muted,10
.equ meter,12
.equ clipped,14
.equ silence,16
; A take is shorter than one 16-bit sample clock wrap.
.equ started,18
.equ naming,20
.equ name_length,22
.equ filename,1088
.equ pcm_buffer,2048
.equ head_table,544
.equ step_size,252
.section DRAM
.word 0,0,0,0
; Key debounce occupies bytes 32..543. Two transparent Prism sprites
; share one 8x64 bitmap in the VRAM bank following the panel.
.org 0x100220
.word 0x61,58,104,32,4,0,0,0
.word 0x41,58,168,32,4,0,0,0
.org 0x100440
.section PRAM
ldi r12,0
ldi r13,MODEL>>16
ldi r6,0
ldi r7,16
ldi r0,0
st r0,[r6],naming
ldi r0,288
ldi r1,500
ldi r2,32
ldi r3,1
call disk_io
jnz failed
ldi r0,0
st r0,[r12],PAL-MODEL
ldi r2,palette
ldi r3,0
ldi r4,7
colors:
lpm r0,[r2]
st r0,[r12],COLOR-MODEL
inc r2
inc r2
dec r4
jnz colors
ldi r2,head_table+32
ldi r3,16
ldi r1,64
ldi r0,0x0303
ldi r4,8
head_bitmap:
st r0,[r2]
add r2,r4
dec r1
jnz head_bitmap
ldi r0,0
st r0,[r12],SPRITE_COUNT-MODEL
st r0,[r12],SPRITES-MODEL
ldi r0,4
st r0,[r12],SPRITES_H-MODEL
ldi r2,544
call upload_head
; TAKE.LEN is a little-endian frame count in its own cluster.
ldi r0,788
ldi r1,1
ldi r2,18
ldi r3,1
call disk_io
jnz failed
ldi r2,0
ldi r3,18
ld r0,[r2]
ldi r1,0
cmp r0,r1
jz failed
ldi r1,44100
cmp r1,r0
jnc failed
st r0,[r6],frames
ldi r1,1
and r0,r1
jnz failed
quiet:
ld r0,[r12],SAMPLES-MODEL
ldi r1,50715
cmp r0,r1
jnc quiet
ldi r0,200
ldi r1,87
ldi r2,17
ldi r3,1
call disk_io
jnz failed
call commit_take
ldi r10,ready_text
call message
idle:
ldi r0,1152
st r0,[r12],ACK0-MODEL
wait 1152
call monitor
call track_playback
ld r0,[r12],KEY-MODEL
ldi r1,0
cmp r0,r1
jz idle
jl released
ld r1,[r6],naming
test r1,r1
jnz name_key
; Prevent keyboard repeat from overwriting a completed take.
ldi r1,81
cmp r0,r1
jz earlier_in
ldi r1,87
cmp r0,r1
jz later_in
ldi r1,65
cmp r0,r1
jz earlier_out
ldi r1,68
cmp r0,r1
jz later_out
mov r2,r0
ldi r3,16
ldb r4,[r2],32
ldi r1,0
cmp r4,r1
jnz idle
ldi r4,1
stb r4,[r2],32
ldi r1,325
cmp r0,r1
jz leave
ldi r1,326
cmp r0,r1
jz leave
ldi r1,86
cmp r0,r1
jz reverse
ldi r1,77
cmp r0,r1
jz toggle
ldi r1,85
cmp r0,r1
jz reset_marks
ldi r1,82
cmp r0,r1
jz record
ldi r1,80
cmp r0,r1
jz audition
ldi r1,32
cmp r0,r1
jz stop_preview
ldi r1,83
cmp r0,r1
jz save
jmp idle
released:
ldi r1,511
and r0,r1
mov r2,r0
ldi r3,16
ldi r0,0
stb r0,[r2],32
jmp idle

leave:
ldi r0,1
st r0,[r6],muted
call monitor
int 1

; Stage from ARAM even after saving a trimmed take or cancelling capture.
reverse:
call halt_preview
ldi r0,48
ldi r1,17
ldi r2,87*512
ldi r3,0
ldi r4,5
call transfer
ld r2,[r6],mark_in
ld r4,[r6],mark_out
push r2
push r4
ldi r3,17
ldi r5,17
reverse_pair:
dec r4
cmp r2,r4
jc commit_reverse
ldb r0,[r2]
ldb r1,[r4]
stb r1,[r2]
stb r0,[r4]
inc r2
jmp reverse_pair
commit_reverse:
call commit_take
pop r4
pop r2
st r2,[r6],mark_in
st r4,[r6],mark_out
jmp redraw

toggle:
ld r0,[r6],muted
ldi r1,1
xor r0,r1
st r0,[r6],muted
ldi r10,toggle_text
jmp report

record:
call probe
ldi r0,1024
cmp r4,r0
jnz begin_take
ldi r10,missing
jmp report
probe:
; Search all four windows, skipping loopbacks and empty slots.
ldi r4,0
ldi r5,241
find:
ld r0,[r4]
ldi r1,2
cmp r0,r1
jz found
next:
ldi r1,256
add r4,r1
ldi r1,1024
cmp r4,r1
jnz find
ret
found:
ld r0,[r4],2
ldi r1,0x4616
cmp r0,r1
jnz next
ret

; On each video frame find an installed device, then read its peak.
; Stop monitoring when M is off. No DMA writes occur in preview mode.
monitor:
call probe
ldi r0,1024
cmp r4,r0
jz offline
ld r0,[r6],muted
ldi r1,0
cmp r0,r1
jz enable
ld r0,[r4],10
cmp r0,r1
jz offline
st r1,[r4],10
offline:
ldi r0,0
st r0,[r6],meter
st r0,[r6],clipped
ldi r1,0x526c
jmp lamp
enable:
ld r0,[r4],10
ldi r1,2
cmp r0,r1
jz level
st r1,[r4],10
level:
ldi r1,0x5f97
jmp read_peak
record_meter:
; Use the range line for committed bytes while the DMA is active.
ld r0,[r12],D3_LEFT-MODEL
ldi r2,44100
sub r2,r0
ldi r1,0
ldi r3,0xfc11
call range_line
ldi r1,0xfc11
read_peak:
ld r0,[r4],L0_PEAK-L0_ID
ldi r2,127
cmp r0,r2
jl no_clip
ldi r2,30
st r2,[r6],clipped
no_clip:
ld r2,[r6],meter
cmp r2,r0
jle new_peak
dec r2
mov r0,r2
new_peak:
st r0,[r6],meter
lamp:
ldi r2,7
st r2,[r12],PAL-MODEL
st r1,[r12],COLOR-MODEL
ld r2,[r6],clipped
ldi r3,0
cmp r2,r3
jz dark
dec r2
st r2,[r6],clipped
ldi r3,0xfc11
jmp indicator
dark:
ldi r3,0x526c
indicator:
st r3,[r12],COLOR-MODEL
ldi r2,16
st r2,[r12],PAL-MODEL
ldi r2,0
segment:
ldi r3,0x21aa
cmp r2,r0
jge unlit
ldi r3,0x5f97
ldi r1,96
cmp r2,r1
jl unlit
ldi r3,0xfe86
ldi r1,120
cmp r2,r1
jl unlit
ldi r3,0xfc11
unlit:
st r3,[r12],COLOR-MODEL
ldi r1,4
add r2,r1
ldi r1,128
cmp r2,r1
jnz segment
ret

begin_take:
call halt_preview
push r4
ldi r10,recording
call message
pop r4
ldi r5,241
ldi r0,1
st r0,[r4],10
ldi r0,14
add r0,r4
st r0,[r12],D3_SRC-MODEL
st r5,[r12],D3_SRC_H-MODEL
ldi r0,17
st r0,[r12],D3_DST_H-MODEL
ldi r0,0
st r0,[r12],D3_DST-MODEL
st r0,[r12],D3_LEN_H-MODEL
ldi r0,44100
st r0,[r12],D3_LEN-MODEL
ldi r0,64
st r0,[r12],ACK0-MODEL
ldi r0,13
st r0,[r12],D3_CTRL-MODEL
capture:
ldi r0,1152
st r0,[r12],ACK0-MODEL
wait 1216
ld r0,[r12],D3_STATUS-MODEL
ldi r1,1
and r0,r1
jz complete
call record_meter
ld r0,[r12],KEY-MODEL
ldi r1,32
cmp r0,r1
jz finish_early
ldi r1,27
cmp r0,r1
jz cancel
; Preserve release bookkeeping even while recording.
ldi r1,0
cmp r0,r1
jge capture
ldi r1,511
and r0,r1
mov r2,r0
ldi r3,16
ldi r0,0
stb r0,[r2],32
jmp capture
cancel:
ldi r0,2
st r0,[r12],D3_CTRL-MODEL
call stop_adc
call selection
ldi r10,cancelled
jmp report
finish_early:
; LEFT counts bytes that have not reached the destination yet.
ldi r0,2
st r0,[r12],D3_CTRL-MODEL
ld r0,[r12],D3_ERR-MODEL
ldi r1,2
cmp r0,r1
jz take_length
complete:
ld r0,[r12],D3_ERR-MODEL
ldi r1,0
cmp r0,r1
jnz interrupted
take_length:
ld r2,[r4],8
call stop_adc
ldi r1,0
cmp r2,r1
jl interrupted
ld r0,[r12],D3_LEFT-MODEL
ldi r1,44100
sub r1,r0
jz interrupted
st r1,[r6],frames
call pad_tail
ldi r10,processing
call message
call commit_take
ldi r10,recorded
jmp report
interrupted:
call selection
ldi r10,lost
jmp report
stop_adc:
ld r0,[r4]
ldi r1,2
cmp r0,r1
jnz stopped
ld r0,[r6],muted
ldi r1,0
cmp r0,r1
jnz disarm
ldi r0,2
jmp switch_mode
disarm:
ldi r0,0
switch_mode:
st r0,[r4],10
stopped:
ret

; DMA updates only the two descriptors while the panel stays intact.
upload_head:
ldi r0,head_table
st r0,[r12],D2_SRC-MODEL
ldi r0,16
ldi r1,36
ldi r3,0
ldi r4,5
jmp offset_transfer
track_playback:
ld r0,[r12],SPRITE_COUNT-MODEL
test r0,r0
jz head_return
ld r0,[r12],SEQ_ACTIVE-MODEL
ldi r1,1
test r0,r1
jz playback_done
ld r0,[r12],SAMPLES-MODEL
ld r1,[r6],started
sub r0,r1
ld r1,[r12],V0_START-MODEL
add r0,r1
ldi r1,84
div r0,r1
ldi r1,58
add r0,r1
st r0,[r6],head_table+2
st r0,[r6],head_table+18
ldi r2,32
jmp upload_head
head_return:
ret
playback_done:
ldi r0,0
st r0,[r12],SPRITE_COUNT-MODEL
ldi r10,finished
jmp message
stop_preview:
ld r0,[r12],SPRITE_COUNT-MODEL
test r0,r0
jz idle
call halt_preview
ldi r10,finished
jmp report
halt_preview:
ldi r0,0
st r0,[r12],SPRITE_COUNT-MODEL
st r0,[r12],V0_RELEASE-MODEL
ldi r0,2
st r0,[r12],V0_GATE-MODEL
ret

audition:
ld r0,[r6],mark_in
st r0,[r12],V0_START-MODEL
ldi r0,0
st r0,[r12],V0_START_H-MODEL
st r0,[r12],V0_END_H-MODEL
st r0,[r12],V0_FILTER-MODEL
st r0,[r12],V0_CRUSH-MODEL
st r0,[r12],V0_FX-MODEL
st r0,[r12],V0_DRIVE-MODEL
st r0,[r12],V0_ATTACK-MODEL
st r0,[r12],V0_DECAY-MODEL
st r0,[r12],V0_RELEASE-MODEL
ld r0,[r6],mark_out
st r0,[r12],V0_END-MODEL
ldi r0,4096
st r0,[r12],V0_RATE-MODEL
ldi r0,2047
st r0,[r12],V0_SUSTAIN-MODEL
ldi r0,128
st r0,[r12],V0_PAN-MODEL
ldi r0,255
st r0,[r12],MASTER-MODEL
ld r0,[r12],SAMPLES-MODEL
st r0,[r6],started
ldi r0,5
st r0,[r12],V0_GATE-MODEL
ldi r0,2
st r0,[r12],SPRITE_COUNT-MODEL
ldi r10,playing
jmp report

save:
call halt_preview
ld r0,[r12],MEDIA-MODEL
ldi r10,no_disk
test r0,r0
jz report
ldi r10,readonly
ldi r1,3
cmp r0,r1
jnz report
ld r0,[r12],MEDIA_GEN-MODEL
st r0,[r6],2
ldi r0,1
st r0,[r6],naming
ldi r0,0
st r0,[r6],name_length
jmp draw_name

; Keep monitoring and handling releases in the normal idle loop.
name_key:
ldi r1,27
cmp r0,r1
jz cancel_name
ld r4,[r6],name_length
ldi r1,13
cmp r0,r1
jz create_take
ldi r1,8
cmp r0,r1
jz backspace
ldi r1,8
cmp r4,r1
jge idle
ldi r1,48
cmp r0,r1
jl idle
ldi r1,57
cmp r0,r1
jle append_char
ldi r1,65
cmp r0,r1
jl idle
ldi r1,90
cmp r0,r1
jg idle
append_char:
mov r2,r4
ldi r3,16
stb r0,[r2],filename
inc r4
jmp resize_name
backspace:
test r4,r4
jz idle
dec r4
resize_name:
st r4,[r6],name_length
draw_name:
ldi r10,prompt
call message
call show_name
jmp idle
show_name:
ldi r8,(252*640+56+8*10)&65535
ldi r9,32+((252*640+56)>>16)
ldi r2,0
ldi r3,16
show_next:
ld r4,[r6],name_length
cmp r2,r4
jz name_done
ldb r0,[r2],filename
ldi r10,letters-96
add r10,r0
add r10,r0
push r2
push r3
call print_at_cursor
pop r3
pop r2
inc r2
jmp show_next
name_done:
ret
cancel_name:
ldi r0,0
st r0,[r6],naming
ldi r10,save_cancelled
jmp report

create_take:
test r4,r4
jz idle
ldi r0,0
st r0,[r6],naming
; Append .PCM and terminate even a full twelve-byte FuryFS name.
mov r2,r4
ldi r3,16
ldi r0,46
stb r0,[r2],filename
ldi r0,80
stb r0,[r2],filename+1
ldi r0,67
stb r0,[r2],filename+2
ldi r0,77
stb r0,[r2],filename+3
ldi r0,0
stb r0,[r2],filename+4
ldi r10,saving
call message
; INT 3 synchronous buffers must be in low DRAM. Leave ARAM intact.
ld r0,[r6],mark_in
st r0,[r12],D2_SRC-MODEL
ld r2,[r6],mark_out
sub r2,r0
push r2
ldi r0,48
ldi r1,16
ldi r3,pcm_buffer
ldi r4,5
call offset_transfer
pop r4
ld r0,[r12],D2_ERR-MODEL
test r0,r0
jnz failed
; Accept a disk mounted before S, never a replacement during entry.
ldi r10,changed
ld r0,[r12],MEDIA_GEN-MODEL
ld r1,[r6],2
cmp r0,r1
jnz report
ldi r2,filename
ldi r3,16
ldi r0,7
int 3
test r0,r0
jz write_take
; FuryOS returns the same error for a collision and a full disk.
ldi r0,0
ldi r2,filename
int 3
ldi r10,create_error
test r0,r0
jnz report
ldi r0,4
int 3
ldi r10,exists
jmp report
write_take:
ldi r2,pcm_buffer
ldi r0,2
int 3
push r0
ldi r0,4
int 3
pop r1
or r0,r1
jnz failed
ldi r10,saved
call message
call show_name
ldi r10,suffix
call print_at_cursor
jmp idle

; Only the original boot assets use fixed sector reads.
disk_io:
st r0,[r12],LBA-MODEL
st r1,[r12],SECTORS-MODEL
st r2,[r12],TARGET_H-MODEL
ldi r0,0
st r0,[r12],TARGET-MODEL
st r0,[r12],SECTORS_H-MODEL
ldi r0,1
st r0,[r12],CHANNEL-MODEL
ldi r0,512
st r0,[r12],ACK0-MODEL
st r3,[r12],DISK-MODEL
wait 512
ld r0,[r12],DISK_STATUS-MODEL
ldi r1,2
cmp r0,r1
ret
failed:
ldi r10,disk_error
report:
call message
jmp idle
message:
ldi r8,(252*640+56)&65535
ldi r9,32+((252*640+56)>>16)
print_at_cursor:
ldi r11,0
int 0
ldi r6,0
ldi r7,16
ret

; R1 = number of committed bytes. Clear through the sector boundary.
pad_tail:
ldi r0,silence
st r0,[r12],D2_SRC-MODEL
ldi r2,87*512
sub r2,r1
mov r3,r1
ldi r0,16
ldi r1,17
ldi r4,13
jmp offset_transfer

commit_take:
ldi r0,17
ldi r1,48
ldi r2,87*512
ldi r3,0
ldi r4,5
call transfer
; Clear DRAM plot with a fixed source word.
ldi r0,0x0505
st r0,[r6],0
ldi r0,16
ldi r1,18
ldi r2,61440
ldi r3,0
ldi r4,13
call transfer
; Each column shows the absolute peak of 84 consecutive signed bytes.
ldi r2,0
ldi r3,17
ldi r8,58
column:
ldi r9,84
ldi r10,0
peak:
ldb r0,[r2]
inc r2
ldi r1,128
cmp r0,r1
jl magnitude
ldi r1,256
sub r1,r0
mov r0,r1
magnitude:
cmp r0,r10
jle keep
mov r10,r0
keep:
dec r9
jnz peak
ldi r0,46
mul r10,r0
ldi r0,128
div r10,r0
ldi r4,48
sub r4,r10
ldi r1,640
mul r4,r1
add r4,r8
ldi r5,18
add r10,r10
inc r10
ldi r0,2
bar:
stb r0,[r4]
add r4,r1
dec r10
jnz bar
inc r8
ldi r0,583
cmp r8,r0
jnz column
ldi r0,18
ldi r1,32+((104*640)>>16)
ldi r2,61440
ldi r3,(104*640)&65535
ldi r4,5
call transfer
call full_range
jmp selection
full_range:
ldi r0,0
st r0,[r6],mark_in
ld r0,[r6],frames
st r0,[r6],mark_out
ret
reset_marks:
call full_range
jmp redraw
earlier_in:
ld r0,[r6],mark_in
ldi r1,step_size
sub r0,r1
jc move_in
ldi r0,0
jmp move_in
later_in:
ld r0,[r6],mark_in
ldi r1,step_size
add r0,r1
ld r1,[r6],mark_out
cmp r0,r1
jc idle
move_in:
st r0,[r6],mark_in
jmp redraw
earlier_out:
ld r0,[r6],mark_out
ldi r1,step_size
sub r0,r1
jnc idle
ld r1,[r6],mark_in
cmp r1,r0
jc idle
jmp move_out
later_out:
ld r0,[r6],mark_out
ldi r1,step_size
add r0,r1
ld r1,[r6],frames
cmp r1,r0
jc move_out
mov r0,r1
move_out:
st r0,[r6],mark_out
redraw:
call halt_preview
call selection
ldi r10,edited
jmp report
; Each selection stripe covers 252 frames, matching the edit step.
selection:
ld r1,[r6],mark_in
ld r2,[r6],mark_out
ldi r3,0xfe86
range_line:
mov r8,r3
ldi r0,64
st r0,[r12],PAL-MODEL
ldi r0,0
stripe:
ldi r3,0x21aa
cmp r0,r1
jnc outside
cmp r0,r2
jc outside
mov r3,r8
outside:
st r3,[r12],COLOR-MODEL
ldi r3,step_size
add r0,r3
ldi r3,44100
cmp r0,r3
jnz stripe
ret
transfer:
ldi r8,0
st r8,[r12],D2_SRC-MODEL
offset_transfer:
st r0,[r12],D2_SRC_H-MODEL
st r1,[r12],D2_DST_H-MODEL
st r2,[r12],D2_LEN-MODEL
st r3,[r12],D2_DST-MODEL
ldi r0,0
st r0,[r12],D2_LEN_H-MODEL
ldi r0,32
st r0,[r12],ACK0-MODEL
st r4,[r12],D2_CTRL-MODEL
wait 32
ret
palette: .word 0x10c4,0xf7bf,0x5f97,0x9517,0x21aa,0x0863,0xfc11
ready_text: .string "READY     M TO TOGGLE LIVE INPUT    R TO RECORD           \0"
missing: .string "NO SAMPLER    INSTALL ON FURYLINK 1 TO 4 AND RETRY        \0"
recording: .string "RECORDING     SPACE TO FINISH    ESC TO CANCEL            \0"
processing: .string "DRAWING WAVEFORM                                          \0"
recorded: .string "CAPTURED      P TO AUDITION    S TO SAVE                  \0"
finished: .string "READY     P PLAY AGAIN    S SAVE                          \0"
playing: .string "PLAYING     P RESTART    SPACE STOP                       \0"
cancelled: .string "CANCELLED     PREVIOUS TAKE KEPT                          \0"
lost: .string "INPUT ERROR   PREVIOUS TAKE KEPT                          \0"
no_disk: .string "NO DISK    MOUNT A WRITABLE DISK AND PRESS S              \0"
readonly: .string "READ ONLY    MOUNT A WRITABLE DISK AND PRESS S            \0"
changed: .string "DISK CHANGED    PRESS S TO SAVE ON THE NEW DISK           \0"
prompt: .string "SAVE AS   ________.PCM   A-Z 0-9    ENTER SAVE  ESC CANCEL\0"
saving: .string "SAVING                                                    \0"
saved: .string "SAVED                                                     \0"
save_cancelled: .string "SAVE CANCELLED    TAKE KEPT                               \0"
exists: .string "NAME EXISTS    PRESS S AND CHOOSE ANOTHER NAME            \0"
create_error: .string "CANNOT CREATE    CHECK NAME OR DISK SPACE AND RETRY       \0"
suffix: .string ".PCM\0"
letters:
.word 48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63
.word 64,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79
.word 80,81,82,83,84,85,86,87,88,89,90
disk_error: .string "DISK ERROR                                                \0"
toggle_text: .string "INPUT SWITCHED    GREEN FOR LIVE    GREY FOR OFF          \0"
edited: .string "SELECTION   V REVERSE   P PLAY   S SAVE   U RESET MARKS   \0"
