; Shared single-tasking client. Unsigned word arithmetic, left to right.
.equ calc_value,0x5380
.equ calc_left,0x5382
.equ calc_op,0x5384
.equ calc_base,0x5386
.equ calc_replace,0x5388
.equ calc_error,0x538a
.equ calc_expression,0x5390
.section DRAM
.org 0x106200
calc_dec: .string "DECIMAL\0"
calc_hex: .string "HEX\0"
calc_zero: .string "Divide by zero\0"
calc_hint: .string "16-bit unsigned   /   Tab focus    Esc close\0"
.section PRAM

app_init:
call ui_reset
ldi r0,10
st r0,[r10],calc_base
ldi r0,78
st r0,[r10],ui_selected
calc_clear:
ldi r0,0
st r0,[r10],calc_value
st r0,[r10],calc_left
st r0,[r10],calc_op
st r0,[r10],calc_replace
st r0,[r10],calc_error
jmp calc_changed

app_click:
ldi r6,calc_buttons&65535
call ui_hit
jmp calc_action
app_key:
; Normalize before matching the same accelerators used by the pointer.
ldi r1,97
cmp r0,r1
jl calc_enter
ldi r1,122
cmp r0,r1
jg calc_enter
ldi r1,32
sub r0,r1
calc_enter:
ldi r1,13
cmp r0,r1
jnz calc_delete
ld r1,[r10],ui_focus
test r1,r1
jnz calc_dispatch
ldi r0,61
calc_delete:
ldi r1,127
cmp r0,r1
jnz calc_dispatch
ldi r0,75
calc_dispatch:
ldi r6,calc_buttons&65535
call ui_key
calc_action:
test r0,r0
jz calc_done
ldi r1,9
cmp r0,r1
jz calc_changed
ldi r1,27
cmp r0,r1
jz calc_close
ldi r1,75
cmp r0,r1
jz calc_clear
ldi r1,78
cmp r0,r1
jz calc_decimal
ldi r1,72
cmp r0,r1
jz calc_hexadecimal
ldi r1,8
cmp r0,r1
jz calc_back
ldi r1,126
cmp r0,r1
jz calc_invert
ldi r1,48
cmp r0,r1
jl calc_operator
ldi r1,57
cmp r0,r1
jle calc_number
ldi r1,65
cmp r0,r1
jl calc_operator
ldi r1,70
cmp r0,r1
jg calc_operator
; A..F select hexadecimal, including for mixed-base calculations.
push r0
call calc_set_hex
pop r0
ldi r1,7
sub r0,r1
calc_number:
ldi r1,48
sub r0,r1
ld r1,[r10],calc_replace
test r1,r1
jnz calc_store
ld r1,[r10],calc_value
ld r2,[r10],calc_base
mul r1,r2
add r0,r1
calc_store:
st r0,[r10],calc_value
ldi r0,0
st r0,[r10],calc_replace
st r0,[r10],calc_error
calc_changed:
ldi r0,1
calc_done:
ret
calc_close:
ldi r0,2
ret
calc_decimal:
st r0,[r10],ui_selected
ldi r0,10
st r0,[r10],calc_base
jmp calc_changed
calc_hexadecimal:
call calc_set_hex
jmp calc_changed
calc_set_hex:
ldi r1,72
st r1,[r10],ui_selected
ldi r1,16
st r1,[r10],calc_base
ret
calc_back:
ld r0,[r10],calc_value
ld r1,[r10],calc_base
div r0,r1
jmp calc_store
calc_invert:
ld r0,[r10],calc_value
not r0
jmp calc_store

