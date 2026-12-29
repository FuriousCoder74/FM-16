; RGB565 editor. Only the temporary display palette changes while dragging.
; Apply takes one undo snapshot and updates just the selected palette word.
mix_color:
ld r2,[r10],ink
add r2,r2
ldi r3,16
ld r0,[r2],colors
st r0,[r10],draft
ldi r2,1
ldi r0,5
int 4
ldi r0,0
st r0,[r12],PAL-MODEL
ldi r2,mix_ui
ldi r3,0
ldi r4,8
mix_ui_color:
lpm r0,[r2]
st r0,[r12],COLOR-MODEL
inc r2
inc r2
dec r4
jnz mix_ui_color
ld r0,[r10],draft
st r0,[r12],COLOR-MODEL
; Expand the row dictionary in ARAM directly to the display page.
ldi r2,mix_rows&65535
ldi r3,48
ldi r4,0xf240
ldi r5,19
ldi r6,400
call copy
ldi r8,0xf240
ldi r9,19
ldi r4,0
ldi r5,32
ldi r6,320
mix_line:
ld r2,[r8]
ldi r0,mixer&65535
add r2,r0
call copy
inc r8
inc r8
add r4,r6
ldi r0,64000
cmp r4,r0
jnz mix_line

ld r8,[r10],ink
ldi r0,100
mov r1,r8
div r1,r0
mod r8,r0
ldi r4,44*320+32
call put_digit
call put_pair
call mix_preview
call release_button
mix_idle:
ldi r0,0
st r0,[r10],editing
mix_wait:
ldi r0,1152
st r0,[r12],ACK0-MODEL
wait 1152
ld r0,[r12],KEY-MODEL
ldi r1,27
cmp r0,r1
jz show
ldi r1,13
cmp r0,r1
jz mix_apply
ld r0,[r12],BUTTONS-MODEL
ldi r1,1
test r0,r1
jz mix_idle
ld r8,[r12],MX-MODEL
ld r9,[r12],MY-MODEL
shr r8,r1
shr r9,r1
ld r0,[r10],editing
test r0,r0
jnz mix_drag
ldi r1,166
cmp r9,r1
jge mix_action
ldi r1,68
sub r9,r1
jl mix_wait
ldi r1,32
div r9,r1
ldi r1,3
cmp r9,r1
jge mix_wait
mov r0,r9
inc r0
st r0,[r10],editing
mix_drag:
; Lock the drag to its starting channel and clamp to both endpoints.
ldi r1,32
sub r8,r1
jge mix_min
ldi r8,0
mix_min:
ldi r1,255
cmp r8,r1
jle mix_max
mov r8,r1
mix_max:
dec r0
ldi r1,8
ldi r2,11
ldi r3,0x07ff
test r0,r0
jz mix_update
dec r0
jnz mix_blue
ldi r1,4
ldi r2,5
ldi r3,0xf81f
jmp mix_update
mix_blue:
ldi r2,0
ldi r3,0xffe0
mix_update:
div r8,r1
shl r8,r2
ld r0,[r10],draft
mov r1,r0
and r0,r3
or r0,r8
cmp r0,r1
jz mix_wait
st r0,[r10],draft
call mix_preview
jmp mix_wait

mix_action:
ldi r1,188
cmp r9,r1
jge mix_wait
ldi r1,32
cmp r8,r1
jl mix_wait
ldi r1,152
cmp r8,r1
jl show
ldi r1,168
cmp r8,r1
jl mix_wait
ldi r1,288
cmp r8,r1
jge mix_wait
mix_apply:
ld r8,[r10],ink
add r8,r8
ldi r9,16
ld r0,[r8],colors
ld r1,[r10],draft
cmp r0,r1
jz show
call snapshot
ld r0,[r10],draft
st r0,[r8],colors
jmp show

mix_ui:
.word 0x10e6,0xffff,0x230e,0x87fb,0xfaec,0x8fea,0x657f,0xa575

; Each gradient varies one component while holding the other two fixed.
mix_preview:
ldi r0,9
st r0,[r12],PAL-MODEL
ld r9,[r10],draft
st r9,[r12],COLOR-MODEL
ldi r0,16
st r0,[r12],PAL-MODEL
ldi r0,0x07ff
ldi r1,2048
ldi r2,32
call gradient
ldi r0,0xf81f
ldi r1,32
ldi r2,64
call gradient
ldi r0,0xffe0
ldi r1,1
ldi r2,32
call gradient
mov r8,r9
ldi r0,11
shr r8,r0
ldi r4,62*320+244
ldi r7,8
call mix_value
mov r8,r9
ldi r0,5
shr r8,r0
ldi r0,63
and r8,r0
ldi r4,94*320+244
ldi r7,4
call mix_value
mov r8,r9
ldi r0,31
and r8,r0
ldi r4,126*320+244
ldi r7,8
jmp mix_value
gradient:
and r0,r9
gradient_step:
st r0,[r12],COLOR-MODEL
add r0,r1
dec r2
jnz gradient_step
ret

; R4 is the decimal readout, R8 is the value, R7 is pixels per step.
mix_value:
push r9
mov r9,r7
push r4
call put_pair
pop r4
ldi r0,24*320+32-244
add r4,r0
mul r8,r9
ldi r3,48
ldi r5,32
ldi r1,3
tick_row:
push r1
ldi r2,(mixer+640)&65535
ldi r6,256
call copy
add r4,r8
ldi r2,(mixer+960)&65535
mov r6,r9
call copy
sub r4,r8
ldi r0,320
add r4,r0
pop r1
dec r1
jnz tick_row
pop r9
ret
put_pair:
mov r1,r8
ldi r0,10
div r1,r0
call put_digit
mov r1,r8
ldi r0,10
mod r1,r0
put_digit:
ldi r0,6
shl r1,r0
ldi r2,mixer&65535
add r2,r1
ldi r3,48
ldi r5,32
ldi r6,8
push r8
push r4
ldi r8,8
digit_row:
push r2
call copy
pop r2
add r2,r6
ldi r0,320
add r4,r0
dec r8
jnz digit_row
pop r4
pop r8
add r4,r6
ret
