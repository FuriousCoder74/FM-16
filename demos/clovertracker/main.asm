; CloverTracker for FuryOS. R6:R7 points to DRAM, R12:R13 to MODEL.
; Offsets in the editor state. SONG.DAT lives separately at DRAM + 512.
.equ row,0
.equ track,2
.equ pattern,4
.equ octave,6
.equ writing,8
.equ field,10
.equ held,12
.equ touch,14
.equ transport,16
.equ step,18
.equ start,20
.equ duration,22
.equ deadlines,24
.equ generation,32
.equ message,34
.equ lit_key,36
.equ sounding,38
.equ dirty,40
.equ fxpage,42
.equ sample_sectors,44
.equ extensions,1352
.equ song,512
.equ controls,song+1024
.equ bpm,song+4
.equ count,song+6
.equ notes,song+8
.equ patches,notes+512
.equ tie_cell,1
.equ tied_deadline,65534
.section DRAM
.word 0,0,0,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0
.org 0x100a00

.section PRAM
ldi r12,0
ldi r13,MODEL>>16
ldi r6,0
ldi r7,16
ld r0,[r12],MEDIA_GEN-MODEL
st r0,[r6],generation
ldi r3,1
call song_io
jnz bad_disk
ld r0,[r6],song
ldi r1,0x5443
cmp r0,r1
jnz bad_disk
ld r0,[r6],song+2
ldi r1,0x3130
cmp r0,r1
jz supported
ldi r1,0x3230
cmp r0,r1
jz supported
ldi r1,0x3330
cmp r0,r1
jnz bad_disk
supported:
; Reject malformed notes or patch fields before indexing any tables.
ld r0,[r6],bpm
ldi r1,50
cmp r0,r1
jnc bad_disk
ldi r1,241
cmp r0,r1
jc bad_disk
ld r0,[r6],count
dec r0
ldi r1,8
cmp r0,r1
jc bad_disk
ldi r4,notes
ldi r5,16
check_note:
ldb r0,[r4]
ldi r1,2
cmp r0,r1
jnc valid_note
ldi r1,24
cmp r0,r1
jnc bad_disk
ldi r1,96
cmp r0,r1
jc bad_disk
valid_note:
inc r4
ldi r1,patches
cmp r4,r1
jnz check_note
check_voice:
ldi r2,limits
ldi r3,0
check_field:
ld r0,[r4]
lpm r1,[r2]
cmp r0,r1
jnc bad_disk
lpm r1,[r2],2
cmp r1,r0
jnc bad_disk
inc r4
inc r4
ldi r0,6
add r2,r0
ldi r0,limits+72
cmp r2,r0
jnz check_field
ldi r0,patches+96
cmp r4,r0
jnz check_voice
; CT02 contains four extension records. Validate every parameter and
; contiguous PCM slice before DMA, even if its channel is muted.
ld r0,[r6],song+2
ldi r1,0x3130
cmp r0,r1
jnz check_extensions
; Older editor files have no extension fields.
ldi r4,extensions
ldi r5,16
ldi r0,0
ldi r1,52
clear_extensions:
st r0,[r4]
inc r4
inc r4
dec r1
jnz clear_extensions
jmp panel
check_extensions:
ldi r8,0
ldi r9,0
ldi r11,0
check_extra:
call extras_ptr
ldi r2,limits+72
ldi r3,0
ldi r10,8
check_extra_word:
ld r0,[r4]
lpm r1,[r2],2
cmp r1,r0
jnc bad_disk
inc r4
inc r4
ldi r1,6
add r2,r1
dec r10
jnz check_extra_word
ld r0,[r4]
cmp r8,r0
jnz bad_disk
ld r0,[r4],2
cmp r9,r0
jnz bad_disk
ld r0,[r4],4
ld r1,[r4],6
ldi r2,1
cmp r2,r1
jnc bad_disk
ld r3,[r4],8
cmp r2,r3
jnc bad_disk
cmp r1,r9
jnc bad_disk
jnz advance_sample
cmp r0,r8
jnc bad_disk
jnz advance_sample
ldi r2,0
cmp r3,r2
jnz bad_disk
advance_sample:
mov r8,r0
mov r9,r1
inc r11
ldi r2,4
cmp r11,r2
jnz check_extra
ldi r0,0
cmp r9,r0
jz bank_size
ldi r0,32768
cmp r0,r8
jnc bad_disk
bank_size:
ldi r0,511
mov r1,r8
and r1,r0
ldi r0,9
shr r8,r0
ldi r0,0
cmp r1,r0
jz aligned
inc r8
aligned:
ldi r0,128
mul r9,r0
add r8,r9
jz panel
st r8,[r6],sample_sectors
panel:
; Validate all editable indexed controls before any display or register access.
ldi r11,0
check_controls:
call control_ptr
ldi r2,limits+21*6
ldi r3,0
ldi r10,17
check_control:
ld r0,[r4]
lpm r1,[r2]
cmp r0,r1
jl bad_disk
lpm r1,[r2],2
cmp r0,r1
jg bad_disk
inc r4
inc r4
ldi r1,6
add r2,r1
dec r10
jnz check_control
call validate_loop
inc r11
ldi r1,4
cmp r11,r1
jnz check_controls
ldi r0,204
ldi r1,500
ldi r2,32
ldi r3,1
ldi r4,0
call drive
jnz bad_disk
wait_chime:
ld r0,[r12],SAMPLES_H-MODEL
ldi r1,0
cmp r0,r1
jnz ready
ld r0,[r12],SAMPLES-MODEL
ldi r1,50715
cmp r0,r1
jnc wait_chime
ready:
ld r1,[r6],sample_sectors
ldi r0,0
cmp r1,r0
jz no_bank
ldi r0,704
ldi r2,48
ldi r3,1
ldi r4,0
call drive
jnz bad_disk
no_bank:
call layout
jnz bad_disk
ldi r0,255
st r0,[r12],MASTER-MODEL
ldi r0,stopped
st r0,[r6],message
call draw_grid
call refresh
; Wake at 1 ms while sequencing. Elapsed Clover samples determine timing.
ldi r0,24000
st r0,[r12],TIMER0-MODEL
ldi r0,0
st r0,[r12],PERIOD_H0-MODEL
ldi r0,3
st r0,[r12],TIMER_CTL0-MODEL
main:
wait 1280
ldi r0,1280
st r0,[r12],ACK0-MODEL
call tick
call mouse
drain:
ld r8,[r12],KEY-MODEL
ldi r0,0
cmp r8,r0
jz main
jl key_up
; A held key repeats in the FIFO. Suppress repeats except navigation and tuning.
ldi r2,2048
ldi r3,16
add r2,r8
ldb r0,[r2]
ldi r1,1
stb r1,[r2]
cmp r0,r1
jnz dispatch
ldi r0,335
cmp r8,r0
jge dispatch
ldi r0,82
cmp r8,r0
jz dispatch
ldi r0,84
cmp r8,r0
jnz drain
dispatch:
; Desktop F12 and the legacy exit key, as in CloverSampler.
ldi r0,325
cmp r8,r0
jz exit_tracker
inc r0
cmp r8,r0
jnz play_dispatch
exit_tracker:
int 1
play_dispatch:
call keypress
jmp drain
key_up:
ldi r0,511
and r8,r0
ldi r2,2048
ldi r3,16
add r2,r8
ldi r0,0
stb r0,[r2]
ld r0,[r6],held
cmp r0,r8
jnz drain
call release
jmp drain

