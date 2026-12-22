; Clover fanfare. Frequency words use 1/16 Hz, time uses 22050 Hz samples.
.equ beat,8820
chime:
ldi r0,225
st r0,[r12],MASTER-MODEL
ldi r4,V0_GATE&65535
ldi r5,242
ldi r6,4
ldi r2,timbres&65535
ldi r3,240
patch:
lpm r0,[r2]
st r0,[r4],28
lpm r0,[r2],2
st r0,[r4],6
lpm r0,[r2],4
st r0,[r4],8
lpm r0,[r2],6
st r0,[r4],34
ldi r0,8
add r2,r0
ldi r0,265
st r0,[r4],24
ldi r0,6615
st r0,[r4],26
ldi r0,3308
st r0,[r4],30
ldi r0,1597
st r0,[r4],32
ldi r0,48
add r4,r0
dec r6
jnz patch
ldi r0,score&65535
st r0,[r12],D2_SRC-MODEL
ldi r0,240
st r0,[r12],D2_SRC_H-MODEL
ldi r0,48
st r0,[r12],D2_DST_H-MODEL
ldi r0,score_end-score
st r0,[r12],D2_LEN-MODEL
ldi r0,5
st r0,[r12],D2_CTRL-MODEL
wait 32
ldi r0,1
st r0,[r12],PLAY-MODEL
ret
; A/B waveforms, B mix, pan, low-pass coefficient.
timbres:
.word 0x21,56,112,85    ; triangle + saw bass
.word 0x01,76,42,96     ; triangle + sine
.word 0x30,40,214,76    ; sine + pulse
.word 0x30,68,144,112   ; brighter lead

; Delta low/high, voice*256 + opcode, pitch. Retune without resetting
; phase at chord changes. The inner G4 rings through the resolution.
score:
; F3 C4 F4 A4
.word beat,0,1,2794
.word 0,0,257,4186
.word 0,0,513,5588
.word 0,0,769,7040
; G3 D4 G4 B4
.word beat,0,3,3136
.word 0,0,259,4699
.word 0,0,515,6272
.word 0,0,771,7902
; C3 E4 G4 C5
.word beat,0,3,2093
.word 0,0,259,5274
.word 0,0,771,8372
; Release together after two beats.
.word 2*beat,0,2,0
.word 0,0,258,0
.word 0,0,514,0
.word 0,0,770,0
.word 0,0,0,0
score_end:
