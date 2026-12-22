play_game:
ldi r0,0
st r0,[r10],choice
restart:
ldi r14,64000
ldi r15,19
ldi r0,200
ldi r1,287
ldi r2,0
ldi r3,17
call read_disk
jnz exit
; Calculate VERIFY against the original bytes, before changing the header.
ldi r2,64
ldi r3,17
ldi r4,0
ldi r5,19
ldi r6,story_end
sum_bank:
ldb r0,[r2]
add r4,r0
inc r2
jnz sum_bank
inc r3
cmp r3,r5
jnz sum_bank
sum_tail:
ldb r0,[r2]
add r4,r0
inc r2
cmp r2,r6
jnz sum_tail
st r4,[r10],verified
ldi r0,0
ldi r2,0
ldi r3,16
ldi r4,4096
init_state:
st r0,[r2]
inc r2
inc r2
dec r4
jnz init_state
st r0,[r10],undo_valid
st r0,[r10],script_size
ldi r0,zstack
st r0,[r10],zsp
ld r0,[r12],SAMPLES-MODEL
st r0,[r10],seed
ldi r2,0
ldi r3,17
ldi r0,0x1c
stb r0,[r2],1
ldi r0,0x10
stb r0,[r2],17
ldi r0,6
stb r0,[r2],30
ldi r0,70
stb r0,[r2],31
ldi r0,25
stb r0,[r2],32
stb r0,[r2],37
ldi r0,80
stb r0,[r2],33
stb r0,[r2],35
ldi r0,1
stb r0,[r2],38
stb r0,[r2],39
stb r0,[r2],50
stb r0,[r2],51
ldi r0,2
stb r0,[r2],44
ldi r0,9
stb r0,[r2],45
call init_screen
ldi r0,6
call getw
mov r8,r0
ldi r9,17
jmp next_inst

; Fetch advances a 32-bit physical pointer. Story words are big endian.
fetch:
ldb r0,[r8]
inc r8
jnz fetched
inc r9
fetched:
ret
fetch_word:
push r1
call fetch
mov r1,r0
ldi r0,8
shl r1,r0
call fetch
or r0,r1
pop r1
ret
getb:
push r2
push r3
mov r2,r0
ldi r3,17
ldb r0,[r2]
pop r3
pop r2
ret
getw:
push r2
push r3
mov r2,r0
ldi r3,17
ldb r0,[r2]
ldi r3,8
shl r0,r3
ldi r3,17
ldb r2,[r2],1
or r0,r2
pop r3
pop r2
ret
putw:
push r2
push r3
mov r2,r0
ldi r3,17
stb r1,[r2],1
mov r0,r1
ldi r3,8
shr r0,r3
ldi r3,17
stb r0,[r2]
pop r3
pop r2
ret
; Variable access preserves R2 through R9. Variable zero can pop,
; push or refer indirectly to the existing top word.
readvar:
test r0,r0
jnz peek
ld r0,[r10],zsp
dec r0
dec r0
st r0,[r10],zsp
jmp read_slot
peek:
test r0,r0
jnz named
ld r0,[r10],zsp
dec r0
dec r0
jmp read_slot
named:
ldi r1,16
cmp r0,r1
jc read_global
add r0,r0
ld r1,[r10],fp
add r0,r1
ldi r1,8
add r0,r1
read_slot:
push r2
push r3
mov r2,r0
ldi r3,16
ld r0,[r2]
pop r3
pop r2
ret
read_global:
add r0,r0
ldi r1,globals-32
add r0,r1
jmp getw
writevar:
test r0,r0
jnz replace
ld r0,[r10],zsp
push r0
inc r0
inc r0
st r0,[r10],zsp
pop r0
jmp write_slot
replace:
test r0,r0
jnz named_write
ld r0,[r10],zsp
dec r0
dec r0
jmp write_slot
named_write:
push r2
ldi r2,16
cmp r0,r2
jc write_global
add r0,r0
ld r2,[r10],fp
add r0,r2
ldi r2,8
add r0,r2
pop r2
write_slot:
push r2
push r3
mov r2,r0
ldi r3,8192
cmp r2,r3
jc invalid
ldi r3,16
st r1,[r2]
pop r3
pop r2
ret
write_global:
add r0,r0
ldi r2,globals-32
add r0,r2
pop r2
jmp putw