bad_disk:
ldi r8,32
ldi r9,80
ldi r10,invalid
call print
ldi r7,0xdead
halt

song_io:
ldi r0,200
ldi r1,3
ldi r2,16
ldi r4,song
drive:
st r0,[r12],LBA-MODEL
st r1,[r12],SECTORS-MODEL
st r2,[r12],TARGET_H-MODEL
st r4,[r12],TARGET-MODEL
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

save:
call stop
ldi r10,readonly
ld r0,[r12],MEDIA-MODEL
ldi r1,3
cmp r0,r1
jnz status
ldi r10,changed
ld r0,[r12],MEDIA_GEN-MODEL
ld r1,[r6],generation
cmp r0,r1
jnz status
ldi r3,2
call song_io
ldi r10,io_error
jnz status
ldi r0,0
st r0,[r6],dirty
ldi r10,saved
status:
st r10,[r6],message
jmp refresh

; R11 selects the voice. Map editor parameters onto the actual Clover registers.
patch_ptr:
mov r4,r11
ldi r5,24
mul r4,r5
ldi r5,patches
add r4,r5
ldi r5,16
ret
voice_ptr:
mov r2,r11
ldi r3,48
mul r2,r3
ldi r3,V0_GATE&65535
add r2,r3
ldi r3,MODEL>>16
ret
apply:
call patch_ptr
call voice_ptr
ld r0,[r4],2
ldi r1,4
shl r0,r1
ld r1,[r4]
or r0,r1
st r0,[r2],28
ld r0,[r4],4
st r0,[r2],6
ld r0,[r4],6
st r0,[r2],8
ld r0,[r4],8
st r0,[r2],24
ld r0,[r4],10
st r0,[r2],30
ld r0,[r4],12
st r0,[r2],32
ld r0,[r4],14
st r0,[r2],26
ld r0,[r4],16
st r0,[r2],34
ld r0,[r4],18
st r0,[r2],36
push r4
call extras_ptr
ld r0,[r4]
ldi r1,8
shl r0,r1
ld r1,[r2],34
or r0,r1
st r0,[r2],34
ld r0,[r4],4
ldi r1,8
shl r0,r1
ld r1,[r4],2
or r0,r1
st r0,[r2],38
ld r0,[r4],10
ldi r1,8
shl r0,r1
ld r1,[r4],8
or r0,r1
st r0,[r2],42
ld r0,[r4],14
ldi r1,8
shl r0,r1
ld r1,[r4],12
or r0,r1
st r0,[r2],44
ld r0,[r4],6
st r0,[r2],40
ld r0,[r4],16
st r0,[r2],10
st r0,[r2],18
ld r0,[r4],18
st r0,[r2],12
st r0,[r2],20
ld r0,[r4],20
st r0,[r2],14
ld r0,[r4],22
st r0,[r2],16
; Send the 18 extension words through the indexed aperture.
push r10
ld r10,[r4],24
push r10
call control_ptr
mov r0,r11
ldi r1,8
shl r0,r1
st r0,[r12],X_INDEX-MODEL
ldi r1,18
write_control:
ld r0,[r4]
st r0,[r12],X_DATA-MODEL
inc r4
inc r4
dec r1
jnz write_control
pop r10
ldi r0,0
cmp r10,r0
jz apply_done
; Loop markers are relative to the beginning of this sample.
ld r0,[r4]
ld r1,[r2],10
add r0,r1
st r0,[r2],18
ld r0,[r4],2
jnc loop_low
inc r0
loop_low:
ld r1,[r2],12
add r0,r1
st r0,[r2],20
ld r0,[r4],4
ld r1,[r4],6
or r0,r1
jz apply_done
ld r0,[r4],4
ld r1,[r2],10
add r0,r1
st r0,[r2],14
ld r0,[r4],6
jnc end_low
inc r0
end_low:
ld r1,[r2],12
add r0,r1
st r0,[r2],16
apply_done:
pop r10
pop r4
ret
; Pack active rings downwards into the editor's 32 KiB pool. Stage all four
; offsets in DRAM before touching MMIO. Return NZ if a selection cannot fit.
layout:
push r4
push r5
push r11
ldi r11,0
ldi r8,0
plan_ring:
call extras_ptr
ld r9,[r4],6
ldi r0,0
cmp r9,r0
jz planned
ldi r0,4
cmp r9,r0
jz planned
call control_ptr
ld r0,[r4],34
ldi r1,0
cmp r0,r1
jnz explicit_size
ldi r0,4096
explicit_size:
ldi r1,16384
cmp r1,r0
jnc pool_full
mov r2,r9
add r2,r9
ldi r3,0
lpm r1,[r2],minimum_words
cmp r0,r1
jnc pool_full
add r8,r0
ldi r1,16384
cmp r1,r8
jnc pool_full
planned:
mov r4,r11
add r4,r11
ldi r5,16
mov r0,r8
neg r0
st r0,[r4],64
inc r11
ldi r0,4
cmp r11,r0
jnz plan_ring
; Release the previous layout before reusing its storage.
ldi r11,0
disable_ring:
call voice_ptr
ldi r0,0
st r0,[r2],40
inc r11
ldi r0,4
cmp r11,r0
jnz disable_ring
ldi r11,0
commit_ring:
call voice_ptr
mov r4,r11
add r4,r11
ldi r5,16
ld r0,[r4],64
st r0,[r2],46
call control_ptr
ld r0,[r4],34
ldi r1,256
mul r1,r11
ldi r4,17
add r1,r4
st r1,[r12],X_INDEX-MODEL
st r0,[r12],X_DATA-MODEL
call extras_ptr
ld r0,[r4],6
st r0,[r2],40
inc r11
ldi r0,4
cmp r11,r0
jnz commit_ring
ldi r0,0
jmp layout_result
pool_full:
ldi r0,1
layout_result:
pop r11
pop r5
pop r4
ldi r1,0
cmp r0,r1
ret
minimum_words: .word 0,16,4096,1216

