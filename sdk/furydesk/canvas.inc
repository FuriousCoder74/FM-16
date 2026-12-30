; Shared indexed Prism canvas. See sdk/furydesk/README.md.
.equ commands,0x6800
.equ scanlines,0x2000
.equ palette_data,0x1000
.equ text_bank,214
.equ gpu_pending,232
; R6 points to a low DRAM string, R0 limits bytes. Advance R2.
draw_text:
ldi r5,16
jmp glyph_bank
draw_high_text:
ldi r5,17
glyph_bank:
st r5,[r10],text_bank
test r0,r0
jz no_text
push r6
push r7
mov r7,r1
mov r1,r0
letter:
ld r5,[r10],text_bank
mov r4,r6
ldb r0,[r4]
test r0,r0
jz end_name
ldi r4,32
sub r0,r4
jz blank_glyph
ldi r4,95
cmp r0,r4
jnc printable
ldi r0,63-32
printable:
ldi r4,3
shl r0,r4
add r0,r7
push r1
call stamp
pop r1
blank_glyph:
ldi r4,6
add r2,r4
inc r6
dec r1
jnz letter
end_name:
pop r7
pop r6
no_text:
ret

; Address in the back page for (R2,R3), independent of scanline bank crossings.
destination:
ld r4,[r10],content_y
add r4,r3
ldi r5,2
shl r4,r5
ldi r5,16
ld r1,[r4],scanlines+2
ld r4,[r4],scanlines
ld r5,[r10],content_x
add r5,r2
add r4,r5
jnc same_bank
inc r1
same_bank:
st r4,[r8],4
ld r5,[r10],page_bank
add r5,r1
st r5,[r8],6
ldi r5,640
st r5,[r8],12
ret

; R0 points to a transparent tile descriptor. Preserve x, y and R6:R7.
stamp:
mov r4,r0
ldi r5,16
ld r1,[r4],4
ld r5,[r4],6
mov r4,r1
crop:
st r4,[r8],8
st r5,[r8],10
push r0
call destination
pop r4
ldi r5,16
ld r0,[r4]
st r0,[r8],14
ld r0,[r4],2
st r0,[r8],16
ld r0,[r4],4
st r0,[r8],18
ldi r0,7
jmp emit
fill_area:
st r4,[r8],8
st r5,[r8],10
st r0,[r8],14
ldi r0,0
st r0,[r8],16
st r0,[r8],18
call destination
ldi r0,1
jmp emit
restore:
st r4,[r8],8
st r5,[r8],10
call destination
st r4,[r8],14
ldi r0,8
add r0,r1
st r0,[r8],16
st r5,[r8],18
ldi r0,2
emit:
st r0,[r8]
ldi r0,10
st r0,[r8],2
add r8,r0
add r8,r0
; Keep space for the next command and terminator even on a full desktop.
ldi r0,65536-24
cmp r8,r0
jnc emit_done
; Four dense 80-column transcripts can span several command lists.
; Submit each complete batch to the same back page, then flip only once.
flush_batch:
push r2
push r3
call submit_list
pop r3
pop r2
ldi r8,commands
emit_done:
ret

; Wait only when reusing the VRAM list. After DMA has read our DRAM
; buffer we can immediately start preparing the next batch.
submit_list:
ldi r0,commands
cmp r8,r0
jz emit_done
call wait_gpu
ldi r0,0
st r0,[r8]
ldi r1,2
st r1,[r8],2
ldi r2,commands-4
sub r8,r2
; DMA 2 uploads just this list into bank F. DMA 1 stays reserved for FuryOS.
ldi r2,commands
st r2,[r12],D2_SRC-MODEL
st r9,[r12],D2_SRC_H-MODEL
st r0,[r12],D2_DST-MODEL
ldi r2,47
st r2,[r12],D2_DST_H-MODEL
st r8,[r12],D2_LEN-MODEL
st r0,[r12],D2_LEN_H-MODEL
ldi r2,6
st r2,[r12],D2_STATUS-MODEL
ldi r2,32
st r2,[r12],ACK0-MODEL
ldi r2,5
st r2,[r12],D2_CTRL-MODEL
wait 32
ld r2,[r12],D2_STATUS-MODEL
cmp r2,r1
jnz quit
st r0,[r12],LIST-MODEL
ldi r2,15
st r2,[r12],LIST_H-MODEL
ldi r2,1
shr r8,r2
st r8,[r12],WORDS-MODEL
st r2,[r12],SUBMIT-MODEL
st r2,[r10],gpu_pending
ret

wait_gpu:
ld r2,[r10],gpu_pending
test r2,r2
jz emit_done
ldi r1,2
render_wait:
ld r3,[r12],GPU-MODEL
cmp r3,r2
jz render_wait
cmp r3,r1
jnz quit
ldi r0,0
st r0,[r10],gpu_pending
ret