; Decode short, long, variable and extended forms to a compact table.
next_inst:
call fetch
mov r4,r0
ldi r1,128
cmp r0,r1
jnc long_form
ldi r1,176
cmp r0,r1
jnc short_form
ldi r1,190
cmp r0,r1
jz extended
ldi r1,192
cmp r0,r1
jnc zero_form
ldi r1,224
cmp r0,r1
jnc two_var
ldi r1,160
sub r4,r1
jmp var_types
two_var:
ldi r1,31
and r4,r1
jmp var_types
extended:
call fetch
ldi r1,96
add r0,r1
mov r4,r0
var_types:
call fetch
mov r5,r0
ldi r1,8
shl r5,r1
ldi r1,76
cmp r4,r1
jz double_types
ldi r1,90
cmp r4,r1
jz double_types
ldi r1,255
or r5,r1
jmp operands
double_types:
call fetch
or r5,r0
jmp operands
zero_form:
ldi r1,128
sub r4,r1
ldi r5,65535
jmp operands
short_form:
ldi r1,15
and r4,r1
ldi r1,32
add r4,r1
ldi r1,10
shl r0,r1
ldi r5,16383
or r5,r0
jmp operands
long_form:
ldi r1,31
and r4,r1
ldi r5,0x5fff
ldi r1,64
test r0,r1
jz second_type
ldi r1,0xc000
xor r5,r1
second_type:
ldi r1,32
test r0,r1
jz operands
ldi r1,0x3000
xor r5,r1
operands:
st r4,[r10],opcode
ldi r6,0
ldi r7,16
arg_loop:
ldi r1,16
cmp r6,r1
jz dispatch
mov r0,r5
ldi r1,14
shr r0,r1
ldi r1,3
cmp r0,r1
jz dispatch
test r0,r0
jz wide_arg
dec r0
jz byte_arg
call fetch
call readvar
jmp arg_ready
wide_arg:
call fetch_word
jmp arg_ready
byte_arg:
call fetch
arg_ready:
st r0,[r6]
inc r6
inc r6
add r5,r5
add r5,r5
jmp arg_loop
dispatch:
ldi r1,1
shr r6,r1
st r6,[r10],argc
ldi r1,126
cmp r4,r1
jc invalid
add r4,r4
ldi r5,0
lpm r4,[r4],op_table
ld r0,[r10]
ld r1,[r10],2
ld r2,[r10],4
ld r3,[r10],6
jmpr [r4]
op_table:
.word invalid,je,less,greater,dec_check,inc_check,jin,has_bits
.word bit_or,bit_and,test_attr,set_attr,clear_attr,store,insert_obj,loadw
.word loadb,get_prop,get_prop_addr,next_prop,plus,minus,times,divide
.word remainder,call_s,call_n,set_colour,throw,invalid,invalid,invalid
.word iszero,sibling,child,parent,prop_len,increase,decrease,print_addr
.word call_s,remove_obj,print_obj,zret,jump,print_paddr,load,call_n
.word rtrue,rfalse,inline_text,print_ret,next_inst,invalid,invalid,restart
.word ret_pop,catch_frame,menu,newline,next_inst,verify,invalid,yes
.word call_s,storew,storeb,put_prop,read_line,print_char,print_num,random
.word stack_push,pull,split_win,select_win,call_s,erase_win,erase_line,z_cursor
.word get_cursor,text_style,next_inst,output_stream,next_inst,next_inst,read_char,scan_table
.word bit_not,call_n,call_n,tokenise,encode_text,copy_table,print_table,check_arg
.word save_game,restore_game,log_shift,art_shift,set_font,invalid,invalid,invalid
.word invalid,save_undo,restore_undo,print_char,unicode,set_colour,invalid,invalid
.word invalid,invalid,invalid,invalid,invalid,invalid,invalid,invalid
.word invalid,invalid,invalid,invalid,invalid,invalid
verify:
ld r0,[r10],verified
ldi r1,0xbf86
cmp r0,r1
jz yes
jmp no
invalid:
ldi r0,0xffff
st r0,[r10],magic
ldi r0,13
call emit
ldi r0,bad_text
call message
call flush
call get_key
jmp menu

