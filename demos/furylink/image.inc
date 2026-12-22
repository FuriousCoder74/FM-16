; Common camera / scanner layout. Low DRAM 0..511 state, 512..1023
; file header, 1024..65535 staging. INT 3 reserves bank 18 and DMA 1.
.equ panel_name,64
.equ slot_name,80
.equ header,512
.equ stage_buf,1024
.equ generation,0
.equ light_word,40
; R10:R11 stays at the base of bank 16.
panel:
ldi r12,0
ldi r13,242
ldi r10,0
ldi r11,16
ld r0,[r12],MEDIA_GEN-MODEL
st r0,[r10],generation
ldi r2,panel_name
ldi r3,16
ldi r0,0
int 3
test r0,r0
jnz fatal_io
ldi r8,0
ldi r9,32
panel_half:
ldi r2,stage_buf
ldi r3,16
ldi r4,64000
ldi r0,1
int 3
test r0,r0
jnz fatal_io
ldi r2,stage_buf
ldi r3,16
mov r4,r8
mov r5,r9
ldi r0,64000
call copy_words
test r8,r8
jnz panel_done
ldi r8,64000
jmp panel_half
panel_done:
ldi r0,4
int 3
ldi r0,5
ldi r2,2
int 4
ret
fatal_io:
int 1

; DMA 2. R2:R3 source, R4:R5 destination, R0 byte count.
copy_words:
st r2,[r12],D2_SRC-MODEL
st r3,[r12],D2_SRC_H-MODEL
ldi r1,5
jmp dma_go
read_card:
ldi r1,14
add r1,r6
st r1,[r12],D2_SRC-MODEL
st r7,[r12],D2_SRC_H-MODEL
ldi r1,13
dma_go:
st r0,[r12],D2_LEN-MODEL
ldi r0,0
st r0,[r12],D2_LEN_H-MODEL
st r4,[r12],D2_DST-MODEL
st r5,[r12],D2_DST_H-MODEL
ldi r0,32
st r0,[r12],ACK0-MODEL
st r1,[r12],D2_CTRL-MODEL
wait 32
ld r0,[r12],D2_ERR-MODEL
test r0,r0
ret

; R0 = RGB565, R1 = panel offset in bytes. Four scanline lamp.
lamp:
push r2
push r3
push r4
push r5
push r6
st r0,[r10],light_word
mov r4,r1
ldi r5,32
ldi r2,light_word
ldi r3,16
st r2,[r12],D2_SRC-MODEL
st r3,[r12],D2_SRC_H-MODEL
ldi r6,4
lamp_loop:
ldi r0,88
ldi r1,13
call dma_go
ldi r0,640
add r4,r0
dec r6
jnz lamp_loop
pop r6
pop r5
pop r4
pop r3
pop r2
ret
; The lamps stay in the first VRAM bank.
fault_lamp:
ldi r0,0xf940
ldi r1,97*640+508
jmp lamp
saved_lamp:
ldi r0,0x67eb
ldi r1,72*640+508
jmp lamp
reset_lamps:
ldi r0,0x0907
ldi r1,72*640+508
call lamp
ldi r0,0x0907
ldi r1,97*640+508
jmp lamp

; Validate media generation and expected preallocated size in R8:R9.
open_slot:
ld r0,[r12],MEDIA_GEN-MODEL
ld r1,[r10],generation
cmp r0,r1
jnz slot_return
ldi r2,slot_name
ldi r3,16
ldi r0,0
int 3
test r0,r0
jnz slot_return
cmp r1,r8
jnz slot_return
cmp r2,r9
slot_return:
ret
; Invalidate before replacing. Publish the final header after payload.
invalidate:
ldi r0,0
st r0,[r10],header
jmp write_header
commit_header:
push r0
ldi r0,3
ldi r2,0
ldi r3,0
int 3
pop r1
test r0,r0
jnz slot_return
st r1,[r10],header
write_header:
ldi r0,2

ldi r2,header
ldi r3,16
ldi r4,512
int 3
test r0,r0
ret
close_file:
ldi r0,4
int 3
test r0,r0
ret