calc_operator:
; A second operator before a digit replaces the pending one.
mov r5,r0
ld r1,[r10],calc_op
ld r2,[r10],calc_value
test r1,r1
jz calc_pending
ld r0,[r10],calc_replace
test r0,r0
jz calc_evaluate
ldi r0,61
cmp r5,r0
jnz calc_pending
calc_evaluate:
ld r0,[r10],calc_left
ldi r3,43
cmp r1,r3
jz calc_add
ldi r3,45
cmp r1,r3
jz calc_sub
ldi r3,42
cmp r1,r3
jz calc_mul
ldi r3,38
cmp r1,r3
jz calc_and
ldi r3,124
cmp r1,r3
jz calc_or
ldi r3,94
cmp r1,r3
jz calc_xor
test r2,r2
jz calc_div_zero
div r0,r2
jmp calc_result
calc_add:
add r0,r2
jmp calc_result
calc_sub:
sub r0,r2
jmp calc_result
calc_mul:
mul r0,r2
jmp calc_result
calc_and:
and r0,r2
jmp calc_result
calc_or:
or r0,r2
jmp calc_result
calc_xor:
xor r0,r2
calc_result:
mov r2,r0
st r2,[r10],calc_value
calc_pending:
st r2,[r10],calc_left
ldi r0,0
st r0,[r10],calc_error
ldi r1,61
cmp r5,r1
jnz calc_set_op
ldi r5,0
calc_set_op:
st r5,[r10],calc_op
ldi r0,1
st r0,[r10],calc_replace
ret
calc_div_zero:
ldi r0,0
st r0,[r10],calc_op
st r0,[r10],calc_value
inc r0
st r0,[r10],calc_error
st r0,[r10],calc_replace
ret

app_draw:
ldi r2,158
ldi r3,46
ldi r4,332
ldi r5,314
ldi r0,ink_color
call fill_area
ldi r2,154
ldi r3,42
ldi r4,332
ldi r5,314
ldi r0,ink_color
call fill_area
ldi r2,156
ldi r3,44
ldi r4,328
ldi r5,310
ldi r0,paper_color
call fill_area
ldi r2,158
ldi r3,46
ldi r4,324
ldi r5,28
ldi r0,teal_color
call fill_area
ldi r2,166
ldi r3,53
ldi r0,calc_title
call stamp
ldi r2,166
ldi r3,84
ldi r4,308
ldi r5,88
ldi r0,ink_color
call fill_area
ldi r2,180
ldi r3,96
ldi r6,calc_dec&65535
ldi r1,white_32
ldi r0,7
call draw_text
ldi r2,414
ldi r6,calc_hex&65535
ldi r1,white_32
ldi r0,3
call draw_text
ldi r2,228
ldi r3,112
ldi r6,10
ldi r7,5
call calc_digits
ldi r2,446
ldi r6,16
ldi r7,4
call calc_digits
; Print the pending left operand in decimal and its operator.
ldi r2,276
ldi r3,114
ldi r1,amber_32
ld r0,[r10],calc_error
test r0,r0
jz calc_show_op
ldi r0,14
ldi r6,calc_zero&65535
call draw_text
jmp calc_bits
calc_show_op:
ld r0,[r10],calc_op
test r0,r0
jz calc_bits
ldi r6,calc_expression+6
ldi r7,16
st r0,[r6]
dec r6
ldi r0,32
stb r0,[r6]
ld r4,[r10],calc_left
ldi r5,10
calc_left_digit:
mov r0,r4
mod r0,r5
ldi r1,48
add r0,r1
dec r6
stb r0,[r6]
div r4,r5
test r4,r4
jnz calc_left_digit
ldi r1,amber_32
ldi r0,7
call draw_text
calc_bits:
ldi r2,178
ldi r3,144
ldi r6,0x8000
ldi r7,16
calc_bit:
ld r0,[r10],calc_value
test r0,r6
ldi r0,blue_color
jz calc_light
ldi r0,gold_color
calc_light:
ldi r4,12
ldi r5,14
call fill_area
ldi r0,17
add r2,r0
ldi r0,1
shr r6,r0
dec r7
jz calc_footer
ldi r0,3
test r7,r0
jnz calc_bit
ldi r0,6
add r2,r0
jmp calc_bit
calc_footer:
ldi r2,186
ldi r3,343
ldi r6,calc_hint&65535
ldi r0,46
ldi r1,glyph_32
call draw_text
ldi r6,calc_buttons&65535
jmp ui_draw

; Draw up to R7 digits in base R6, from the right. Keep leading
; zeroes for the hex register and suppress them in decimal.
calc_digits:
ld r4,[r10],calc_value
calc_next_digit:
mov r0,r4
mod r0,r6
div r4,r6
push r4
ldi r1,3
shl r0,r1
ldi r1,calc_digit_0
add r0,r1
call stamp
pop r4
ldi r0,12
sub r2,r0
dec r7
jz calc_done
ldi r0,16
cmp r6,r0
jz calc_next_digit
test r4,r4
jnz calc_next_digit
ret
