; Version 5 object entries have six attribute bytes and four words.
object:
push r1
ldi r1,14
mul r0,r1
ldi r1,objects+126-14
add r0,r1
pop r1
ret
parent:
call object
ldi r1,6
add r0,r1
call getw
jmp result
jin:
call object
ldi r2,6
add r0,r2
call getw
cmp r0,r1
jz yes
jmp no
child:
ldi r1,10
jmp relative
sibling:
ldi r1,8
relative:
call object
add r0,r1
call getw
store_branch:
push r0
mov r1,r0
call fetch
call writevar
pop r0
test r0,r0
jnz yes
jmp no
remove_obj:
call detach
jmp next_inst
insert_obj:
call detach
ld r0,[r10],2
call object
ldi r1,10
add r0,r1
mov r5,r0
call getw
mov r1,r0
mov r0,r4
inc r0
inc r0
call putw
mov r0,r4
ld r1,[r10],2
call putw
mov r0,r5
ld r1,[r10]
call putw
jmp next_inst
; R4 = address of parent field on return.
detach:
call object
ldi r1,6
add r0,r1
mov r4,r0
call getw
test r0,r0
jz detached
call object
ldi r1,10
add r0,r1
ld r6,[r10]
find_link:
mov r5,r0
call getw
cmp r0,r6
jz unlink
test r0,r0
jz invalid
call object
ldi r1,8
add r0,r1
jmp find_link
unlink:
mov r0,r4
inc r0
inc r0
call getw
mov r1,r0
mov r0,r5
call putw
ldi r1,0
mov r0,r4
call putw
mov r0,r4
inc r0
inc r0
call putw
detached:
ret
attribute:
call object
mov r2,r1
ldi r3,3
shr r2,r3
add r2,r0
ldi r3,17
ldb r0,[r2]
ldi r4,7
and r1,r4
ldi r4,128
shr r4,r1
ret
test_attr:
call attribute
test r0,r4
jnz yes
jmp no
set_attr:
call attribute
or r0,r4
stb r0,[r2]
jmp next_inst
clear_attr:
call attribute
not r4
and r0,r4
stb r0,[r2]
jmp next_inst

prop_base:
call object
ldi r1,12
add r0,r1
jmp getw
print_obj:
call prop_base
inc r0
jmp print_addr
prop_len:
test r0,r0
jz result
dec r0
call getb
call length
jmp result
length:
ldi r1,128
test r0,r1
jz small_prop
ldi r1,63
and r0,r1
jnz size_done
ldi r0,64
size_done:
ret
small_prop:
ldi r1,6
shr r0,r1
inc r0
ret
; Search descending property IDs. R4 data address, R5 length,
; R6 requested ID, R7 header. Zero address means absent.
property:
mov r6,r1
call prop_base
mov r4,r0
call getb
add r0,r0
add r4,r0
inc r4
test r6,r6
jz prop_done
prop_loop:
mov r0,r4
call getb
mov r7,r0
ldi r1,63
and r7,r1
cmp r7,r6
jnc absent
inc r4
ldi r1,128
test r0,r1
jz size_known
mov r0,r4
call getb
inc r4
size_known:
call length
mov r5,r0
cmp r7,r6
jz prop_done
add r4,r5
jmp prop_loop
absent:
ldi r4,0
prop_done:
ret
get_prop_addr:
call property
mov r0,r4
jmp result
next_prop:
call property
mov r0,r4
test r6,r6
jz first_prop
add r0,r5
first_prop:
call getb
ldi r1,63
and r0,r1
jmp result
get_prop:
call property
mov r0,r4
test r4,r4
jnz present
ldi r0,objects-2
add r0,r6
add r0,r6
jmp word_prop
present:
dec r5
jnz word_prop
call getb
jmp result
word_prop:
call getw
jmp result
put_prop:
call property
test r4,r4
jz invalid
ld r1,[r10],4
dec r5
jz byte_prop
mov r0,r4
call putw
jmp next_inst
byte_prop:
ldi r5,17
stb r1,[r4]
jmp next_inst

copy_table:
test r1,r1
jnz move_table
mov r4,r0
ldi r5,17
ldi r0,0
test r2,r2
jz next_inst
clear_table:
stb r0,[r4]
inc r4
dec r2
jnz clear_table
jmp next_inst
move_table:
mov r4,r0
mov r6,r1
ldi r5,17
ldi r7,17
ldi r3,1
test r2,r2
jz next_inst
jl forced
cmp r4,r6
jc copy_bytes
add r4,r2
add r6,r2
dec r4
dec r6
neg r3
jmp copy_bytes
forced:
neg r2
copy_bytes:
ldb r0,[r4]
stb r0,[r6]
add r4,r3
add r6,r3
dec r2
jnz copy_bytes
jmp next_inst
scan_table:
mov r5,r0
mov r4,r1
ldi r0,4
cmp r6,r0
jc scan_start
ldi r3,130
scan_start:
mov r6,r3
ldi r1,127
and r6,r1
ldi r1,128
scan_loop:
test r2,r2
jz no_match
mov r0,r4
test r3,r1
jz scan_byte
call getw
jmp compare
scan_byte:
call getb
compare:
cmp r0,r5
jz match
add r4,r6
dec r2
jmp scan_loop
no_match:
ldi r4,0
match:
mov r0,r4
jmp store_branch
