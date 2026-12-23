; Near C ABI, shared list cursor at DRAM +32. Worker owns until RECV.
asm_sin:
call p3d_sin
ldi r1,8
sar r0,r1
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
; offset, width, height, ink. Negative ink selects field or LUT.
asm_rect:
push r8
ldi r10,0
ldi r11,16
ld r8,[r10],32
ldi r4,P_LIMIT-28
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
ldi r10,0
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
ldi r5,P_LIMIT-24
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
ldi r0,8800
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

asm_present:
push r8
ldi r10,0
ldi r11,16
ld r8,[r10],32
call p3d_finish
mov r2,r0
call p3d_submit
test r0,r0
jnz present_done
call p3d_present
ldi r0,0
present_done:
pop r8
ret

; Copy a window from the skyline and instrument atlas in bank six.
; R0 dst, R1 src, R2 width, R3 height. Source pitch 1024.
asm_window:
push r8
ldi r10,0
ldi r11,16
ld r8,[r10],32
ldi r4,P_LIMIT-24
cmp r8,r4
jc window_end
st r0,[r8],4
ld r4,[r10],P_PAGE
st r4,[r8],6
st r2,[r8],8
st r3,[r8],10
ldi r4,320
st r4,[r8],12
st r1,[r8],14
ldi r4,6
st r4,[r8],16
ldi r4,1024
st r4,[r8],18
ldi r4,2
st r4,[r8]
ldi r4,10
st r4,[r8],2
ldi r4,20
add r8,r4
st r8,[r10],32
window_end:
pop r8
ret
