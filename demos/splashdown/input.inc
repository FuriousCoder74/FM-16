; Text input is stored in the actual story buffer, including preloaded text.
.equ linebuf,66
.equ from,68
.equ upto,70
.equ word_start,72
.equ count,74
.equ outptr,76
.equ capacity,78
.equ encoded,160
.equ codes,176
read_char:
call flush
call persist
call input_key
jmp result
input_key:
call get_key
ldi r1,27
cmp r0,r1
jz menu
ldi r1,335
cmp r0,r1
jnc ascii
ldi r1,338
cmp r0,r1
jz up_key
dec r1
cmp r0,r1
jz down_key
dec r1
cmp r0,r1
jz left_key
ldi r0,132
ret
up_key:
ldi r0,129
ret
down_key:
ldi r0,130
ret
left_key:
ldi r0,131
ret
ascii:
ldi r1,65
cmp r0,r1
jnc normal_key
ldi r1,91
cmp r0,r1
jc normal_key
ldi r1,32
add r0,r1
normal_key:
ret
read_line:
call flush
call persist
ld r0,[r10]
st r0,[r10],linebuf
ld r0,[r10],2
st r0,[r10],parse_pos
ldi r0,dictionary
st r0,[r10],dict
ldi r0,0
st r0,[r10],skip
st r0,[r10],lines_out
edit_loop:
; A reverse-space caret is visible only while waiting for a command.
ld r6,[r10],col
ldi r0,80
cmp r6,r0
jc full_row
ld r7,[r10],style
ldi r0,1
st r0,[r10],style
ldi r0,32
call draw
st r6,[r10],col
st r7,[r10],style
push r6
call refresh
pop r6
ldi r0,32
call draw
st r6,[r10],col
jmp await_input
full_row:
call refresh
await_input:
call input_key
ld r2,[r10],linebuf
ldi r3,17
ldb r4,[r2],1
ldi r1,13
cmp r0,r1
jz entered
ldi r1,8
cmp r0,r1
jz backspace
ldi r1,32
cmp r0,r1
jnc edit_loop
ldi r1,127
cmp r0,r1
jc edit_loop
ldb r1,[r2]
cmp r4,r1
jc edit_loop
inc r4
stb r4,[r2],1
add r2,r4
stb r0,[r2],1
push r0
ld r0,[r10],col
ldi r1,80
cmp r0,r1
jnc echo
call line_break
echo:
pop r0
call draw
jmp edit_loop
backspace:
test r4,r4
jz edit_loop
dec r4
stb r4,[r2],1
ld r6,[r10],col
test r6,r6
jnz remove_char
ld r1,[r10],row
test r1,r1
jz edit_loop
dec r1
st r1,[r10],row
ldi r6,80
remove_char:
dec r6
st r6,[r10],col
ldi r0,32
call draw
st r6,[r10],col
jmp edit_loop
entered:
mov r7,r4
record_input:
test r7,r7
jz end_input
ldb r6,[r2],2
push r2
push r3
push r7
call script_char
pop r7
pop r3
pop r2
inc r2
dec r7
jmp record_input
end_input:
ldi r0,13
call emit
call parse_line
ldi r0,13
jmp result

