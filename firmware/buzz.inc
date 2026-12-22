; ROM prompt only. Timer 0 drives a pair of 100 ms pulses, 80 ms apart
; from release to retrigger. State and saved patch live above loader scratch.
.equ cue_state,0xfe00
.equ cue_on,2400000
.equ cue_gap,1920000
.equ cue_retry,240000
disk_buzz:
di
ldi r6,cue_state
ldi r7,19
ld r0,[r6]
ldi r1,0
cmp r0,r1
jnz cue_busy
; The first timer tick arms playback. Coalesce errors while already sounding.
ldi r0,1
st r0,[r6]
st r0,[r6],0xfd04-cue_state
ldi r0,256
st r0,[r12],ACK0-MODEL
st r0,[r12],MASK0-MODEL
ldi r0,cue_retry&65535
ldi r1,cue_retry>>16
call cue_timer
cue_busy:
ei
ret

cue_timer:
st r0,[r12],TIMER0-MODEL
st r1,[r12],PERIOD_H0-MODEL
ldi r0,1
st r0,[r12],TIMER_CTL0-MODEL
ret

cue_irq:
push r0
push r1
push r2
push r3
push r4
push r5
push r6
push r7
ldi r0,256
st r0,[r12],ACK0-MODEL
st r0,[r12],TIMER_STATUS0-MODEL
ldi r6,cue_state
ldi r7,19
ld r0,[r6]
dec r0
jz cue_first
dec r0
jz cue_pause
dec r0
jz cue_second
dec r0
jz cue_release
jmp cue_restore

cue_first:
; The boot score releases at sample 44100 and fades over 6615 samples.
ld r0,[r12],SAMPLES_H-MODEL
ldi r1,0
cmp r0,r1
jnz cue_patch
ld r0,[r12],SAMPLES-MODEL
ldi r1,50715
cmp r0,r1
jc cue_patch
ldi r0,cue_retry&65535
ldi r1,cue_retry>>16
jmp cue_arm
cue_patch:
; Save MASTER and voice 0 from GATE through FILTER.
ld r0,[r12],MASTER-MODEL
st r0,[r6],2
ldi r2,V0_GATE&65535
ldi r3,242
ldi r4,cue_state+4
ldi r5,19
cue_save_word:
ld r0,[r2]
st r0,[r4]
inc r2
inc r2
inc r4
inc r4
ldi r1,V0_DRIVE&65535
cmp r2,r1
jnz cue_save_word

ldi r0,208
st r0,[r12],MASTER-MODEL
ldi r0,143*16
st r0,[r12],V0_FREQ_A-MODEL
ldi r0,161*16
st r0,[r12],V0_FREQ_B-MODEL
ldi r0,0x33
st r0,[r12],V0_WAVES-MODEL
ldi r0,128
st r0,[r12],V0_PAN-MODEL
ldi r0,64
st r0,[r12],V0_FILTER-MODEL
ldi r0,44
st r0,[r12],V0_ATTACK-MODEL
ldi r0,0
st r0,[r12],V0_DECAY-MODEL
ldi r0,2047
st r0,[r12],V0_SUSTAIN-MODEL
ldi r0,110
st r0,[r12],V0_RELEASE-MODEL
ldi r0,2
jmp cue_note
cue_second:
ldi r0,4
cue_note:
st r0,[r6]
ldi r0,0x21
st r0,[r12],V0_GATE-MODEL
ldi r0,cue_on&65535
ldi r1,cue_on>>16
jmp cue_arm
cue_pause:
ldi r0,3
st r0,[r6]
ldi r0,cue_gap&65535
ldi r1,cue_gap>>16
jmp cue_off
cue_release:
ldi r0,5
st r0,[r6]
; Allow the last 110 samples of release to finish before restoring the patch.
ldi r0,cue_retry&65535
ldi r1,cue_retry>>16
cue_off:
ldi r2,0x22
st r2,[r12],V0_GATE-MODEL
cue_arm:
call cue_timer
jmp cue_return

cue_restore:
ld r0,[r6],2
st r0,[r12],MASTER-MODEL
ldi r2,V0_GATE&65535
ldi r3,242
ldi r4,cue_state+4
ldi r5,19
cue_restore_word:
ld r0,[r4]
st r0,[r2]
inc r2
inc r2
inc r4
inc r4
ldi r1,V0_DRIVE&65535
cmp r2,r1
jnz cue_restore_word
call cue_stop
cue_return:
pop r7
pop r6
pop r5
pop r4
pop r3
pop r2
pop r1
pop r0
iret

cue_stop:
ldi r0,0
st r0,[r6],0xfd04-cue_state
st r0,[r6]
st r0,[r12],MASK0-MODEL
st r0,[r12],TIMER_CTL0-MODEL
st r0,[r12],TIMER0-MODEL
st r0,[r12],PERIOD_H0-MODEL
st r0,[r12],TIMER_STATUS0-MODEL
ldi r0,256
st r0,[r12],ACK0-MODEL
st r0,[r12],ACK1-MODEL
ret

; A successful launch cancels an unstarted cue or lets a playing one
; finish before the application takes ownership of Clover and the timer.
cue_handoff:
di
ldi r6,cue_state
ldi r7,19
ld r0,[r6]
ldi r1,1
cmp r0,r1
jl return
jz cue_stop
ei
ldi r0,128
st r0,[r12],ACK0-MODEL
wait 128
jmp cue_handoff
