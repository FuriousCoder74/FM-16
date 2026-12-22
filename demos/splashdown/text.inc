; An 80 x 25 console uses pairs of 8 x 8 Prism tiles.
init_screen:
call curtain
ldi r0,872
ldi r1,128
ldi r2,0
ldi r3,38
call read_disk
jnz exit
jmp prepare_layer
load_ink:
ldi r0,0
st r0,[r12],PAL-MODEL
ldi r2,ink_pal
ldi r3,0
ldi r4,32
palette_loop:
lpm r0,[r2]
ldi r1,8
palette_shade:
st r0,[r12],COLOR-MODEL
dec r1
jnz palette_shade
inc r2
inc r2
dec r4
jnz palette_loop
ret
prepare_layer:
ldi r2,mapbuf-16
ldi r3,16
ldi r4,layer
ldi r5,0
ldi r1,8
descriptor:
lpm r0,[r4]
st r0,[r2]
inc r2
inc r2
inc r4
inc r4
dec r1
jnz descriptor
call clear_all
call refresh
ldi r0,0
st r0,[r12],TILES-MODEL
st r0,[r12],TILE0_STRIDE-MODEL
ldi r0,5
st r0,[r12],TILES_H-MODEL
ldi r0,1
st r0,[r12],TILE_COUNT-MODEL
jmp load_ink
layer: .word 0x4001,0,0,16,5,0,6,0x3250
refresh:
ldi r2,mapbuf-16
ldi r3,16
ldi r4,0
ldi r5,37
ldi r6,16016
ldi r7,0
ldi r0,4
int 4
ret
flush:
call drain_word
jmp refresh
clear_all:
ldi r2,mapbuf
ldi r4,4000
clear_cells:
ldi r3,16
ldi r0,0
cell_loop:
st r0,[r2]
st r0,[r2],2
ldi r1,4
add r2,r1
dec r4
jnz cell_loop
ret

; The active window owns col/row. upper_x/y hold the inactive pair.
swap_windows:
ld r0,[r10],win
ldi r1,1
xor r0,r1
st r0,[r10],win
ld r0,[r10],col
ld r1,[r10],upper_x
st r1,[r10],col
st r0,[r10],upper_x
ld r0,[r10],row
ld r1,[r10],upper_y
st r1,[r10],row
st r0,[r10],upper_y
ret
select_win:
call drain_word
ld r0,[r10]
ld r1,[r10],win
cmp r0,r1
jz next_inst
call swap_windows
ld r0,[r10],win
test r0,r0
jz next_inst
ldi r0,0
st r0,[r10],row
st r0,[r10],col
jmp next_inst
split_win:
call drain_word
ld r0,[r10]
ldi r1,24
cmp r1,r0
jnc next_inst
st r0,[r10],split
ld r1,[r10],win
test r1,r1
jnz adjust_lower
ld r1,[r10],row
cmp r1,r0
jc next_inst
st r0,[r10],row
jmp next_inst
adjust_lower:
ld r1,[r10],upper_y
cmp r1,r0
jc next_inst
st r0,[r10],upper_y
jmp next_inst
z_cursor:
call drain_word
ld r0,[r10]
ld r1,[r10],2
dec r0
dec r1
ldi r2,25
cmp r0,r2
jc next_inst
ldi r2,80
cmp r1,r2
jc next_inst
st r0,[r10],row
st r1,[r10],col
jmp next_inst
get_cursor:
call drain_word
ld r2,[r10]
mov r0,r2
ld r1,[r10],row
inc r1
call putw
mov r0,r2
inc r0
inc r0
ld r1,[r10],col
inc r1
call putw
jmp next_inst
erase_win:
call drain_word
ld r0,[r10]
test r0,r0
jge clear_window
inc r0
jnz clear_both
st r0,[r10],split
st r0,[r10],win
clear_both:
ldi r0,0
st r0,[r10],upper_x
st r0,[r10],upper_y
st r0,[r10],col
st r0,[r10],row
st r0,[r10],lines_out
call clear_all
jmp next_inst
clear_window:
ld r1,[r10],win
cmp r0,r1
jz active_clear
call swap_windows
call clear_active
call swap_windows
jmp next_inst
active_clear:
call clear_active
jmp next_inst
clear_active:
ldi r0,0
st r0,[r10],col
ld r1,[r10],win
ld r4,[r10],split
ldi r2,mapbuf
test r1,r1
jnz clear_top
st r4,[r10],row
st r0,[r10],lines_out
ldi r1,640
mul r1,r4
add r2,r1
ldi r1,25
sub r1,r4
mov r4,r1
jmp clear_rows
clear_top:
st r0,[r10],row
clear_rows:
test r4,r4
jz cleared
ldi r1,160
mul r4,r1
jmp clear_cells
cleared:
ret
erase_line:
call drain_word
ld r6,[r10],col
ldi r0,32
blank_to_end:
ld r1,[r10],col
ldi r2,80
cmp r1,r2
jc blanked
call draw
jmp blank_to_end
blanked:
st r6,[r10],col
jmp next_inst
text_style:
call drain_word
ld r0,[r10]
ldi r1,3
and r0,r1
st r0,[r10],style
jmp next_inst
set_font:
ldi r1,1
cmp r0,r1
jz result
test r0,r0
jz font_ok
ldi r1,4
cmp r0,r1
jnz font_failed
font_ok:
ldi r0,1
jmp result
font_failed:
ldi r0,0
jmp result
set_colour:
; A monochrome terminal advertises no optional palette control.
jmp next_inst

