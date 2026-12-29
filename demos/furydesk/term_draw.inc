.equ prompt_y,30
; Only the focused terminal can edit. When its viewport and the window
; stack are unchanged, both pages can independently repair this band.
repaint_prompt:
ld r6,[r10],order
call term_origin
ldi r2,8
ld r3,[r6],prompt_y
dec r3
ld r4,[r6],4
ldi r0,16
sub r4,r0
ldi r5,11
ldi r0,ink_color
call fill_area
inc r3
jmp prompt_row

; Geometry shared with the pager and scroll controls. One row is
; reserved for the live prompt, even while browsing old output.
term_size:
ld r0,[r6],4
ldi r1,20
sub r0,r1
ldi r1,6
div r0,r1
ldi r1,80
cmp r0,r1
jle cols_ready
mov r0,r1
cols_ready:
st r0,[r10],term_cols
sub r1,r0
ld r0,[r6],pan
cmp r0,r1
jle pan_ready
st r1,[r6],pan
pan_ready:
ld r0,[r6],6
ldi r1,60
sub r0,r1
ldi r1,12
div r0,r1
st r0,[r10],term_rows
ld r1,[r6],line_count
sub r1,r0
jge max_scroll
ldi r1,0
max_scroll:
ld r0,[r6],scroll
cmp r0,r1
jle scroll_ready
st r1,[r6],scroll
scroll_ready:
ret

; Four consecutive title descriptors for each state.
term_title_offset:
ld r0,[r6],arena
ldi r1,11
shr r0,r1
ret

term_origin:
ld r0,[r6]
st r0,[r10],content_x
ld r0,[r6],2
st r0,[r10],content_y
jmp term_size
terminal_client:
call term_origin
call visible_rows
ld r0,[r10],order
cmp r0,r6
jnz all_rows
call remember_rows
all_rows:
ldi r0,0
st r0,[r10],retained
ldi r2,8
ld r3,[r6],6
ldi r0,19
sub r3,r0
ldi r0,term_controls
call stamp
term_footer:
ld r3,[r6],6
ldi r0,19
sub r3,r0
call term_state
ld r0,[r4],paused
test r0,r0
jz scroll_bar
ldi r2,224
ldi r0,term_paging
call stamp
jmp transcript
scroll_bar:
; Thumb position follows the live bottom of the scrollback.
ldi r2,226
ldi r0,6
add r3,r0
ld r4,[r6],4
ldi r0,256
sub r4,r0
push r4
ldi r0,teal_color
ldi r5,4
call fill_area
pop r4
ldi r0,10
sub r4,r0
ld r1,[r6],line_count
ld r0,[r10],term_rows
sub r1,r0
jle scroll_end
ld r0,[r6],scroll
mul r0,r4
div r0,r1
sub r4,r0
scroll_end:
add r2,r4
dec r3
dec r3
ldi r0,gold_color
ldi r4,10
ldi r5,8
call fill_area

transcript:
ld r0,[r10],view_rows
ld r1,[r10],view_first
ld r3,[r10],retained
sub r0,r3
add r1,r3
ldi r2,12
mul r3,r2
ldi r2,26
add r3,r2
transcript_loop:
test r0,r0
jz prompt_row
push r0
ldi r0,127
and r1,r0
push r1
call term_state
add r4,r1
add r4,r1
ld r0,[r4],styles
push r0
ld r0,[r6],arena
ldi r2,80
mul r1,r2
add r0,r1
ld r1,[r6],pan
add r0,r1
pop r1
push r6
mov r6,r0
ldi r2,10
ld r0,[r10],term_cols
call draw_high_text
pop r6
ldi r0,12
add r3,r0
pop r1
inc r1
pop r0
dec r0
jmp transcript_loop

prompt_row:
st r3,[r6],prompt_y
ldi r2,10
push r3
call term_state
ld r0,[r4],operation
test r0,r0
jz prompt_edit
ld r0,[r4],paused
test r0,r0
ldi r0,term_busy&65535
jz draw_notice
ld r0,[r4],binary_seen
test r0,r0
ldi r0,term_more&65535
jz draw_notice
ldi r0,term_binary&65535
draw_notice:
pop r3
mov r6,r0
ld r0,[r10],term_cols
ldi r1,amber_32
call draw_text
jmp client_done

prompt_edit:
call build_prompt
pop r3
ld r0,[r6],path_len
inc r0
inc r0
ld r1,[r6],caret
add r1,r0
ld r4,[r10],term_cols
mov r5,r1
inc r5
sub r5,r4
jge caret_pan
ldi r5,0
caret_pan:
sub r1,r5
push r1
; Render the path and edited command in different colors.
push r6
ldi r6,prompt_buf
add r6,r5
ldi r2,10
sub r0,r5
jle command_text
push r0
ldi r1,mint_32
call draw_text
pop r0
add r6,r0
command_text:
ldi r0,10
mov r4,r2
sub r4,r0
ldi r0,6
div r4,r0
ld r0,[r10],term_cols
sub r0,r4
ldi r1,white_32
call draw_text
pop r6
pop r2
ldi r0,6
mul r2,r0
ldi r0,10
add r2,r0
ldi r0,8
add r3,r0
ldi r4,5
ldi r5,2
ld r0,[r10],order
cmp r0,r6
ldi r0,face_color
jnz show_caret
ldi r0,gold_color
ld r1,[r6],caret
ld r6,[r6],edit_len
cmp r1,r6
jnz show_caret
ldi r1,9
sub r3,r1
ldi r5,10
show_caret:
call fill_area
jmp client_done
