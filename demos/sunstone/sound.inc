; Sound. Voices 0 and 1 play the music (a lead and a bass line), voice 2
; the effects and voice 3 the jingles. Music rests while a jingle plays.
.section PRAM

init_sound:
 ldi r0,MASTER_VOL
 sr r0,MASTER
 ldi r0,128
 sr r0,V0_PAN
 sr r0,V2_PAN
 sr r0,V3_PAN
 ldi r0,150
 sr r0,V1_PAN
 ; lead: pulse with a triangle an octave down
 ldi r0,0x13
 sr r0,V0_WAVES
 ldi r0,70
 sr r0,V0_MIX
 ldi r0,0
 sr r0,V0_FILTER
 ldi r0,80
 sr r0,V0_ATTACK
 ldi r0,5000
 sr r0,V0_DECAY
 ldi r0,700
 sr r0,V0_SUSTAIN
 ldi r0,1500
 sr r0,V0_RELEASE
 ; bass: triangle
 ldi r0,0x11
 sr r0,V1_WAVES
 ldi r0,0
 sr r0,V1_MIX
 sr r0,V1_FILTER
 ldi r0,60
 sr r0,V1_ATTACK
 ldi r0,6000
 sr r0,V1_DECAY
 ldi r0,1300
 sr r0,V1_SUSTAIN
 ldi r0,1200
 sr r0,V1_RELEASE
 ; jingles: pulse over a triangle
 ldi r0,0x13
 sr r0,V3_WAVES
 ldi r0,90
 sr r0,V3_MIX
 ldi r0,0
 sr r0,V3_FILTER
 ldi r0,60
 sr r0,V3_ATTACK
 ldi r0,3000
 sr r0,V3_DECAY
 ldi r0,1200
 sr r0,V3_SUSTAIN
 ldi r0,2500
 sr r0,V3_RELEASE
 ldi r0,0xFFFF
 sv r0,MTRACK
 ret

; Start tune r0 (a MU_ number) unless it is already playing.
play_music:
 lv r1,MTRACK
 cmp r0,r1
 jz .done
 sv r0,MTRACK
 add r0,r0
 add r0,r0
 mov r4,r0
 ldi r5,0
 ldi r0,MUSIC
 add r4,r0
 lpm r0,[r4]
 lpm r1,[r4],2
 sv r0,MPA
 sv r0,MSA
 sv r1,MPB
 sv r1,MSB
 ldi r0,1
 sv r0,MTA
 sv r0,MTB
 ldi r0,2
 sr r0,V0_GATE
 sr r0,V1_GATE
.done:
 ret

; r0 = jingle: pairs of frequency word and frames, ending with 0,0
play_jingle:
 sv r0,JPTR
 ldi r0,1
 sv r0,JT
 ldi r0,2
 sr r0,V0_GATE
 sr r0,V1_GATE
 ret

sound_frame:
 call sfx_sweep
 call low_life
 lv r0,JT
 test r0,r0
 jnz jingle_step
 ; voice 0
 lv r0,MTA
 dec r0
 sv r0,MTA
 jnz .b
 lv r4,MPA
 lv r6,MSA
 call music_note
 sv r4,MPA
 sv r1,MTA
 test r0,r0
 jz .resta
 sr r0,V0_FREQ_A
 ldi r1,1
 shr r0,r1
 sr r0,V0_FREQ_B
 ldi r0,1
 sr r0,V0_GATE
 jmp .b
.resta:
 ldi r0,2
 sr r0,V0_GATE
.b:
 lv r0,MTB
 dec r0
 sv r0,MTB
 jnz .done
 lv r4,MPB
 lv r6,MSB
 call music_note
 sv r4,MPB
 sv r1,MTB
 test r0,r0
 jz .restb
 sr r0,V1_FREQ_A
 sr r0,V1_FREQ_B
 ldi r0,1
 sr r0,V1_GATE
 ret
.restb:
 ldi r0,2
 sr r0,V1_GATE
.done:
 ret