; Verify loop markers relative to the voice's sample, including 64 KiB carry.
validate_loop:
call extras_ptr
ld r8,[r4],20
ld r9,[r4],22
ld r0,[r4],16
ld r1,[r4],18
sub r8,r0
jc no_borrow
dec r9
no_borrow:
sub r9,r1
call control_ptr
ld r0,[r4],40
ld r1,[r4],42
mov r2,r0
or r2,r1
jz default_end
cmp r9,r1
jnc bad_disk
jnz set_end
cmp r8,r0
jnc bad_disk
set_end:
mov r8,r0
mov r9,r1
default_end:
ld r0,[r4],36
ld r1,[r4],38
mov r2,r0
or r2,r1
jz done
cmp r9,r1
jnc bad_disk
jnz done
cmp r8,r0
jz bad_disk
jnc bad_disk
ret
control_ptr:
mov r4,r11
ldi r5,44
mul r4,r5
ldi r5,controls
add r4,r5
ldi r5,16
ret
extras_ptr:
mov r4,r11
ldi r5,26
mul r4,r5
ldi r5,extensions
add r4,r5
ldi r5,16
ret
; Compare the two 32-bit offsets. Return Z for a synth voice.
source_type:
ld r0,[r4],16
ld r1,[r4],20
cmp r0,r1
jnz done
ld r0,[r4],18
ld r1,[r4],22
cmp r0,r1
ret

