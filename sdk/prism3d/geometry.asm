; R0 PRAM mesh, R8 list cursor. Validate before following face indices.
p3d_mesh:
ldi r1,0
st r1,[r10],P_END
mov r6,r0
ldi r7,1
test r6,r7
jnz p3d_bad
ldi r7,65532
cmp r6,r7
jc p3d_bad
ldi r7,0
lpm r0,[r6]
ldi r1,1
cmp r0,r1
jl p3d_bad
ldi r1,64
cmp r0,r1
jg p3d_bad
ldi r1,6
mul r0,r1
ldi r4,P_VERT
ldi r5,16
add r0,r4
st r0,[r10],P_COUNT
lpm r0,[r6],2
ldi r1,1
cmp r0,r1
jl p3d_bad
ldi r1,128
cmp r0,r1
jg p3d_bad
st r0,[r10],P_FACES
ldi r1,14
mul r0,r1
ld r1,[r10],P_COUNT
add r0,r1
ldi r1,P_VERT-4
sub r0,r1
add r0,r6
jc p3d_bad
ldi r1,4
add r6,r1
p3d_vertex:
lpm r0,[r6]
lpm r1,[r6],2
lpm r2,[r6],4
call p3d_rotate
ld r3,[r10],P_DEPTH
add r2,r3
ldi r5,16
; Reconstruct output cursor from the PRAM iterator's running count.
ld r4,[r10],P_END
st r0,[r4],P_VERT
st r1,[r4],P_VERT+2
st r2,[r4],P_VERT+4
ldi r3,6
add r6,r3
add r4,r3
st r4,[r10],P_END
ldi r3,P_VERT
add r4,r3
ld r3,[r10],P_COUNT
cmp r4,r3
jl p3d_vertex
ldi r0,0
st r0,[r10],P_END
ldi r0,P_SORT
st r0,[r10],P_POLY
; Stable insertion by descending sum of camera depths.
p3d_face:
ldi r0,0
ldi r1,3
mov r2,r6
ldi r3,0
ldi r5,16
p3d_index:
lpm r4,[r2]
ld r7,[r10],P_COUNT
cmp r4,r7
jc p3d_bad
ldi r7,P_VERT
cmp r4,r7
jnc p3d_bad
mov r7,r4
push r1
ldi r1,P_VERT
sub r7,r1
ldi r1,6
mod r7,r1
pop r1
test r7,r7
jnz p3d_bad
ld r7,[r4],4
add r0,r7
inc r2
inc r2
dec r1
jnz p3d_index

