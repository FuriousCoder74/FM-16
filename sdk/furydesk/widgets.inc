; One active button group. A focus pointer is local to this group.
; Each 16-byte record holds key,x,y,w,h,face,label,length. Key 0 ends it.
.equ ui_focus,0x5360
.equ ui_disabled,0x5362
.equ ui_selected,0x5364
.equ ui_stride,16
.section PRAM
ui_reset:
ldi r0,0
st r0,[r10],ui_focus
st r0,[r10],ui_disabled
st r0,[r10],ui_selected
ret

; R0 = key press. Tab advances focus, Return activates the focused
; button. Otherwise match the accelerator directly. R6 = group offset.
ui_key:
ldi r7,16
ldi r1,9
cmp r0,r1
jz ui_tab
ldi r1,13
cmp r0,r1
jnz ui_shortcut
ld r1,[r10],ui_focus
test r1,r1
jz ui_shortcut
mov r6,r1
jmp ui_activate
ui_shortcut:
ld r1,[r6]
test r1,r1
jz ui_miss
cmp r0,r1
jz ui_activate
ldi r1,ui_stride
add r6,r1
jmp ui_shortcut
ui_tab:
mov r4,r6
ld r1,[r10],ui_focus
test r1,r1
jz ui_tab_check
mov r6,r1
ldi r0,ui_stride
add r6,r0
ui_tab_check:
ld r0,[r6]
test r0,r0
jnz ui_tab_enabled
mov r6,r4
ui_tab_enabled:
ld r0,[r6]
ld r1,[r10],ui_disabled
cmp r0,r1
jnz ui_focus_set
; At most one disabled code. A single disabled button has no focus.
ldi r0,ui_stride
add r6,r0
ld r0,[r6]
test r0,r0
jnz ui_focus_set
mov r6,r4
ld r0,[r6]
cmp r0,r1
jnz ui_focus_set
ldi r6,0
ui_focus_set:
st r6,[r10],ui_focus
ldi r0,9
ret

; R2:R3 = pointer x,y. Unsigned relative coordinates reject the left
; and top margins as well as the exclusive right and bottom edges.
ui_hit:
ldi r7,16
ui_hit_next:
ld r0,[r6]
test r0,r0
jz ui_miss
mov r0,r2
ld r1,[r6],2
sub r0,r1
ld r1,[r6],6
cmp r0,r1
jc ui_skip
mov r0,r3
ld r1,[r6],4
sub r0,r1
ld r1,[r6],8
cmp r0,r1
jnc ui_activate
ui_skip:
ldi r0,ui_stride
add r6,r0
jmp ui_hit_next
ui_activate:
ld r0,[r6]
ld r1,[r10],ui_disabled
cmp r0,r1
jz ui_miss
ldi r1,0
st r1,[r10],ui_focus
ret
ui_miss:
ldi r0,0
ret

; Paint a group at absolute screen coordinates. Draw a raised key,
; gold focus outline, optional selected face, or flat disabled key.
ui_draw:
ldi r7,16
ui_draw_next:
ld r0,[r6]
test r0,r0
jz ui_done
ld r2,[r6],2
ld r3,[r6],4
ld r4,[r6],6
ld r5,[r6],8
ld r1,[r10],ui_disabled
cmp r0,r1
jnz ui_raised
ld r1,[r10],ui_focus
cmp r1,r6
jnz ui_flat
ldi r0,0
st r0,[r10],ui_focus
ui_flat:
ldi r0,face_color
call fill_area
ldi r1,glyph_32
jmp ui_caption
ui_raised:
ld r1,[r10],ui_focus
cmp r1,r6
ldi r0,ink_color
jnz ui_outline
ldi r0,gold_color
ui_outline:
call fill_area
inc r2
inc r3
ld r4,[r6],6
ld r5,[r6],8
dec r4
dec r4
dec r5
dec r5
ldi r0,light_color
call fill_area
inc r2
inc r3
ld r4,[r6],6
ld r5,[r6],8
ldi r0,3
sub r4,r0
sub r5,r0
ld r0,[r6]
ld r1,[r10],ui_selected
cmp r0,r1
ld r0,[r6],10
jnz ui_face
ldi r0,gold_color
ui_face:
push r0
call fill_area
pop r0
ldi r1,teal_color
cmp r0,r1
ldi r1,glyph_32
jnz ui_caption
ldi r1,white_32
ui_caption:
ld r0,[r6],14
ldi r2,6
mul r2,r0
ld r4,[r6],6
sub r4,r2
ldi r5,1
shr r4,r5
ld r2,[r6],2
add r2,r4
ld r4,[r6],8
shr r4,r5
ld r3,[r6],4
add r3,r4
ldi r4,4
sub r3,r4
push r6
ld r6,[r6],12
call draw_text
pop r6
ldi r0,ui_stride
add r6,r0
jmp ui_draw_next
ui_done:
ret