; Read the note at PRAM r4 (r6 = the tune's start, for looping). Returns
; r0 = frequency, r1 = frames, r4 = the next note.
music_note:
 ldi r5,0
 lpm r0,[r4]
 lpm r1,[r4],2
 test r1,r1
 jnz .ok
 ; the end: from the top, or silence
 mov r4,r6
 lpm r0,[r4]
 lpm r1,[r4],2
 test r1,r1
 jnz .ok
 ldi r1,60
 ldi r0,0
 ret
.ok:
 ldi r2,4
 add r4,r2
 ret

jingle_step:
 dec r0
 sv r0,JT
 jnz .done
 lv r4,JPTR
 ldi r5,0
 lpm r0,[r4]
 lpm r1,[r4],2
 test r1,r1
 jz .end
 sv r1,JT
 ldi r2,4
 add r4,r2
 sv r4,JPTR
 test r0,r0
 jz .rest
 sr r0,V3_FREQ_A
 ldi r1,1
 shr r0,r1
 sr r0,V3_FREQ_B
 ldi r0,1
 sr r0,V3_GATE
 ret
.rest:
 ldi r0,2
 sr r0,V3_GATE
 ret
.end:
 ldi r0,2
 sr r0,V3_GATE
 ; the music comes back where it was
 ldi r0,1
 sv r0,MTA
 sv r0,MTB
.done:
 ret

; A few beeps when life runs low.
low_life:
 lv r0,GSTATE
 ldi r1,GS_PLAY
 cmp r0,r1
 jnz .done
 lv r0,HP
 ldi r1,3
 cmp r0,r1
 jc .done
 lv r0,FRAME
 ldi r1,31
 and r0,r1
 jnz .done
 lv r0,SFXT
 test r0,r0
 jnz .done
 ldi r0,2600*16
 ldi r1,0
 ldi r2,3
 jmp sfx_tone
.done:
 ret

; ------------------------------------------------------------ effects
; A tone on voice 2: r0 = frequency, r1 = change per frame, r2 = frames,
; r3 = waves (as WAVES), r6 = decay.
sfx_tone:
 sv r0,SFXF
 sv r1,SFXD
 sv r2,SFXT
 sr r0,V2_FREQ_A
 sr r0,V2_FREQ_B
 ldi r0,0x33
 sr r0,V2_WAVES
 ldi r0,0
 sr r0,V2_MIX
 sr r0,V2_FILTER
 sr r0,V2_SUSTAIN
 ldi r0,20
 sr r0,V2_ATTACK
 ldi r0,2500
 sr r0,V2_DECAY
 ldi r0,200
 sr r0,V2_RELEASE
 ldi r0,1
 sr r0,V2_GATE
 ret

; Noise on voice 2: r0 = frequency, r1 = decay, r2 = filter.
sfx_noise:
 sr r0,V2_FREQ_A
 sr r0,V2_FREQ_B
 sr r2,V2_FILTER
 sr r1,V2_DECAY
 ldi r0,0
 sv r0,SFXT
 ldi r0,0x44
 sr r0,V2_WAVES
 ldi r0,0
 sr r0,V2_MIX
 sr r0,V2_SUSTAIN
 ldi r0,20
 sr r0,V2_ATTACK
 ldi r0,300
 sr r0,V2_RELEASE
 ldi r0,1
 sr r0,V2_GATE
 ret

sfx_sweep:
 lv r0,SFXT
 test r0,r0
 jz .done
 dec r0
 sv r0,SFXT
 jnz .go
 ldi r0,2
 sr r0,V2_GATE
 ret
.go:
 lv r0,SFXF
 lv r1,SFXD
 add r0,r1
 sv r0,SFXF
 sr r0,V2_FREQ_A
 sr r0,V2_FREQ_B
.done:
 ret

sfx_sword:
 ldi r0,4000*16
 ldi r1,0
 ldi r2,0x2060
 jmp sfx_noise_short
sfx_noise_short:
 sr r0,V2_FREQ_A
 sr r0,V2_FREQ_B
 sr r2,V2_FILTER
 ldi r0,0
 sv r0,SFXT
 ldi r0,0x44
 sr r0,V2_WAVES
 ldi r0,0
 sr r0,V2_MIX
 sr r0,V2_SUSTAIN
 ldi r0,10
 sr r0,V2_ATTACK
 ldi r0,1800
 sr r0,V2_DECAY
 ldi r0,100
 sr r0,V2_RELEASE
 ldi r0,1
 sr r0,V2_GATE
 ret
sfx_hit:
 ldi r0,700*16
 ldi r1,-40*16
 ldi r2,5
 jmp sfx_tone
sfx_kill:
 ldi r0,300*16
 ldi r1,40*16
 ldi r2,8
 jmp sfx_tone
sfx_hurt:
 ldi r0,500*16
 ldi r1,-30*16
 ldi r2,10
 jmp sfx_tone
sfx_clank:
 ldi r0,2200*16
 ldi r1,0
 ldi r2,3
 jmp sfx_tone
sfx_boom:
 ldi r0,900*16
 ldi r1,20000
 ldi r2,0x3040
 jmp sfx_noise
sfx_bow:
 ldi r0,1500*16
 ldi r1,-100*16
 ldi r2,5
 jmp sfx_tone
sfx_flame:
 ldi r0,1500*16
 ldi r1,9000
 ldi r2,0x2030
 jmp sfx_noise
sfx_drop:
 ldi r0,400*16
 ldi r1,0
 ldi r2,2
 jmp sfx_tone
sfx_pickup:
 ldi r0,1200*16
 ldi r1,200*16
 ldi r2,5
 jmp sfx_tone
sfx_door:
 ldi r0,200*16
 ldi r1,10*16
 ldi r2,12
 jmp sfx_tone
sfx_stairs:
 ldi r0,800*16
 ldi r1,-40*16
 ldi r2,14
 jmp sfx_tone
sfx_tick:
 ldi r0,1800*16
 ldi r1,0
 ldi r2,2
 jmp sfx_tone
sfx_type:
 lv r0,FRAME
 ldi r1,3
 and r0,r1
 jnz .done
 ldi r0,1100*16
 ldi r1,0
 ldi r2,1
 jmp sfx_tone
.done:
 ret
sfx_secret:
 ldi r0,JG_SECRET&65535
 jmp play_jingle