call_s:
call fetch
jmp invoke
call_n:
ldi r0,256
invoke:
ld r2,[r10]
test r2,r2
jnz nonzero_call
ldi r1,0
jmp deliver
nonzero_call:
ld r4,[r10],zsp
ldi r5,16
ldi r1,8140
cmp r4,r1
jc invalid
ld r1,[r10],fp
st r1,[r4]
st r8,[r4],2
st r9,[r4],4
st r0,[r4],6
dec r6
st r6,[r4],8
st r4,[r10],fp
mov r8,r2
mov r9,r2
ldi r1,14
shr r9,r1
ldi r1,17
add r9,r1
add r8,r8
add r8,r8
call fetch
ldi r1,16
cmp r0,r1
jc invalid
ldi r1,10
add r4,r1
ldi r2,2
ldi r3,16
test r0,r0
jz locals_done
init_local:
ldi r1,0
test r6,r6
jz zero_local
ld r1,[r2]
inc r2
inc r2
dec r6
zero_local:
st r1,[r4]
inc r4
inc r4
dec r0
jnz init_local
locals_done:
st r4,[r10],zsp
jmp next_inst
ret_pop:
ldi r0,0
call readvar
jmp zret
rtrue:
ldi r0,1
jmp zret
rfalse:
ldi r0,0
jmp zret
throw:
st r1,[r10],fp
zret:
mov r1,r0
ld r2,[r10],fp
test r2,r2
jz menu
ldi r3,16
st r2,[r10],zsp
ld r0,[r2]
st r0,[r10],fp
ld r8,[r2],2
ld r9,[r2],4
ld r0,[r2],6
deliver:
ldi r2,256
cmp r0,r2
jz next_inst
call writevar
jmp next_inst
catch_frame:
ld r0,[r10],fp
result:
mov r1,r0
call fetch
call writevar
jmp next_inst
yes:
ldi r2,128
jmp branch
no:
ldi r2,0
branch:
call fetch
mov r3,r0
ldi r1,63
and r0,r1
ldi r1,64
test r3,r1
jnz short_branch
ldi r1,10
shl r0,r1
ldi r1,2
sar r0,r1
mov r4,r0
call fetch
or r0,r4
short_branch:
xor r3,r2
ldi r1,128
test r3,r1
jnz next_inst
test r0,r0
jz rfalse
ldi r1,1
cmp r0,r1
jz rtrue
jump:
dec r0
dec r0
test r0,r0
jge forward
dec r9
forward:
add r8,r0
jnc next_inst
inc r9
jmp next_inst
je:
cmp r0,r1
jz yes
ldi r1,3
cmp r6,r1
jnc no
cmp r0,r2
jz yes
ldi r1,4
cmp r6,r1
jnc no
cmp r0,r3
jz yes
jmp no
less:
cmp r0,r1
jl yes
jmp no
greater:
cmp r0,r1
jg yes
jmp no
has_bits:
and r0,r1
cmp r0,r1
jz yes
jmp no
iszero:
test r0,r0
jz yes
jmp no
bit_or:
or r0,r1
jmp result
bit_and:
and r0,r1
jmp result
bit_not:
not r0
jmp result
plus:
add r0,r1
jmp result
minus:
sub r0,r1
jmp result
times:
mul r0,r1
jmp result
divide:
test r1,r1
jz invalid
div.s r0,r1
jmp result
remainder:
test r1,r1
jz invalid
mod.s r0,r1
jmp result
loadw:
add r1,r1
add r0,r1
call getw
jmp result
loadb:
add r0,r1
call getb
jmp result
storew:
add r1,r1
add r0,r1
mov r1,r2
call putw
jmp next_inst
storeb:
add r0,r1
mov r4,r0
ldi r5,17
stb r2,[r4]
jmp next_inst
store:
call replace
jmp next_inst
load:
call peek
jmp result
stack_push:
mov r1,r0
ldi r0,0
call writevar
jmp next_inst
pull:
ldi r0,0
call readvar
mov r1,r0
ld r0,[r10]
jmp store
increase:
inc_check:
call peek
inc r0
jmp updated
decrease:
dec_check:
call peek
dec r0
updated:
mov r1,r0
ld r0,[r10]
call replace
ld r0,[r10],opcode
ldi r2,4
cmp r0,r2
jz lowered
inc r2
cmp r0,r2
jnz next_inst
ld r0,[r10],2
cmp r1,r0
jg yes
jmp no
lowered:
ld r0,[r10],2
cmp r1,r0
jl yes
jmp no
check_arg:
ld r2,[r10],fp
ldi r3,16
ld r1,[r2],8
cmp r1,r0
jc yes
jmp no
log_shift:
test r1,r1
jl shift_right
shift_left:
shl r0,r1
jmp result
shift_right:
neg r1
shr r0,r1
jmp result
art_shift:
test r1,r1
jge shift_left
neg r1
sar r0,r1
jmp result
random:
ld r2,[r10],seed
test r0,r0
jg generate
neg r0
jnz use_seed
ld r0,[r12],SAMPLES-MODEL
use_seed:
st r0,[r10],seed
ldi r0,0
jmp result
generate:
ldi r1,25173
mul r2,r1
ldi r1,13849
add r2,r1
st r2,[r10],seed
mod r2,r0
inc r2
mov r0,r2
jmp result