; R10 = MIDI note, R11 = voice. Leave patch pointer in R4:R5.
trigger:
call apply
push r4
push r5
call extras_ptr
call source_type
jz synth_note
ld r0,[r4],24
ldi r1,3
shl r0,r1
ldi r1,21
or r0,r1
mov r4,r10
add r4,r10
ldi r5,0
lpm r1,[r4],rates
st r1,[r2],22
jmp note_on
synth_note:
mov r4,r10
add r4,r10
ldi r5,0
lpm r0,[r4],pitches
st r0,[r2],2
st r0,[r2],4
ldi r0,1
note_on:
st r0,[r2]
pop r5
pop r4
ret
release:
ld r11,[r6],track
call note_off
ldi r0,0
st r0,[r6],held
call palette
jmp monitor
stop:
ldi r0,0
st r0,[r6],held
st r0,[r6],transport
ldi r0,stopped
st r0,[r6],message
ldi r11,0
stop_channel:
call note_off
mov r4,r11
add r4,r11
ldi r5,16
ldi r0,65535
st r0,[r4],deadlines
inc r11
ldi r0,4
cmp r11,r0
jnz stop_channel
ret
note_off:
call voice_ptr
ld r0,[r2]
ldi r1,28
and r0,r1
ldi r1,2
or r0,r1
st r0,[r2]
ret

toggle_play:
ld r1,[r6],transport
ldi r0,0
cmp r1,r0
jnz halt_play
call stop
ldi r0,32
cmp r8,r0
jz one_pattern
ldi r0,0
st r0,[r6],pattern
call draw_grid
ldi r0,2
ldi r1,playing_song
jmp play_now
one_pattern:
ldi r0,1
ldi r1,playing_pat
play_now:
st r0,[r6],transport
st r1,[r6],message
call refresh
ldi r0,0
st r0,[r6],step
ld r0,[r12],SAMPLES-MODEL
st r0,[r6],start
jmp play_row
halt_play:
call stop
jmp refresh

tick:
ld r0,[r6],transport
ldi r1,0
cmp r0,r1
jz done
ld r8,[r12],SAMPLES-MODEL
ld r0,[r6],start
sub r8,r0
ldi r11,0
off_loop:
mov r4,r11
add r4,r11
ldi r5,16
ld r0,[r4],deadlines
cmp r8,r0
jnc still_on
ldi r0,65535
st r0,[r4],deadlines
call note_off
still_on:
inc r11
ldi r0,4
cmp r11,r0
jnz off_loop
ld r0,[r6],duration
cmp r8,r0
jnc done
ld r1,[r6],start
add r1,r0
st r1,[r6],start
ld r0,[r6],step
inc r0
ldi r1,15
and r0,r1
st r0,[r6],step
jnz play_row
ld r0,[r6],transport
ldi r1,2
cmp r0,r1
jnz play_row
ld r0,[r6],pattern
inc r0
ld r1,[r6],count
mod r0,r1
st r0,[r6],pattern
call draw_grid
call header
play_row:
ld r2,[r6],bpm
add r2,r2
ldi r3,0
lpm r0,[r2],step_table-100
st r0,[r6],duration
ld r8,[r6],step
call row_ptr
ldi r11,0
chord:
call patch_ptr
; A tie can only continue an attack that deferred its release last row.
mov r2,r11
add r2,r11
ldi r3,16
ld r10,[r2],deadlines
ld r0,[r4],22
ldi r1,0
cmp r0,r1
jnz muted
ldi r0,tied_deadline
cmp r10,r0
jz check_tie
ldb r10,[r8]
ldi r1,2
cmp r10,r1
jnc silent
call trigger
check_tie:
; Adjacent patterns are contiguous. Never tie across a playback loop.
ld r0,[r6],step
ldi r1,15
cmp r0,r1
jnz look_ahead
ld r0,[r6],transport
ldi r1,2
cmp r0,r1
jnz gate_row
ld r0,[r6],pattern
inc r0
ld r1,[r6],count
cmp r0,r1
jz gate_row
look_ahead:
ldb r0,[r8],4
ldi r1,tie_cell
cmp r0,r1
jnz gate_row
ldi r0,tied_deadline
jmp set_off
gate_row:
; Exact integer floor(duration * gate / 100), without overflowing 16 bits.
ld r0,[r6],duration
mov r1,r0
ldi r2,100
div r0,r2
mod r1,r2
ld r3,[r4],20
mul r0,r3
mul r1,r3
div r1,r2
add r0,r1
jmp set_off
muted:
ldi r0,tied_deadline
cmp r10,r0
jnz silent
call note_off
silent:
ldi r0,65535
set_off:
mov r4,r11
add r4,r11
ldi r5,16
st r0,[r4],deadlines
inc r8
inc r11
ldi r1,4
cmp r11,r1
jnz chord
jmp palette

