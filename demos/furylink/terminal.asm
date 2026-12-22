.section PRAM
ldi r12,0
ldi r13,242
call clear_screen
ldi r10,title_text
call say
connect:
ldi r0,3
call find_port
jz running
ldi r10,missing
call say
call key_press
ldi r1,27
cmp r0,r1
jz quit
jmp connect
running:
ldi r4,0
poll:
ld r0,[r6]
ldi r1,3
cmp r0,r1
jnz connect
ld r0,[r6],8
test r0,r0
jz keyboard
ld r0,[r6],14
ldi r1,13
cmp r0,r1
jz poll
ldi r1,10
cmp r0,r1
jz new_line
call put_char
inc r4
ldi r0,70
cmp r4,r0
jl poll
new_line:
ldi r0,10
call put_char
jmp running
keyboard:
ld r0,[r12],KEY-MODEL
ldi r1,0
cmp r0,r1
jle poll
ldi r1,27
cmp r0,r1
jz quit
ldi r1,314
cmp r0,r1
jz hangup
inc r1
cmp r0,r1
jz speed
ldi r1,128
cmp r0,r1
jge poll
ld r2,[r6],36
ldi r1,2
test r2,r1
jz poll
st r0,[r6],16
jmp poll
speed:
ld r0,[r6],52
ldi r1,9600
cmp r0,r1
jnz fast
ldi r0,1200
ldi r10,slow_msg
jmp set_speed
fast:
mov r0,r1
ldi r10,fast_msg
set_speed:
st r0,[r6],52
call say
jmp running
hangup:
ldi r0,1
st r0,[r6],12
ldi r10,offline
call say
jmp running
quit: int 1
.include "common.inc"
title_text: .string "FURYTERMINAL   9600 8N1   F1 HANG UP   F2 BAUD   ESC EXIT\nATDT1 BBS   ATDT2 ECHO   ATDT3 BUSY   ATDT4 NO ANSWER\n\n\0"
missing: .string "INSTALL MODEM AND PRESS RETURN\n\0"
offline: .string "\nHUNG UP   9600\n\0"
slow_msg: .string "\n1200 BAUD\n\0"
fast_msg: .string "\n9600 BAUD\n\0"