; Draw r0, clobber r1-r5. Tile IDs encode reverse and bold.
draw:
ld r1,[r10],row
ldi r2,25
cmp r1,r2
jc draw_done
ldi r2,640
mul r2,r1
ld r1,[r10],col
ldi r3,80
cmp r1,r3
jc draw_done
ldi r3,mapbuf
add r2,r3
add r2,r1
add r2,r1
add r2,r1
add r2,r1
inc r1
st r1,[r10],col
ld r4,[r10],style
ldi r1,8
shl r4,r1
add r4,r0
add r4,r0
ldi r3,16
st r4,[r2]
inc r4
st r4,[r2],320
draw_done:
ret
line_break:
ldi r0,0
st r0,[r10],col
ld r1,[r10],row
inc r1
ld r2,[r10],win
test r2,r2
jnz set_row
ld r2,[r10],lines_out
inc r2
st r2,[r10],lines_out
ldi r3,24
ld r4,[r10],split
sub r3,r4
cmp r2,r3
jnc no_pause
push r1
ldi r0,0
st r0,[r10],lines_out
call pager
ldi r1,27
cmp r0,r1
jz menu
pop r1
no_pause:
ldi r2,25
cmp r1,r2
jnc set_row
; Scroll only the lower window, leaving the status line fixed.
ld r2,[r10],split
ldi r3,640
mul r2,r3
ldi r3,mapbuf
add r2,r3
ldi r3,16
ldi r1,mapbuf+24*640
cmp r2,r1
jc wipe_last
scroll_cell:
ld r0,[r2],640
st r0,[r2]
inc r2
inc r2
cmp r2,r1
jnc scroll_cell
wipe_last:
ldi r4,160
call clear_cells
ldi r1,24
set_row:
st r1,[r10],row
ret
; Overlay the continuation cue on the last line for the duration
; of the pause. The saved tile row includes its original styling.
pager:
ldi r2,mapbuf+24*640
ldi r3,16
ldi r4,9472
ldi r5,16
ldi r6,640
call copy
ld r0,[r10],row
push r0
ld r0,[r10],style
push r0
ldi r0,24
st r0,[r10],row
ldi r0,1
st r0,[r10],style
ldi r0,52
st r0,[r10],col
ldi r6,more_prompt
ldi r7,0
prompt_char:
lpmb r0,[r6]
test r0,r0
jz prompt_visible
call draw
inc r6
jmp prompt_char
prompt_visible:
pop r0
st r0,[r10],style
pop r0
st r0,[r10],row
ldi r0,0
st r0,[r10],col
call refresh
ldi r2,9472
ldi r3,16
ldi r4,mapbuf+24*640
ldi r5,16
ldi r6,640
call copy
jmp get_key
more_prompt: .string " SPACE  MORE    ESC  MENU   \0"
.byte 0
drain_word:
ld r0,[r10],pending
test r0,r0
jz drained
push r6
push r7
ld r1,[r10],col
add r1,r0
ldi r2,80
cmp r2,r1
jc fits
call line_break
fits:
ldi r6,256
ldi r7,16
word_loop:
ldb r0,[r6]
call draw
inc r6
ld r1,[r10],pending
dec r1
st r1,[r10],pending
jnz word_loop
pop r7
pop r6
drained:
ret
; Output one ZSCII character. Preserve all live decoder registers.
emit:
push r0
push r1
push r2
push r3
push r4
push r5
push r6
push r7
test r0,r0
jz emitted
ld r2,[r10],stream
test r2,r2
jz screen_output
ldi r3,16
ld r4,[r2]
mov r6,r0
mov r0,r4
call getw
mov r1,r0
inc r1
mov r0,r4
call putw
add r4,r1
ldi r5,17
stb r6,[r4],1
jmp emitted
screen_output:
mov r6,r0
push r6
call script_char
pop r6
ld r1,[r10],muted
test r1,r1
jnz emitted
ldi r1,13
cmp r6,r1
jz do_line
ldi r1,32
cmp r6,r1
jnc emitted
ldi r1,127
cmp r6,r1
jnc printable
ldi r6,63
printable:
ld r1,[r10],win
test r1,r1
jnz now
ldi r1,32
cmp r6,r1
jz space_out
ld r2,[r10],pending
ldi r3,16
stb r6,[r2],256
inc r2
st r2,[r10],pending
ldi r1,80
cmp r2,r1
jnc emitted
call drain_word
jmp emitted
space_out:
call drain_word
now:
mov r0,r6
call draw
jmp emitted
do_line:
call drain_word
call line_break
emitted:
pop r7
pop r6
pop r5
pop r4
pop r3
pop r2
pop r1
pop r0
ret
message:
mov r2,r0
ldi r3,0
message_loop:
lpmb r0,[r2]
test r0,r0
jz message_done
call emit
inc r2
jmp message_loop
message_done:
ret

