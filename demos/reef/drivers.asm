; FuryCC near ABI. R6:R7 frame, R12:R13 MMIO base.
asm_file:
mov r4,r2
mov r2,r1
ldi r3,16
int 3
ret
asm_clear:
ldi r3,16
mov r4,r0
ldi r5,16
asm_fill_loop:
st r2,[r4]
inc r4
inc r4
dec r1
jnz asm_fill_loop
ret
; UI map at near 4000h. Each entry is a tile and a zero attribute.
asm_text:
push r8
mov r4,r2
ldi r5,16
ldi r2,320
mul r1,r2
add r0,r0
add r0,r0
add r0,r1
ldi r2,16384
add r0,r2
ldi r1,16
ldi r8,4
asm_char:
ldb r2,[r4]
test r2,r2
jz asm_done
add r2,r3
st r2,[r0]
inc r4
add r0,r8
jmp asm_char
asm_done:
pop r8
ret

asm_box:
push r8
push r9
; x,y,width,height*256+tile
ldi r4,320
mul r1,r4
add r0,r0
add r0,r0
add r0,r1
ldi r4,16384
add r0,r4
ldi r1,16
ldi r4,8
mov r5,r3
shr r5,r4
ldi r4,255
and r3,r4
ldi r8,4
ldi r9,320
mov r10,r2
mul r10,r8
sub r9,r10
asm_row:
mov r10,r2
asm_col:
st r3,[r0]
add r0,r8
dec r10
jnz asm_col
add r0,r9
dec r5
jnz asm_row
pop r9
pop r8
ret

asm_wipe:
; DMA0 fixed word -> near map
ldi r0,32384
ldi r1,16
ldi r2,0
st r2,[r0]
st r0,[r12],D0_SRC-MODEL
st r1,[r12],D0_SRC_H-MODEL
st r1,[r12],D0_DST_H-MODEL
ldi r0,16384
st r0,[r12],D0_DST-MODEL
ldi r0,16000
st r0,[r12],D0_LEN-MODEL
st r2,[r12],D0_LEN_H-MODEL
ldi r0,8
st r0,[r12],ACK0-MODEL
ldi r0,13
st r0,[r12],D0_CTRL-MODEL
wait 8
ret

asm_stream:
; first sector,count,low,bank
st r0,[r12],LBA-MODEL
st r1,[r12],SECTORS-MODEL
st r2,[r12],TARGET-MODEL
st r3,[r12],TARGET_H-MODEL
ldi r0,0
st r0,[r12],SECTORS_H-MODEL
ldi r0,2
st r0,[r12],CHANNEL-MODEL
ldi r0,512
st r0,[r12],ACK0-MODEL
ldi r0,4097
st r0,[r12],DISK-MODEL
wait 512
ld r0,[r12],DISK_STATUS-MODEL
ldi r1,2
sub r0,r1
ret

asm_palette:
mov r2,r0
ldi r3,16
ldi r0,0
st r0,[r12],PAL-MODEL
ldi r4,256
asm_colors:
ld r0,[r2]
st r0,[r12],COLOR-MODEL
inc r2
inc r2
dec r4
jnz asm_colors
ret

asm_crc:
; CRC-16/CCITT over words, most significant bit first
mov r2,r0
ldi r3,16
ldi r0,65535
ldi r4,4129
asm_each:
ld r5,[r2]
xor r0,r5
ldi r5,16
asm_bit:
add r0,r0
jnc asm_skip
xor r0,r4
asm_skip:
dec r5
jnz asm_bit
inc r2
inc r2
dec r1
jnz asm_each
ret
asm_icon:
ldi r4,320
mul r1,r4
add r0,r0
add r0,r0
add r0,r1
ldi r4,16384
add r0,r4
ldi r1,16
st r2,[r0]
inc r2
st r2,[r0],4
inc r2
st r2,[r0],320
inc r2
st r2,[r0],324
ret

; DMA3 copies one non-near bank to private DRAM 11h. Sum and cumulative
; sum modulo 65536 detect damaged sectors and reordering.
asm_verify:
push r8
push r9
push r10
mov r10,r1
ldi r1,0
st r1,[r12],D3_SRC-MODEL
st r0,[r12],D3_SRC_H-MODEL
st r1,[r12],D3_DST-MODEL
st r1,[r12],D3_LEN-MODEL
ldi r0,17
st r0,[r12],D3_DST_H-MODEL
ldi r0,1
st r0,[r12],D3_LEN_H-MODEL
ldi r0,64
st r0,[r12],ACK0-MODEL
ldi r0,5
st r0,[r12],D3_CTRL-MODEL
wait 64
ld r0,[r12],D3_ERR-MODEL
test r0,r0
jnz asm_verified
ldi r2,0
ldi r3,17
ldi r4,0
ldi r5,0
ldi r8,2
asm_sum:
ld r9,[r2]
add r4,r9
add r5,r4
add r2,r8
jnz asm_sum
mov r2,r10
ldi r3,16
ld r0,[r2]
xor r0,r4
ld r1,[r2],2
xor r1,r5
or r0,r1
asm_verified:
pop r10
pop r9
pop r8
ret

