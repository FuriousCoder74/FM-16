; Near DRAM. Core 1 uses the SDK workspace and builds the scene from
; P_LIST. Core 0 has its own page/cursor at +64/+96 and builds the HUD
; above the scene. DMA packs both ranges together in Prism bank zero.
.equ HUD_STATE,64
asm_hud:
ldi r10,HUD_STATE
ldi r11,16
st r0,[r10],P_PAGE
ldi r0,HUD_BASE
st r0,[r10],32
ret
asm_sin:
call p3d_sin
ldi r1,8
sar r0,r1
ret
; The scene has no terminator in DRAM. All scene opcodes carry a word
; length at +2 and a destination bank at +6. HUD commands are separate.
asm_retarget:
ldi r10,0
ldi r11,16
st r0,[r10],P_PAGE
ld r1,[r10],32
ldi r2,P_LIST
ldi r3,16
retarget_next:
st r0,[r2],6
ld r4,[r2],2
add r4,r4
add r2,r4
cmp r2,r1
jl retarget_next
ret

asm_begin:
ldi r10,0
ldi r11,16
st r0,[r10],P_PAGE
ldi r0,P_LIST
st r0,[r10],32
ldi r0,160
st r0,[r10],P_CX
ldi r0,76
st r0,[r10],P_CY
ret
; offset, width, height, ink. Negative ink selects the LUT.
asm_rect:
ldi r10,HUD_STATE
jmp rect_start
asm_scene_rect:
ldi r10,0
rect_start:
push r8
ldi r11,16
ld r8,[r10],32
ldi r4,HUD_END-28
cmp r8,r4
jc rect_done
st r0,[r8],4
ld r0,[r10],P_PAGE
st r0,[r8],6
st r1,[r8],8
st r2,[r8],10
ldi r0,320
st r0,[r8],12
ldi r1,10
st r1,[r8],2
ldi r1,0
cmp r3,r1
jl rect_field
st r3,[r8],14
st r1,[r8],16
st r1,[r8],18
inc r1
jmp rect_op
rect_field:
; The only negative ink is the full viewport Bayer COMBINE.
st r1,[r8],14
st r0,[r8],18
neg r3
st r3,[r8],16
dec r3
mov r1,r3
rect_op:
st r1,[r8]
ldi r1,20
add r8,r1
st r8,[r10],32
rect_done:
pop r8
ret

; offset, string, font bank (0..4). Newline advances ten pixels.
asm_type:
push r6
push r7
push r8
ldi r10,HUD_STATE
ldi r11,16
ld r8,[r10],32
mov r6,r1
ldi r7,16
mov r3,r0
ldi r4,13
shl r2,r4
type_loop:
ldb r4,[r6]
inc r6
test r4,r4
jz type_done
ldi r5,10
cmp r4,r5
jnz type_print
ldi r5,3200
add r3,r5
mov r0,r3
jmp type_loop
type_print:
; Both font sizes have transparent spaces. Advance without a blit.
ldi r5,32
cmp r4,r5
jnz type_glyph
ldi r5,32768
cmp r2,r5
ldi r5,6
jnz type_space
add r5,r5
type_space:
add r0,r5
jmp type_loop
type_glyph:
ldi r5,HUD_END-24
cmp r8,r5
jc type_done
ldi r5,7
st r5,[r8]
ldi r5,10
st r5,[r8],2
st r0,[r8],4
ld r5,[r10],P_PAGE
st r5,[r8],6
ldi r5,5
st r5,[r8],16
ldi r5,320
st r5,[r8],12
ldi r5,32768
cmp r2,r5
jz type_big
ldi r5,6
shl r4,r5
add r0,r5
st r5,[r8],8
inc r5
st r5,[r8],10
inc r5
jmp type_next
type_big:
ldi r5,8
shl r4,r5
ldi r5,12
add r0,r5
st r5,[r8],8
ldi r5,14
st r5,[r8],10
ldi r5,16
type_next:
st r5,[r8],18
add r4,r2
st r4,[r8],14
ldi r5,20
add r8,r5
jmp type_loop
type_done:
st r8,[r10],32
pop r8
pop r7
pop r6
ret