; R8 row -> R8:R9 first cell of row.
row_ptr:
ldi r9,4
mul r8,r9
ld r0,[r6],pattern
ldi r9,64
mul r0,r9
add r8,r0
ldi r9,notes
add r8,r9
ldi r9,16
ret
done: ret

; R8 is the key (512 for mouse). R9 is the semitone index.
keypress:
ldi r2,piano_keys
ldi r3,0
ldi r9,0
match:
lpmb r0,[r2]
cmp r8,r0
jz play_key
inc r2
inc r9
ldi r0,12
cmp r9,r0
jnz match
ldi r0,32
cmp r8,r0
jz toggle_play
ldi r0,13
cmp r8,r0
jz toggle_play
ldi r0,27
cmp r8,r0
jz halt_play
ldi r0,75
cmp r8,r0
jz save
ldi r0,9
cmp r8,r0
jz toggle_write
ldi r0,8
cmp r8,r0
jz rest
ldi r0,76
cmp r8,r0
jz tie
ldi r0,49
cmp r8,r0
jl check_octave
ldi r1,56
cmp r8,r1
jg check_octave
sub r8,r0
ld r1,[r6],count
cmp r8,r1
jge done
call stop
st r8,[r6],pattern
call draw_grid
jmp refresh
check_octave:
ldi r0,70
cmp r8,r0
jz change_page
ld r1,[r6],octave
ldi r0,45
cmp r8,r0
jz lower
ldi r0,61
cmp r8,r0
jz higher
ldi r0,43
cmp r8,r0
jz higher
ld r1,[r6],bpm
ldi r0,79
cmp r8,r0
jz slower
ldi r0,80
cmp r8,r0
jz faster
ldi r0,82
cmp r8,r0
jz adjust
ldi r0,84
cmp r8,r0
jz adjust
ld r1,[r6],field
ldi r0,87
cmp r8,r0
jz previous
ldi r0,69
cmp r8,r0
jz following
ld r1,[r6],row
ldi r0,338
cmp r8,r0
jz up
ldi r0,337
cmp r8,r0
jz down
ld r1,[r6],track
ldi r0,336
cmp r8,r0
jz left
ldi r0,335
cmp r8,r0
jnz done
inc r1
jmp select_track
left: dec r1
select_track:
ldi r0,3
and r1,r0
push r1
call silence_preview
pop r1
st r1,[r6],track
jmp refresh
up: dec r1
jmp select_row
down: inc r1
select_row:
ldi r0,15
and r1,r0
st r1,[r6],row
jmp palette
change_page:
ld r0,[r6],fxpage
inc r0
ldi r1,3
and r0,r1
st r0,[r6],fxpage
ldi r0,0
st r0,[r6],field
jmp refresh
field_count:
ld r2,[r6],fxpage
ldi r3,0
lpmb r0,[r2],page_lengths
ret
previous:
call field_count
dec r0
add r1,r0
jmp select_field
following: inc r1
select_field:
call field_count
mod r1,r0
st r1,[r6],field
jmp palette
higher:
ldi r0,6
cmp r1,r0
jz done
inc r1
jmp set_octave
lower:
ldi r0,1
cmp r1,r0
jz done
dec r1
set_octave:
st r1,[r6],octave
jmp header
faster:
ldi r0,240
cmp r1,r0
jz done
inc r1
jmp set_tempo
slower:
ldi r0,50
cmp r1,r0
jz done
dec r1
set_tempo:
st r1,[r6],bpm
call edited
jmp header
toggle_write:
ld r0,[r6],writing
ldi r1,1
xor r0,r1
st r0,[r6],writing
jmp header