; i, x, y, batch. Words 0,1=count and priority, 2..9=bands,
; 10=peak art fetches, 12..27=map pair. First sprite at byte 56.
asm_actor:
ldi r5,-32
cmp r1,r5
jl actor_cull
cmp r2,r5
jl actor_cull
ldi r5,671
cmp r1,r5
jg actor_cull
ldi r5,431
cmp r2,r5
jg actor_cull
mov r4,r3
ldi r5,16
ld r3,[r4]
ldi r10,64
cmp r3,r10
jge actor_cull
add r3,r3
add r3,r3
ldi r10,376
sub r10,r3
ld r11,[r4],20
cmp r11,r10
jg actor_cull
push r6
push r7
push r0
ldi r6,0x79
ldi r7,32
cmp r0,r7
jl actor_size
; 40 = reel bead, 41 = harbor compass, 64..191 = foam.
ldi r3,40
cmp r0,r3
jz actor_dot
jg actor_small
ldi r3,38
cmp r0,r3
jz actor_dot
jg actor_size
ldi r3,34
cmp r0,r3
jz actor_size
ldi r3,37
cmp r0,r3
jz actor_size
actor_small:
ldi r6,0x51
ldi r7,16
jmp actor_size
actor_dot:
ldi r6,0x29
ldi r7,8
actor_size:
sub r1,r7
sub r2,r7
; The visible 64-pixel span touches one or two consecutive bands.
mov r0,r2
ldi r3,0
cmp r0,r3
jge actor_top
mov r0,r3
actor_top:
ldi r3,6
shr r0,r3
add r0,r0
add r0,r4
push r1
push r2
mov r1,r7
add r1,r7
dec r1
add r2,r1
cmp r2,r8
jge actor_bottom
mov r2,r8
actor_bottom:
shr r2,r3
add r2,r2
add r2,r4
ldi r1,16
ldi r3,16
ldi r11,1
shr r7,r11
ld r11,[r0],4
add r11,r7
cmp r11,r10
jg actor_reject
push r11
ld r11,[r2],4
add r11,r7
cmp r11,r10
jg actor_reject_extra
st r11,[r2],4
pop r7
st r7,[r0],4
cmp r7,r11
jge actor_peak
mov r7,r11
actor_peak:
ld r10,[r4],20
cmp r10,r7
jge actor_accept
st r7,[r4],20
actor_accept:
pop r2
pop r1
pop r0
ld r7,[r4],2
add r6,r7
ld r7,[r4]
mov r10,r7
inc r7
st r7,[r4]
ldi r11,4
shl r10,r11
add r4,r10
st r1,[r4],58
st r2,[r4],60
st r8,[r4],66
ldi r10,40
cmp r0,r10
jl actor_standard
ldi r10,64
cmp r0,r10
jl actor_detail
; Indexed4 bank 2. Headings 8..15 reuse 0..7 flipped on both axes.
ldi r10,0x1000
or r6,r10
ldi r10,128
cmp r0,r10
jl actor_foam
ldi r10,6
or r6,r10
actor_foam:
ldi r10,512
st r10,[r4],66
ldi r10,63
and r0,r10
ldi r10,9
shl r0,r10
jmp actor_aux
actor_detail:
ldi r10,40
sub r0,r10
ldi r10,10
shl r0,r10
ldi r10,32768
add r0,r10
actor_aux:
ldi r10,15
st r10,[r4],64
jmp actor_store
actor_standard:
mov r10,r0
shr r10,r11
ldi r11,9
add r10,r11
st r10,[r4],64
ldi r11,12
shl r0,r11
actor_store:
st r6,[r4],56
st r0,[r4],62
pop r7
pop r6
actor_cull:
ret
actor_reject_extra:
pop r0
actor_reject:
pop r0
pop r0
pop r0
pop r7
pop r6
ret

; The 18x18 reel maps share a deduplicated indexed8 atlas in bank 15.
asm_dial:
add r0,r0
ldi r1,dial_indices
add r0,r1
ldi r1,0
lpm r2,[r0]
ldi r0,dial_indices
add r0,r2
push r0
ldi r0,dial_indices+64
ldi r1,0
ldi r2,16384+14*320+31*4
ldi r3,16
ldi r4,18
dial_row:
ldi r5,18
dial_col:
lpm r10,[r0]
st r10,[r2]
inc r0
inc r0
ldi r11,4
add r2,r11
dec r5
jnz dial_col
ldi r11,248
add r2,r11
dec r4
jnz dial_row
pop r0
dial_patch:
lpm r2,[r0]
cmp r2,r1
jz dial_done
inc r0
inc r0
lpm r10,[r0]
st r10,[r2]
inc r0
inc r0
jmp dial_patch
dial_done:
ret