tokenise:
st r0,[r10],linebuf
st r1,[r10],parse_pos
ldi r0,3
cmp r6,r0
jnc default_dict
test r2,r2
jnz custom_dict
default_dict:
ldi r2,dictionary
custom_dict:
st r2,[r10],dict
ldi r0,4
cmp r6,r0
jc set_skip
ldi r3,0
set_skip:
st r3,[r10],skip
call parse_line
jmp next_inst
parse_line:
ld r2,[r10],parse_pos
test r2,r2
jz parsed
ldi r3,17
ldb r0,[r2]
st r0,[r10],capacity
ldi r0,0
stb r0,[r2],1
inc r2
inc r2
st r2,[r10],outptr
ld r2,[r10],linebuf
ldb r0,[r2],1
inc r2
inc r2
add r0,r2
st r0,[r10],upto
st r2,[r10],from
token_start:
ld r0,[r10],capacity
test r0,r0
jz parsed
ld r2,[r10],from
ldi r3,17
ld r4,[r10],upto
cmp r2,r4
jc parsed
ldb r0,[r2]
ldi r1,32
cmp r0,r1
jnz start_word
inc r2
st r2,[r10],from
jmp token_start
start_word:
st r2,[r10],word_start
call separator
inc r2
test r0,r0
jnz end_word
more_chars:
cmp r2,r4
jc end_word
ldb r0,[r2]
ldi r1,32
cmp r0,r1
jz end_word
call separator
test r0,r0
jnz end_word
inc r2
jmp more_chars
end_word:
st r2,[r10],from
ld r0,[r10],word_start
sub r2,r0
st r2,[r10],count
mov r1,r2
call encode
call lookup
ld r4,[r10],outptr
ldi r5,17
test r0,r0
jnz put_token
ld r1,[r10],skip
test r1,r1
jnz skip_token
put_token:
mov r1,r0
mov r0,r4
call putw
ld r1,[r10],count
stb r1,[r4],2
ld r1,[r10],word_start
ld r0,[r10],linebuf
sub r1,r0
stb r1,[r4],3
skip_token:
ldi r1,4
add r4,r1
st r4,[r10],outptr
ld r2,[r10],parse_pos
ldi r3,17
ldb r1,[r2],1
inc r1
stb r1,[r2],1
ld r0,[r10],capacity
dec r0
st r0,[r10],capacity
jmp token_start
parsed:
ret
separator:
ld r6,[r10],dict
ldi r7,17
ldb r1,[r6]
add r6,r1
sep_loop:
test r1,r1
jz not_sep
ldb r5,[r6]
cmp r0,r5
jz sep
dec r6
dec r1
jmp sep_loop
not_sep:
ldi r0,0
ret
sep:
ldi r0,1
ret

; Build nine Z-characters, pad with 5, then pack three big-endian words.
encode_text:
add r0,r2
call encode
ld r2,[r10],6
ldi r3,17
ldi r4,encoded
ldi r5,16
ldi r1,6
copy_encoded:
ldb r0,[r4]
stb r0,[r2]
inc r4
inc r2
dec r1
jnz copy_encoded
jmp next_inst
encode:
mov r4,r0
ldi r5,17
mov r6,r1
ldi r2,codes
ldi r3,16
encode_loop:
ldi r1,codes+9
cmp r2,r1
jc pack_codes
test r6,r6
jz pad_code
dec r6
ldb r0,[r4]
inc r4
ldi r1,32
cmp r0,r1
jz encode_space
push r4
push r5
ldi r4,0
ldi r5,0
search_alpha:
lpmb r1,[r4],alphabets
cmp r0,r1
jz letter_found
inc r4
ldi r1,78
cmp r4,r1
jnz search_alpha
ldi r1,5
stb r1,[r2]
inc r2
inc r1
stb r1,[r2]
inc r2
mov r1,r0
ldi r4,5
shr r1,r4
stb r1,[r2]
inc r2
ldi r1,31
and r0,r1
jmp alpha_done
letter_found:
ldi r1,26
cmp r4,r1
jnc alpha_simple
mov r0,r4
div r0,r1
inc r0
inc r0
inc r0
stb r0,[r2]
inc r2
mod r4,r1
alpha_simple:
ldi r0,6
add r0,r4
alpha_done:
pop r5
pop r4
jmp store_code
encode_space:
ldi r0,0
jmp store_code
pad_code:
ldi r0,5
store_code:
stb r0,[r2]
inc r2
jmp encode_loop
pack_codes:
ldi r2,codes
ldi r4,encoded
ldi r5,16
ldi r6,3
pack_word:
ldi r0,0
ldi r7,3
pack_one:
ldi r1,5
shl r0,r1
ldb r1,[r2]
or r0,r1
inc r2
dec r7
jnz pack_one
dec r6
jnz pack_more
ldi r1,32768
or r0,r1
pack_more:
stb r0,[r4],1
ldi r1,8
shr r0,r1
stb r0,[r4]
inc r4
inc r4
test r6,r6
jnz pack_word
ret
; Linear search handles sorted and unsorted dictionaries identically.
lookup:
ld r2,[r10],dict
ldi r3,17
ldb r0,[r2]
add r2,r0
ldb r6,[r2],1
inc r2
inc r2
mov r0,r2
call getw
test r0,r0
jge sorted
neg r0
sorted:
mov r7,r0
inc r2
inc r2
dict_entry:
test r7,r7
jz unknown
ldi r4,encoded
ldi r5,16
push r2
compare_byte:
ldb r0,[r2]
ldb r1,[r4]
cmp r0,r1
jnz different
inc r2
inc r4
ldi r1,encoded+6
cmp r4,r1
jnz compare_byte
pop r0
ret
different:
pop r2
add r2,r6
dec r7
jmp dict_entry
unknown:
ldi r0,0
ret