silence_preview:
ld r0,[r6],held
ldi r1,0
cmp r0,r1
jz done
jmp release
play_key:
call stop
st r8,[r6],held
st r9,[r6],lit_key
ld r10,[r6],octave
inc r10
ldi r0,12
mul r10,r0
add r10,r9
st r10,[r6],sounding
ld r11,[r6],track
call trigger
ld r0,[r6],writing
ldi r1,0
cmp r0,r1
jnz put
call palette
jmp header
tie:
call stop
ldi r10,tie_cell
jmp put
rest:
call stop
ldi r10,0
put:
ld r8,[r6],row
call row_ptr
ld r0,[r6],track
add r8,r0
stb r10,[r8]
call edited
call draw_grid
call header
ld r1,[r6],row
jmp down

adjust:
ld r11,[r6],track
ld r2,[r6],field
ld r0,[r6],fxpage
ldi r1,0
cmp r0,r1
jz basic_adjust
ldi r1,1
cmp r0,r1
jz fx_adjust
call control_ptr
ldi r1,3
cmp r0,r1
jnz osc_adjust
ldi r1,8
add r2,r1
osc_adjust:
ldi r1,42
sub r4,r1
ldi r1,21
add r2,r1
jmp find_value
fx_adjust:
call extras_ptr
ldi r0,8
cmp r2,r0
jnz extension_adjust
call source_type
jz done
ldi r0,8
add r4,r0
extension_adjust:
ldi r0,24
sub r4,r0
ldi r0,12
add r2,r0
jmp find_value
basic_adjust:
call patch_ptr
find_value:
add r4,r2
add r4,r2
ldi r3,6
mul r2,r3
ldi r3,0
ld r0,[r4]
lpm r1,[r2],limits+4
ldi r9,82
cmp r8,r9
jz decrease
add r0,r1
lpm r1,[r2],limits+2
cmp r0,r1
jle store_value
mov r0,r1
jmp store_value
decrease:
sub r0,r1
lpm r1,[r2],limits
cmp r0,r1
jge store_value
mov r0,r1
store_value:
ld r10,[r4]
st r0,[r4]
ld r1,[r6],fxpage
ldi r2,0
cmp r1,r2
jz changed_value
ldi r2,1
cmp r1,r2
jz set_fx
ldi r1,0x3330
st r1,[r6],song+2
jmp changed_value
set_fx:
ld r1,[r6],song+2
ldi r2,0x3130
cmp r1,r2
jnz keep_version
ldi r1,0x3230
st r1,[r6],song+2
keep_version:
ld r1,[r6],field
ldi r2,3
cmp r1,r2
jnz changed_value
push r10
call layout
pop r10
jz valid_ring
st r10,[r4]
ldi r10,full_message
jmp status
valid_ring:
; Effect selection starts with a useful audible mix.
ldi r0,100
st r0,[r4],2
st r0,[r4],4
st r0,[r4],6
st r0,[r4],8
changed_value:
call apply
call edited
call inspector
jmp header
edited:
ldi r0,1
st r0,[r6],dirty
ld r0,[r6],transport
ldi r1,0
cmp r0,r1
jnz done
ldi r0,stopped
st r0,[r6],message
ret

; Click a cell, the audition switch, a synth control or the on-screen piano.
mouse:
ld r0,[r12],BUTTONS-MODEL
ldi r1,1
and r0,r1
ld r1,[r6],touch
st r0,[r6],touch
cmp r0,r1
jz done
ldi r1,0
cmp r0,r1
jnz clicked
ld r0,[r6],held
ldi r1,512
cmp r0,r1
jz release
ret
clicked:
ld r8,[r12],MX-MODEL
ld r9,[r12],MY-MODEL
ldi r0,298
cmp r9,r0
jl click_grid
sub r9,r0
ldi r0,64
cmp r9,r0
jge done
ldi r0,152
cmp r8,r0
jl click_mode
sub r8,r0
ldi r0,476
cmp r8,r0
jge done
ldi r1,36
cmp r9,r1
jl lookup
add r8,r0
lookup:
ldi r9,0
lpmb r0,[r8],keymap
ldi r1,0
cmp r0,r1
jz done
mov r9,r0
dec r9
ldi r8,512
jmp play_key
click_mode:
ldi r0,12
cmp r8,r0
jl done
ldi r0,140
cmp r8,r0
jge done
ldi r0,32
cmp r9,r0
jl toggle_write
ret
click_grid:
ldi r0,70
sub r9,r0
jnc done
ldi r0,416
cmp r8,r0
jge click_field
ldi r0,52
sub r8,r0
jnc done
ldi r0,86
div r8,r0
ldi r0,4
cmp r8,r0
jge done
ldi r0,13
div r9,r0
ldi r0,16
cmp r9,r0
jge done
st r9,[r6],row
mov r1,r8
jmp select_track
click_field:
ldi r0,16
div r9,r0
call field_count
cmp r9,r0
jge done
st r9,[r6],field
call palette
ld r8,[r12],MX-MODEL
ldi r0,512
cmp r8,r0
jl done
ldi r0,536
cmp r8,r0
jl less
ldi r0,600
cmp r8,r0
jl done
ldi r0,628
cmp r8,r0
jge done
ldi r8,84
jmp adjust
less:
ldi r8,82
jmp adjust