; Camera-aligned relief triangles. Each vertex is a local XYZ triple.
; Double all coordinates near the eye to keep the Prism3D near plane.
asm_model:
push r6
push r7
push r8
ldi r10,0
ldi r11,16
ld r8,[r10],32
st r0,[r10],34
st r1,[r10],36
mov r4,r2
ldi r5,8
sar r4,r5
st r4,[r10],44
ldi r4,255
and r2,r4
st r2,[r10],38
add r3,r3
ldi r0,model_table
add r0,r3
ldi r1,0
lpm r2,[r0]
st r2,[r10],40
model_face:
ldi r0,HUD_BASE-48
cmp r8,r0
jc model_done
ld r4,[r10],40
ldi r5,0
lpm r0,[r4]
test r0,r0
jz model_done
ld r1,[r10],38
add r0,r1
st r0,[r10],42
inc r4
inc r4
ldi r6,P_XY
model_vertex:
lpm r0,[r4]
lpm r1,[r4],2
lpm r2,[r4],4
ld r3,[r10],44
add r1,r3
ldi r3,6
add r4,r3
ld r3,[r10],34
add r0,r3
ld r3,[r10],36
add r2,r3
ldi r3,32
cmp r2,r3
jge model_project
add r0,r0
add r1,r1
add r2,r2
cmp r2,r3
jge model_project
add r0,r0
add r1,r1
add r2,r2
cmp r2,r3
jge model_project
mov r2,r3
model_project:
call p3d_project
st r0,[r6]
st r1,[r6],2
ldi r3,4
add r6,r3
ldi r3,P_XY+12
cmp r6,r3
jl model_vertex
st r4,[r10],40
ldi r6,P_XY
ld r7,[r10],42
call p3d_triangle
jmp model_face
model_done:
st r8,[r10],32
pop r8
pop r7
pop r6
ret

; Complete the previous GPU job. Scanline events share this interrupt,
; so recheck GPU after waking. ACK before reading avoids a lost edge.
asm_flip:
mov r3,r0
flip_busy:
ldi r0,4096
st r0,[r12],ACK0-MODEL
ld r0,[r12],GPU-MODEL
ldi r1,1
cmp r0,r1
jnz flip_ready
wait 4096
jmp flip_busy
flip_ready:
dec r0
dec r0
jnz flip_done
st r0,[r12],BACK-MODEL
st r3,[r12],BACK_H-MODEL
ldi r2,128
st r2,[r12],ACK0-MODEL
st r1,[r12],FLIP-MODEL
flip_done:
ret

; The prior command stream is complete. Upload while the pending
; flip latches, but never start drawing into the visible page.
asm_submit:
push r8
ldi r10,0
ldi r11,16
ld r8,[r10],32
ldi r0,P_LIST
sub r8,r0
mov r2,r8
; Both prefixes are resident. Only transfer the dynamic suffixes.
ld r3,[r10],P_PAGE
dec r3
ldi r1,LIST_STRIDE
mul r3,r1
ldi r1,FIELD_BYTES
add r1,r3
call p3d_upload
test r0,r0
jnz submit_done
add r1,r8
ld r8,[r10],HUD_STATE+32
call p3d_finish
ldi r0,HUD_BASE-P_LIST
sub r8,r0
mov r2,r8
ldi r0,HUD_BASE
call p3d_upload
test r0,r0
jnz submit_done
add r8,r1
sub r8,r3
submit_latch:
ld r0,[r12],FLIP-MODEL
test r0,r0
jz submit_ready
wait 128
jmp submit_latch
submit_ready:
st r3,[r12],LIST-MODEL
st r0,[r12],LIST_H-MODEL
ldi r1,1
shr r8,r1
st r8,[r12],WORDS-MODEL
st r1,[r12],SUBMIT-MODEL
submit_done:
pop r8
ret

; R0 dst, R1 src, R2 width, R3 height. Opaque sky/scope windows
; use bank 6 (pitch 1024), keyed precipitation uses bank 3 (pitch 256).
asm_weather:
ldi r10,HUD_STATE
ldi r4,3
ldi r5,7
jmp window_setup
asm_window:
ldi r10,HUD_STATE
jmp window_start
asm_scene_window:
ldi r10,0
window_start:
ldi r4,6
ldi r5,2
window_setup:
ldi r11,16
push r8
ld r8,[r10],32
ldi r11,HUD_END-24
cmp r8,r11
jc window_end
ldi r11,16
st r4,[r8],16
st r5,[r8]
st r0,[r8],4
ld r4,[r10],P_PAGE
st r4,[r8],6
st r2,[r8],8
st r3,[r8],10
ldi r4,320
st r4,[r8],12
st r1,[r8],14
ldi r4,2
cmp r5,r4
jnz window_keyed
ldi r4,1024
jmp window_pitch
window_keyed:
ldi r4,256
window_pitch:
st r4,[r8],18
ldi r4,10
st r4,[r8],2
ldi r4,20
add r8,r4
st r8,[r10],32
window_end:
pop r8
ret
