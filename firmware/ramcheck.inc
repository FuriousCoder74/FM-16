; One 16 KiB block per VBLANK. Probe one aligned word, save its old
; contents, verify complementary patterns, and restore it before drawing.
; R10 = KiB checked, R11 = fast mode. The ROM owns DMA 3 during POST.
.equ probe_buffer,0xfe00
.equ total_kib,256+256+1024+128
ram_check:
ldi r10,0
ldi r11,0
ldi r0,2
st r0,[r12],D3_LEN-MODEL
ldi r0,27
st r0,[r12],KEY_INDEX-MODEL
check_next:
ld r0,[r12],KEY_DOWN-MODEL
or r11,r0
jnz check_now
ldi r0,128
st r0,[r12],ACK0-MODEL
wait 128
check_now:
; Translate the cumulative KiB index to an address pair. Use offset
; 0x3800 inside each block, clear of scratch, stack and Clover's score.
mov r4,r10
ldi r0,10
shl r4,r0
ldi r0,0x3800
add r4,r0
mov r5,r10
ldi r0,6
shr r5,r0
ldi r0,256
cmp r10,r0
jl probe_program
ldi r0,512
cmp r10,r0
jl probe_data
ldi r0,24
jmp probe_bank
probe_data:
ldi r0,12
probe_bank:
add r5,r0
jmp probe_start
probe_program:
ldi r0,0
st r0,[r12],PROTECT-MODEL
probe_start:
ldi r6,probe_buffer
ldi r7,19
call probe_read
mov r2,r0
ldi r3,0
ldi r0,0x55aa
call probe_test
ldi r0,0xaa55
call probe_test
mov r0,r2
call probe_write
ldi r0,1
st r0,[r12],PROTECT-MODEL
ldi r0,0
cmp r3,r0
jnz check_failed

ldi r0,16
add r10,r0
ldi r0,total_kib
cmp r10,r0
jz check_done
ldi r0,0
cmp r11,r0
jnz check_next
call count_digits
jmp check_next
check_done:
; Leave DMA 3 as it was at reset. Guest programs may rely on zero
; address halves and must not inherit a pending DMA completion.
ldi r0,0
st r0,[r6]
st r0,[r12],D3_SRC-MODEL
st r0,[r12],D3_SRC_H-MODEL
st r0,[r12],D3_DST-MODEL
st r0,[r12],D3_DST_H-MODEL
st r0,[r12],D3_LEN-MODEL
st r0,[r12],D3_CTRL-MODEL
ldi r0,6
st r0,[r12],D3_STATUS-MODEL
ldi r0,64
st r0,[r12],ACK0-MODEL
st r0,[r12],ACK1-MODEL
call count_digits
ldi r10,check_ok&65535
call print
ret
check_failed:
call count_digits
ldi r10,check_error&65535
call print
halt

probe_test:
push r0
call probe_write
call probe_read
pop r1
xor r0,r1
or r3,r0
ret
probe_read:
ldi r0,4
cmp r5,r0
jge probe_dma_read
lpm r0,[r4]
ret
probe_dma_read:
st r4,[r12],D3_SRC-MODEL
st r5,[r12],D3_SRC_H-MODEL
st r6,[r12],D3_DST-MODEL
st r7,[r12],D3_DST_H-MODEL
call probe_dma
ld r0,[r6]
ret
probe_write:
st r0,[r6]
st r6,[r12],D3_SRC-MODEL
st r7,[r12],D3_SRC_H-MODEL
st r4,[r12],D3_DST-MODEL
st r5,[r12],D3_DST_H-MODEL
probe_dma:
ldi r0,64
st r0,[r12],ACK0-MODEL
ldi r0,5
st r0,[r12],D3_CTRL-MODEL
wait 64
ld r0,[r12],D3_ERR-MODEL
or r3,r0
ret

; Repaint only the four decimal cells, right aligned at column 13.
count_digits:
ldi r8,(144*640+32+10*8)&65535
ldi r9,33
mov r2,r10
ldi r3,10
ldi r4,4
extract_digit:
mov r0,r2
mod r0,r3
div r2,r3
ldi r1,48
add r0,r1
push r0
dec r4
jnz extract_digit
pop r0
call glyph
pop r0
call glyph
pop r0
call glyph
pop r0
call glyph
ret