; Palette slots identify individual keys, cells, row lamps and inspector fields.
palette:
ldi r0,0
st r0,[r12],PAL-MODEL
ldi r2,colors
ldi r3,0
ldi r4,124
reset_color:
lpm r0,[r2]
st r0,[r12],COLOR-MODEL
inc r2
inc r2
dec r4
jnz reset_color
ld r0,[r6],track
ldi r1,2
mul r0,r1
ldi r2,colors+4
add r2,r0
lpm r1,[r2]
ld r0,[r6],row
ldi r2,4
mul r0,r2
ld r2,[r6],track
add r0,r2
ldi r2,32
add r0,r2
call highlight
ld r0,[r6],field
ldi r2,112
add r0,r2
call highlight
ld r0,[r6],transport
ldi r2,0
cmp r0,r2
jz check_held
ld r0,[r6],step
ldi r2,96
add r0,r2
call highlight
check_held:
ld r0,[r6],held
ldi r2,0
cmp r0,r2
jz done
ld r0,[r6],lit_key
ldi r2,16
add r0,r2
highlight:
st r0,[r12],PAL-MODEL
st r1,[r12],COLOR-MODEL
ret

refresh:
call palette
call inspector
header:
ldi r8,278
ldi r9,16
ld r0,[r6],pattern
inc r0
call digit
ldi r8,286
ldi r9,16
ldi r10,slash
call print
ldi r8,294
ldi r9,16
ld r0,[r6],count
call digit
ldi r8,360
ldi r9,16
ld r0,[r6],bpm
call number
ldi r8,454
ldi r9,16
ld r10,[r6],message
call print
call monitor
ldi r8,88
ldi r9,338
ld r0,[r6],octave
call number
ldi r8,66
ldi r9,310
ld r0,[r6],writing
ldi r1,0
cmp r0,r1
ldi r10,audition
jz print
ldi r10,write_mode
jmp print

monitor:
ldi r8,560
ldi r9,16
ld r0,[r6],held
ldi r1,0
cmp r0,r1
jz idle
ldi r10,key_text
call print
ldi r8,592
ldi r9,16
ld r10,[r6],sounding
ldi r0,4
mul r10,r0
ldi r0,note_names
add r10,r0
jmp print
idle:
ld r0,[r6],dirty
cmp r0,r1
ldi r10,brand
jz print
ldi r10,modified
jmp print

inspector:
ldi r8,472
ldi r9,53
ld r11,[r6],track
mov r0,r11
inc r0
call number
call extras_ptr
call source_type
ldi r10,source_synth
jz source_label
ldi r10,source_pcm
source_label:
ldi r8,524
ldi r9,53
call print
ld r0,[r6],fxpage
ldi r1,0
cmp r0,r1
jz main_values
ldi r1,1
cmp r0,r1
jz extra_values
jmp control_values
main_values:
call patch_ptr
ldi r11,0
synth_values:
ldi r10,labels
call field_label
ld r0,[r4]
ldi r8,540
ldi r9,16
mul r9,r11
ldi r1,74
add r9,r1
ldi r1,2
cmp r11,r1
jge numeric
ldi r1,6
mul r0,r1
ldi r10,waves
add r10,r0
call print
jmp next_value
numeric:
ldi r1,4
cmp r11,r1
jz millis
inc r1
cmp r11,r1
jz millis
ldi r1,7
cmp r11,r1
jnz display_value
millis:
; Round samples to milliseconds using 441 samples per 20 ms.
ldi r1,441
mov r2,r0
div r0,r1
mod r2,r1
ldi r3,20
mul r0,r3
mul r2,r3
ldi r3,220
add r2,r3
div r2,r1
add r0,r2
display_value:
call number
next_value:
inc r4
inc r4
inc r11
ldi r0,12
cmp r11,r0
jnz synth_values
ret

field_label:
push r10
ldi r8,540
ldi r9,16
mul r9,r11
ldi r0,74
add r9,r0
ldi r10,blank_text
call print
pop r10
ldi r8,430
ldi r9,16
mul r9,r11
ldi r0,74
add r9,r0
mov r0,r11
ldi r1,12
mul r0,r1
add r10,r0
jmp print