; Read three five-bit codes per packed word, including abbreviations.
inline_text:
mov r4,r8
mov r5,r9
call unpack
mov r8,r4
mov r9,r5
jmp next_inst
print_ret:
mov r4,r8
mov r5,r9
call unpack
ldi r0,13
call emit
jmp rtrue
print_addr:
mov r4,r0
ldi r5,17
call unpack
jmp next_inst
print_paddr:
mov r4,r0
mov r5,r0
ldi r1,14
shr r5,r1
ldi r1,17
add r5,r1
add r4,r4
add r4,r4
call unpack
jmp next_inst
unpack:
ldi r6,0
ldi r7,0
packed_word:
ldb r2,[r4]
ldi r0,8
shl r2,r0
ldb r0,[r4],1
or r2,r0
inc r4
inc r4
jnz packed_ready
inc r5
packed_ready:
push r2
add r2,r2
ldi r3,3
packed_code:
mov r0,r2
ldi r1,11
shr r0,r1
ldi r1,5
shl r2,r1
test r7,r7
jz normal_code
ldi r1,4
cmp r7,r1
jnc abbreviate
jz escape_high
or r0,r7
ldi r1,1023
and r0,r1
ldi r7,0
jmp output_code
escape_high:
ldi r1,5
shl r0,r1
ldi r7,1024
or r7,r0
jmp next_code
abbreviate:
push r2
push r3
push r4
push r5
dec r7
ldi r1,5
shl r7,r1
add r0,r7
add r0,r0
ldi r1,abbrevs
add r0,r1
call getw
mov r4,r0
ldi r5,17
add r4,r4
jnc abbrev_addr
inc r5
abbrev_addr:
call unpack
pop r5
pop r4
pop r3
pop r2
ldi r6,0
ldi r7,0
jmp next_code
normal_code:
test r0,r0
jnz nonspace
ldi r0,32
jmp output_code
nonspace:
ldi r1,4
cmp r0,r1
jnc abbreviation
ldi r1,6
cmp r0,r1
jnc alphabet
sub r0,r1
ldi r1,2
cmp r6,r1
jnz letter
test r0,r0
jnz letter
ldi r7,4
ldi r6,0
jmp next_code
letter:
ldi r1,26
mul r6,r1
add r6,r0
ldi r7,0
lpmb r0,[r6],alphabets
output_code:
call emit
ldi r6,0
jmp next_code
abbreviation:
mov r7,r0
jmp next_code
alphabet:
mov r6,r0
ldi r1,3
sub r6,r1
next_code:
dec r3
jnz packed_code
pop r2
test r2,r2
jge packed_word
ret
newline:
ldi r0,13
print_char:
call emit
jmp next_inst
unicode:
ldi r0,3
jmp result
print_num:
test r0,r0
jge positive_num
push r0
ldi r0,45
call emit
pop r0
neg r0
positive_num:
call decimal
jmp next_inst
decimal:
ldi r1,10
mov r2,r0
mod r2,r1
div r0,r1
test r0,r0
jz digit_out
push r2
call decimal
pop r2
digit_out:
ldi r0,48
add r0,r2
jmp emit
print_table:
mov r4,r0
ldi r5,17
mov r7,r1
ldi r0,3
cmp r6,r0
jc have_height
ldi r2,1
have_height:
ldi r0,4
cmp r6,r0
jc have_skip
ldi r3,0
have_skip:
table_row:
mov r6,r7
table_char:
ldb r0,[r4]
call emit
inc r4
dec r6
jnz table_char
dec r2
jz next_inst
ldi r0,13
call emit
add r4,r3
jmp table_row
alphabets: .string "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ \r0123456789.,!?_#'\"/\\-:()"
bad_text: .string "Unsupported story instruction. Press a key for the menu.\0"
.byte 0
