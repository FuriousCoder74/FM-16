; Sound. Voice 0 is the engine, voice 1 tire squeal or grass rumble,
; voice 2 effects and voice 3 short jingles played a note per step.
.section PRAM

init_sound:
 ldi r0,MASTER_VOL
 st r0,[r12],MASTER-MODEL
 ; engine: saw plus narrow pulse, a little low-pass growl
 ldi r0,0x32
 st r0,[r12],V0_WAVES-MODEL
 ldi r0,80
 st r0,[r12],V0_MIX-MODEL
 ldi r0,128
 st r0,[r12],V0_PAN-MODEL
 st r0,[r12],V1_PAN-MODEL
 st r0,[r12],V2_PAN-MODEL
 st r0,[r12],V3_PAN-MODEL
 ldi r0,0x20B0
 st r0,[r12],V0_FILTER-MODEL
 ldi r0,600
 st r0,[r12],V0_ATTACK-MODEL
 ldi r0,1
 st r0,[r12],V0_DECAY-MODEL
 ldi r0,1250
 st r0,[r12],V0_SUSTAIN-MODEL
 ldi r0,4000
 st r0,[r12],V0_RELEASE-MODEL
 ldi r0,0x0001
 st r0,[r12],X_INDEX-MODEL
 ldi r0,64
 st r0,[r12],X_DATA-MODEL
 ; jingles: pulse lead over a triangle
 ldi r0,0x13
 st r0,[r12],V3_WAVES-MODEL
 ldi r0,90
 st r0,[r12],V3_MIX-MODEL
 ldi r0,0
 st r0,[r12],V3_FILTER-MODEL
 ldi r0,60
 st r0,[r12],V3_ATTACK-MODEL
 ldi r0,4000
 st r0,[r12],V3_DECAY-MODEL
 ldi r0,1000
 st r0,[r12],V3_SUSTAIN-MODEL
 ldi r0,1800
 st r0,[r12],V3_RELEASE-MODEL
 ret

engine_on:
 ldi r0,1
 st r0,[r10],ENGINE-DRAM
 st r0,[r12],V0_GATE-MODEL
 ret

engine_off:
 ldi r0,0
 st r0,[r10],ENGINE-DRAM
 ldi r0,2
 st r0,[r12],V0_GATE-MODEL
 ret

; r0 = frequency word
sfx_beep:
 st r0,[r12],V2_FREQ_A-MODEL
 st r0,[r12],V2_FREQ_B-MODEL
 ldi r0,0x33
 st r0,[r12],V2_WAVES-MODEL
 ldi r0,0
 st r0,[r12],V2_MIX-MODEL
 st r0,[r12],V2_FILTER-MODEL
 st r0,[r12],V2_SUSTAIN-MODEL
 ldi r0,40
 st r0,[r12],V2_ATTACK-MODEL
 ldi r0,6000
 st r0,[r12],V2_DECAY-MODEL
 ldi r0,200
 st r0,[r12],V2_RELEASE-MODEL
 ldi r0,1
 st r0,[r12],V2_GATE-MODEL
 ret

sfx_crash:
 ldi r0,0x44
 st r0,[r12],V2_WAVES-MODEL
 ldi r0,3000*16
 st r0,[r12],V2_FREQ_A-MODEL
 st r0,[r12],V2_FREQ_B-MODEL
 ldi r0,0x2050
 st r0,[r12],V2_FILTER-MODEL
 ldi r0,20
 st r0,[r12],V2_ATTACK-MODEL
 ldi r0,30000
 st r0,[r12],V2_DECAY-MODEL
 ldi r0,0
 st r0,[r12],V2_SUSTAIN-MODEL
 ldi r0,400
 st r0,[r12],V2_RELEASE-MODEL
 ldi r0,1
 st r0,[r12],V2_GATE-MODEL
 ret

; r0 = jingle: pairs of frequency word and frames, ending with 0,0
play_jingle:
 st r0,[r10],JPTR-DRAM
 ldi r0,1
 st r0,[r10],JT-DRAM
 ret

sound_frame:
 ; engine pitch follows speed, a gear lower sounds higher
 ld r0,[r10],ENGINE-DRAM
 test r0,r0
 jz sf_skid
 ld r0,[r10],SPEED-DRAM
 ld r1,[r10],GEAR-DRAM
 test r1,r1
 jz sf_lo
 ldi r1,1
 shr r0,r1