control_values:
call control_ptr
ldi r1,3
cmp r0,r1
jnz control_start
ldi r1,16
add r4,r1
control_start:
ldi r11,0
control_row:
ld r10,[r6],fxpage
ldi r0,4
add r10,r0
ldi r0,144
mul r10,r0
ldi r0,labels
add r10,r0
call field_label
call field_count
cmp r11,r0
jge skip_control
ldi r9,16
mul r9,r11
ldi r0,74
add r9,r0
ldi r8,540
ld r0,[r4]
ldi r1,0
cmp r0,r1
jge positive
neg r0
push r0
push r9
ldi r10,minus_sign
call print
pop r9
pop r0
ldi r8,548
positive:
; Split large tune and envelope values into four decimal digits.
ldi r1,2048
cmp r0,r1
jl small_control
ldi r1,10000
cmp r0,r1
jge decimal_digit
ldi r1,1000
decimal_digit:
push r1
push r8
push r9
mov r2,r0
mod r2,r1
push r2
div r0,r1
call digit
pop r0
pop r9
pop r8
pop r1
ldi r2,8
add r8,r2
ldi r2,10
div r1,r2
jnz decimal_digit
jmp skip_control
small_control:
call number
skip_control:
inc r4
inc r4
inc r11
ldi r0,12
cmp r11,r0
jnz control_row
ret

extra_values:
ldi r11,0
extra_row:
ldi r10,labels+144
ld r0,[r4],6
ldi r1,144
mul r0,r1
add r10,r0
call field_label
ldi r8,540
ldi r9,16
mul r9,r11
ldi r0,74
add r9,r0
ldi r0,3
cmp r11,r0
jz fx_name
ldi r0,8
cmp r11,r0
jg empty_row
jz loop_value
mov r2,r11
add r2,r11
add r2,r4
ldi r3,16
ld r0,[r2]
jmp show_fx
loop_value:
call source_type
jz empty_row
ld r0,[r4],24
show_fx:
call number
jmp next_extra
fx_name:
ld r0,[r4],6
ldi r1,7
mul r0,r1
ldi r10,effect_names
add r10,r0
call print
jmp next_extra
empty_row:
ldi r10,blank_text
call print
next_extra:
inc r11
ldi r0,12
cmp r11,r0
jnz extra_row
ret

draw_grid:
ldi r8,0
call row_ptr
mov r4,r8
mov r5,r9
ldi r11,0
cell:
ldb r10,[r4]
ldi r0,4
mul r10,r0
ldi r1,note_names
add r10,r1
mov r8,r11
mov r9,r11
mod r8,r0
div r9,r0
ldi r0,86
mul r8,r0
ldi r0,82
add r8,r0
ldi r0,13
mul r9,r0
ldi r0,72
add r9,r0
call print
inc r4
inc r11
ldi r0,64
cmp r11,r0
jnz cell
ret

digit:
ldi r10,5
mul r10,r0
ldi r0,numbers+3
add r10,r0
jmp print
number:
ldi r10,5
mul r10,r0
ldi r0,numbers
add r10,r0
; INT 0 wants R8 = X, R9 = Y converted to global VRAM address.
print:
push r4
push r5
push r6
push r7
push r11
ldi r0,5
mul r9,r0
mov r1,r9
ldi r0,7
shl r1,r0
ldi r0,9
shr r9,r0
ldi r0,32
add r9,r0
add r8,r1
jnc print_now
inc r9
print_now:
ldi r11,0
int 0
pop r11
pop r7
pop r6
pop r5
pop r4
ret

colors:
.incbin "colors.pal"
limits:
.incbin "limits.bin"
rates:
.incbin "rates.bin"
pitches:
.incbin "pitches.bin"
step_table:
.incbin "steps.bin"
keymap:
.incbin "keys.bin"
numbers:
.incbin "numbers.bin"
note_names:
.incbin "notes.bin"
labels:
.incbin "labels.bin"
source_synth: .string "SYNTH  \0"
source_pcm: .string "SAMPLE \0"
effect_names: .string "OFF   \0DELAY \0REVERB\0CHORUS\0PHASER\0"
blank_text: .string "      \0"
page_lengths: .byte 12,9,8,9
minus_sign: .string "-\0"
piano_keys: .string "ZSXDCVGBHNJM"
waves: .string "SINE \0TRI  \0SAW  \0PULSE\0NOISE\0"
stopped: .string " STOPPED  \0"
playing_pat: .string " PATTERN  \0"
playing_song: .string "   SONG   \0"
readonly: .string "READ ONLY \0"
changed: .string "NEW MEDIA \0"
io_error: .string "SAVE ERROR\0"
saved: .string "  SAVED   \0"
slash: .string "/\0"
modified: .string "CHANGED\0"
key_text: .string "KEY \0"
brand: .string "FURY OS\0"
audition: .string "AUDITION\0"
write_mode: .string " WRITE  \0"
full_message: .string "FX BUFFER \0"
invalid: .string "CLOVERTRACKER / DISK OR SONG ERROR\0"