ld r4,[r10],P_POLY
ldi r1,4
add r4,r1
st r4,[r10],P_POLY
sub r4,r1
p3d_insert:
ldi r2,P_SORT
cmp r4,r2
jz p3d_store
ld r2,[r4],-4
cmp r2,r0
jge p3d_store
st r2,[r4]
ld r2,[r4],-2
st r2,[r4],2
sub r4,r1
jmp p3d_insert
p3d_store:
st r0,[r4]
st r6,[r4],2
ldi r0,14
add r6,r0
ldi r7,0
ld r0,[r10],P_FACES
dec r0
st r0,[r10],P_FACES
test r0,r0
jnz p3d_face
ldi r0,P_SORT
p3d_draw:
ldi r1,P_LIMIT-72
cmp r8,r1
jc p3d_bad
mov r4,r0
ldi r5,16
ld r6,[r4],2
ldi r7,0
ldi r1,4
add r0,r1
st r0,[r10],P_FACES
ld r0,[r10],P_WIRE
test r0,r0
jnz p3d_wire
; Cull using N dot camera vertex. N scaled to 48.
lpm r0,[r6],6
lpm r1,[r6],8
lpm r2,[r6],10
call p3d_rotate
lpm r4,[r6]
ldi r5,16
ld r3,[r4]
mul r3,r0
ld r7,[r4],2
mul r7,r1
add r3,r7
mov r7,r4
push r1
ldi r1,P_VERT
sub r7,r1
ldi r1,6
mod r7,r1
pop r1
test r7,r7
jnz p3d_bad
ld r7,[r4],4
mul r7,r2
add r3,r7
ldi r7,0
cmp r3,r7
jge p3d_next
; Directional key (-2,3,-4) plus four steps ambient.
ldi r3,-2
mul r0,r3
ldi r3,3
mul r1,r3
add r0,r1
ldi r3,4
mul r2,r3
sub r0,r2
cmp r0,r7
jge p3d_lit
mov r0,r7
p3d_lit:
ldi r1,10
div r0,r1
lpm r1,[r6],12
add r0,r1
st r0,[r10],P_COLOR
call p3d_clip
ldi r0,P_XY+12
cmp r4,r0
jl p3d_next
push r4
ldi r6,P_XY
ldi r7,16
ld r0,[r6]
ld r1,[r6],2
st r0,[r6],16
st r1,[r6],18
; Fan second triangle is (2,3,0).
ld r7,[r10],P_COLOR
call p3d_triangle
pop r4
ldi r0,P_XY+16
cmp r4,r0
jnz p3d_next
ld r7,[r10],P_COLOR
ldi r6,P_XY+8
call p3d_triangle
jmp p3d_next
p3d_wire:
lpm r0,[r6],12
ldi r1,24
add r0,r1
st r0,[r10],P_COLOR
; Clip each edge independently. Draw its in-front endpoint and
; intersection, never a spurious cap across the cut.
lpm r0,[r6],4
ldi r7,3
p3d_edge_loop:
push r7
ldi r7,0
lpm r2,[r6]
push r2
inc r6
inc r6
push r6
ldi r4,P_XY
ldi r5,16
call p3d_edge
mov r0,r2
call p3d_inside
ldi r0,P_XY+8
cmp r4,r0
jnz p3d_skip_line
ldi r6,P_XY
ld r7,[r10],P_COLOR
call p3d_line
p3d_skip_line:
pop r6
pop r0
pop r7
dec r7
jnz p3d_edge_loop
p3d_next:
ld r0,[r10],P_FACES
ld r1,[r10],P_POLY
cmp r0,r1
jl p3d_draw
ldi r0,0
ret
p3d_bad:
ldi r0,1
ret

; One-plane Sutherland-Hodgman. R6:R7 face. R4 returns end cursor.
p3d_clip:
ldi r4,P_XY
ldi r5,16
lpm r0,[r6],4
lpm r2,[r6]
call p3d_edge
lpm r0,[r6]
lpm r2,[r6],2
call p3d_edge
lpm r0,[r6],2
lpm r2,[r6],4
p3d_edge:
ldi r1,16
ldi r3,16
push r0
push r2
call p3d_inside
pop r2
pop r0
ldi r1,16
ldi r3,16
push r2
push r6
push r7
ld r6,[r0],4
ld r7,[r2],4
push r4
ldi r4,32
sub r6,r4
sub r7,r4
mov r4,r6
xor r4,r7
ldi r5,0
cmp r4,r5
jge p3d_same
; Intersection A+(B-A)*(near-Az)/(Bz-Az).
sub r7,r6
neg r6
ld r4,[r2]
ld r5,[r0]
sub r4,r5
mul r4,r6
div.s r4,r7
add r4,r5
ld r5,[r2],2
ld r1,[r0],2
sub r5,r1
mul r5,r6
div.s r5,r7
add r5,r1
mov r0,r4
mov r1,r5
ldi r2,32
pop r4
ldi r5,16
call p3d_append
jmp p3d_crossed
p3d_same:
pop r4
ldi r5,16
p3d_crossed:
pop r7
pop r6
pop r2
ret
p3d_inside:
ldi r1,16
ld r2,[r0],4
ld r3,[r0],2
ld r0,[r0]
mov r1,r3
p3d_append:
call p3d_project
test r2,r2
jz p3d_behind
st r0,[r4]
st r1,[r4],2
ldi r3,4
add r4,r3
p3d_behind:
ret
