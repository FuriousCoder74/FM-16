; Remove opaque window rectangles from expensive background copies
; and client fills. Stippled shadows never hide the pixels below them.
; R2:R3 = top left, R4:R5 = size. Recurse only on a crossing edge.
.equ cover_end,224
.equ paint_color,226
.equ reference_frame,228
.equ cover_cursor,230

exposed_backdrop:
ldi r0,0
exposed_area:
st r0,[r10],paint_color
push r6
push r7
add r4,r2
add r5,r3
ldi r6,order
ldi r7,16
call clip_area
pop r7
pop r6
ret

; Half-open bounds [R2,R4) x [R3,R5). R6 walks the windows in
; front of this surface. Each overlap removes its intersection and
; passes only the remaining strips to the next window.
clip_area:
ld r0,[r10],cover_end
cmp r6,r0
jge uncovered
st r6,[r10],cover_cursor
push r6
ld r6,[r6]
ld r0,[r6]
cmp r0,r4
jge miss
ld r1,[r6],4
add r1,r0
cmp r1,r2
jle miss
ld r0,[r6],2
cmp r0,r5
jge miss
ld r1,[r6],6
add r1,r0
cmp r1,r3
jle miss
; R0 and R1 are the covering window's top and bottom.
cmp r0,r3
jle clip_bottom
push r5
mov r5,r0
call split_strip
mov r3,r5
pop r5
clip_bottom:
cmp r1,r5
jge clip_left
push r3
mov r3,r1
call split_strip
mov r5,r3
pop r3
clip_left:
ld r0,[r6]
ld r1,[r6],4
add r1,r0
cmp r0,r2
jle clip_right
push r4
mov r4,r0
call split_strip
pop r4
clip_right:
cmp r1,r4
jge covered
mov r2,r1
miss:
pop r6
inc r6
inc r6
jmp clip_area
covered:
pop r6
ret
uncovered:
sub r4,r2
sub r5,r3
ld r0,[r10],paint_color
test r0,r0
jz restore
jmp fill_area

; The caller holds the current window in R6. Preserve its split
; coordinates while emitting one strip, advancing past this window.
split_strip:
push r0
push r1
push r2
push r3
push r4
push r5
push r6
ld r6,[r10],cover_cursor
push r6
inc r6
inc r6
call clip_area
pop r6
st r6,[r10],cover_cursor
pop r6
pop r5
pop r4
pop r3
pop r2
pop r1
pop r0
ret

; Skip an entire frame only when its four-pixel shadow is hidden too.
; Return Z when at least part of the window may be visible.
frame_covered:
ldi r2,order
ldi r3,16
cover_loop:
ld r0,[r10],cover_end
cmp r2,r0
jge not_covered
ld r4,[r2]
ldi r5,16
inc r2
inc r2
ld r0,[r4]
ld r1,[r6]
cmp r0,r1
jg cover_loop
push r2
ld r2,[r4],4
add r0,r2
ld r2,[r6],4
add r1,r2
ldi r2,4
add r1,r2
pop r2
cmp r0,r1
jl cover_loop
ld r0,[r4],2
ld r1,[r6],2
cmp r0,r1
jg cover_loop
push r2
ld r2,[r4],6
add r0,r2
ld r2,[r6],6
add r1,r2
ldi r2,4
add r1,r2
pop r2
cmp r0,r1
jl cover_loop
test r6,r6
ret
not_covered:
ldi r0,0
test r0,r0
ret