sf_lo:
 ldi r1,1000
 add r0,r1
 st r0,[r12],V0_FREQ_A-MODEL
 mov r1,r0
 ldi r2,6
 shr r1,r2
 add r0,r1
 st r0,[r12],V0_FREQ_B-MODEL
sf_skid:
 ; 0 quiet, 1 squeal in a hard bend, 2 rumble on the grass
 ldi r3,0
 ld r0,[r10],STATE-DRAM
 ldi r1,ST_DRIVE
 cmp r0,r1
 jnz sf_skid_set
 ld r0,[r10],CRASH_T-DRAM
 test r0,r0
 jnz sf_skid_set
 ld r0,[r10],SPEED-DRAM
 ldi r1,400
 cmp r0,r1
 jnc sf_skid_set
 ld r1,[r10],OFFROAD-DRAM
 test r1,r1
 jz sf_squeal
 ldi r3,2
 jmp sf_skid_set
sf_squeal:
 ldi r1,1500
 cmp r0,r1
 jnc sf_skid_set
 ld r0,[r10],DRIFT-DRAM
 test r0,r0
 jge sf_dabs
 neg r0
sf_dabs:
 ldi r1,30
 cmp r0,r1
 jnc sf_skid_set
 ld r0,[r10],INPUT-DRAM
 ldi r1,IN_LEFT|IN_RIGHT
 test r0,r1
 jz sf_skid_set
 ldi r3,1
sf_skid_set:
 ld r0,[r10],SKID-DRAM
 cmp r0,r3
 jz sf_jingle
 st r3,[r10],SKID-DRAM
 test r3,r3
 jnz sf_skid_on
 ldi r0,2
 st r0,[r12],V1_GATE-MODEL
 jmp sf_jingle
sf_skid_on:
 ldi r0,300
 st r0,[r12],V1_ATTACK-MODEL
 ldi r0,1
 st r0,[r12],V1_DECAY-MODEL
 ldi r0,1500
 st r0,[r12],V1_RELEASE-MODEL
 ldi r1,1
 cmp r3,r1
 jnz sf_rumble
 ldi r0,0x33
 st r0,[r12],V1_WAVES-MODEL
 ldi r0,1100*16
 st r0,[r12],V1_FREQ_A-MODEL
 ldi r0,1166*16
 st r0,[r12],V1_FREQ_B-MODEL
 ldi r0,128
 st r0,[r12],V1_MIX-MODEL
 ldi r0,0
 st r0,[r12],V1_FILTER-MODEL
 ldi r0,500
 st r0,[r12],V1_SUSTAIN-MODEL
 jmp sf_skid_gate
sf_rumble:
 ldi r0,0x44
 st r0,[r12],V1_WAVES-MODEL
 ldi r0,1200*16
 st r0,[r12],V1_FREQ_A-MODEL
 st r0,[r12],V1_FREQ_B-MODEL
 ldi r0,0x0018
 st r0,[r12],V1_FILTER-MODEL
 ldi r0,1700
 st r0,[r12],V1_SUSTAIN-MODEL
sf_skid_gate:
 ldi r0,1
 st r0,[r12],V1_GATE-MODEL
sf_jingle:
 ld r0,[r10],JT-DRAM
 test r0,r0
 jz sf_done
 dec r0
 st r0,[r10],JT-DRAM
 jnz sf_done
 ld r4,[r10],JPTR-DRAM
 ldi r5,0
 lpm r0,[r4]
 lpm r1,[r4],2
 test r1,r1
 jz sf_end
 st r1,[r10],JT-DRAM
 ldi r2,4
 add r4,r2
 st r4,[r10],JPTR-DRAM
 test r0,r0
 jz sf_rest
 st r0,[r12],V3_FREQ_A-MODEL
 ldi r1,1
 shr r0,r1
 st r0,[r12],V3_FREQ_B-MODEL
 ldi r0,1
 st r0,[r12],V3_GATE-MODEL
 ret
sf_rest:
 ldi r0,2
 st r0,[r12],V3_GATE-MODEL
 ret
sf_end:
 ldi r0,2
 st r0,[r12],V3_GATE-MODEL
sf_done:
 ret

; Original jingles. Frequencies are hertz times 16.
jingle_lap:
.word 12544,6, 16744,6, 21096,6, 25088,16, 0,4, 0,0
jingle_finish:
.word 8372,8, 10548,8, 12544,8, 16744,14, 0,4, 12544,8, 16744,10, 21096,24, 0,4, 0,0
jingle_over:
.word 12544,10, 10548,10, 8372,10, 6272,28, 0,4, 0,0
