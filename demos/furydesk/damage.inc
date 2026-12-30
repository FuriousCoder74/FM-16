; Pending repairs are independent on each page. Structural changes
; invalidate the stack. Content-only updates are safe on an unobscured
; front window, provided there isn't already a structural change queued.
.equ scene_change,1
.equ outline_change,2
.equ prompt_change,3
.equ client_change,4

repaint_client:
call invalidate_client
jmp update
invalidate_client:
ld r0,[r10],dirty
ldi r1,scene_change
cmp r0,r1
jz invalidated
ld r0,[r10],open_count
test r0,r0
jz invalidate_scene
ld r0,[r10],order
cmp r0,r6
jnz invalidate_scene
ld r0,[r10],menu_open
test r0,r0
jnz invalidate_scene
ldi r1,client_change
invalidate_scene:
st r1,[r10],dirty
invalidated:
ret

; A client update subsumes a prompt update. Neither overrides a pending
; stack rebuild. Repainting a folder also restores its footer buttons.
mark_local:
ld r1,[r10],page_a+pending_client
cmp r0,r1
jle mark_b
st r0,[r10],page_a+pending_client
mark_b:
ld r1,[r10],page_b+pending_client
cmp r0,r1
jle check_outline
st r0,[r10],page_b+pending_client
jmp check_outline

repair_client:
ld r0,[r6],pending_client
test r0,r0
jz draw_preview
ldi r1,0
st r1,[r6],pending_client
ldi r1,prompt_change
cmp r0,r1
jnz redraw_front
call repaint_prompt
jmp draw_preview
redraw_front:
ldi r0,order
st r0,[r10],cover_end
ld r6,[r10],order
ldi r0,folders
cmp r6,r0
jl redraw_terminal
call draw_frame
jmp draw_preview
redraw_terminal:
call update_terminal
jmp draw_preview

; Page-local view of the front terminal. The serial is a wrapping
; 16-bit line number, distinct from the 7-bit physical ring slot.
.equ old_first,82
.equ old_rows,84
.equ old_pan,86
.equ view_first,216
.equ view_rows,218
.equ retained,220
.equ cleared_rows,222

; Calculate the rows on screen after clamping the viewport.
visible_rows:
ld r0,[r6],line_count
ld r1,[r6],scroll
sub r0,r1
ld r1,[r10],term_rows
cmp r0,r1
jle visible_count
mov r0,r1
visible_count:
ld r1,[r6],next_line
sub r1,r0
ld r2,[r6],scroll
sub r1,r2
st r1,[r10],view_first
st r0,[r10],view_rows
ret

remember_rows:
ld r4,[r10],page_record
ldi r5,16
ld r0,[r10],view_first
st r0,[r4],old_first
ld r0,[r10],view_rows
st r0,[r4],old_rows
ld r0,[r6],pan
st r0,[r4],old_pan
ret

; Keep the unchanged prefix, or scroll surviving rows upward with one
; equal-pitch Prism COPY. A pan, backwards page or disjoint range
; invalidates the text only. The old prompt is always in the clear band.
update_terminal:
call term_origin
call visible_rows
ld r4,[r10],page_record
ldi r5,16
ld r2,[r4],old_rows
cmp r2,r0
jge clear_count
mov r2,r0
clear_count:
inc r2
st r2,[r10],cleared_rows
ldi r2,0
st r2,[r10],retained
ld r0,[r6],pan
ld r2,[r4],old_pan
cmp r0,r2
jnz clear_tail
ld r0,[r4],old_first
sub r1,r0
ld r2,[r4],old_rows
cmp r1,r2
jc clear_tail
sub r2,r1
ld r0,[r10],view_rows
cmp r2,r0
jle keep_rows
mov r2,r0
keep_rows:
st r2,[r10],retained
test r2,r2
jz clear_tail
test r1,r1
jz clear_tail
; Source and destination both lie in the inactive page. Use destination
; twice to handle bank crossings in the two y coordinates.
ldi r0,12
mul r1,r0
mul r2,r0
st r2,[r8],10
ld r0,[r10],term_cols
ldi r2,6
mul r0,r2
st r0,[r8],8
ldi r2,10
ldi r3,26
add r3,r1
call destination
ld r0,[r8],4
st r0,[r8],14
ld r0,[r8],6
st r0,[r8],16
st r5,[r8],18
ldi r3,26
call destination
ldi r0,2
call emit
clear_tail:
ld r3,[r10],retained
ld r5,[r10],cleared_rows
sub r5,r3
ldi r0,12
mul r3,r0
mul r5,r0
ldi r0,25
add r3,r0
ldi r2,8
ld r4,[r6],4
ldi r0,16
sub r4,r0
ldi r0,ink_color
call fill_area
; The scrollbar and More/Stop controls share the same footer rectangle.
ldi r2,224
ld r3,[r6],6
ldi r0,19
sub r3,r0
ld r4,[r6],4
ldi r0,248
sub r4,r0
ldi r5,16
ldi r0,face_color
call fill_area
call remember_rows
jmp term_footer
