; System Desk. All offsets, sizes and measurements displayed in hex.
.equ selection,0
.equ page,2
.equ tab,4
.equ epoch,6
.equ bank,8
.equ result,10
.equ directory,1024
.equ data,4096
.section DRAM
.word 0,0,0,0,16,0
copyname: .string "SNAP.BIN\0"
.section PRAM
ldi r12,0
ldi r13,242
ldi r6,0
ldi r7,16
disk_page:
ldi r0,0
st r0,[r6],tab
ld r0,[r12],MEDIA_GEN-MODEL
st r0,[r6],epoch
ldi r0,1
st r0,[r12],CHANNEL-MODEL
ldi r0,68
st r0,[r12],LBA-MODEL
ldi r0,4
st r0,[r12],SECTORS-MODEL
ldi r0,0
st r0,[r12],SECTORS_H-MODEL
ldi r0,directory
st r0,[r12],TARGET-MODEL
ldi r0,16
st r0,[r12],TARGET_H-MODEL
ldi r0,512
st r0,[r12],ACK0-MODEL
ldi r0,1
st r0,[r12],DISK-MODEL
wait 512
ld r0,[r12],DISK_STATUS-MODEL
ldi r1,2
cmp r0,r1
jnz failed
call header
ldi r10,list_title
call print
ld r4,[r6],selection
ldi r0,56
and r4,r0
ldi r5,8
entry:
ld r0,[r6],selection
cmp r4,r0
ldi r10,space
jnz unselected
ldi r10,arrow
unselected:
call print
mov r0,r4
call hex
call gap
call record
ldi r1,12
name_loop:
ldb r0,[r2]
call put
inc r2
dec r1
jnz name_loop
call gap
ld r0,[r2],2
call hex
call gap
ld r0,[r2],6
call hex
ld r0,[r2],4
call hex
call newline
inc r4
dec r5
jnz entry
jmp idle
record:
mov r2,r4
ldi r3,32
mul r2,r3
ldi r3,directory
add r2,r3
ldi r3,16
ret
duplicate:
ld r0,[r6],tab
test r0,r0
jnz idle
ld r0,[r6],epoch
ld r1,[r12],MEDIA_GEN-MODEL
cmp r0,r1
jnz failed
ld r4,[r6],selection
call record
ld r0,[r2],12
test r0,r0
jnz failed
ld r0,[r2],18
test r0,r0
jnz failed
ld r4,[r2],16
test r4,r4
jz failed
ldi r0,61441
cmp r4,r0
jc failed
; Ensure a NUL after a twelve-character name.
ldi r0,0
st r0,[r2],12
int 3
test r0,r0
jnz failed
cmp r1,r4
jnz failed
test r2,r2
jnz failed
ldi r0,1
ldi r2,data
int 3
test r0,r0
jnz failed
ldi r0,4
int 3
ld r0,[r6],epoch
ld r1,[r12],MEDIA_GEN-MODEL
cmp r0,r1
jnz failed
ldi r0,7
ldi r2,copyname&65535
int 3
test r0,r0
jnz failed
ldi r0,2
ldi r2,data
int 3
test r0,r0
jnz failed
ldi r0,4
int 3
jmp disk_page
failed:
call header
ldi r10,error_text
call print
jmp idle
memory:
ldi r0,1
st r0,[r6],tab
call header
ldi r10,mem_title
call print
ld r2,[r6],page
ld r3,[r6],bank
ldi r4,16
line_loop:
mov r0,r3
call hex
mov r0,r2
call hex
call gap
ldi r5,8
word_loop:
ldi r0,16
cmp r3,r0
jnc program
ld r0,[r2]
jmp output
program:
lpm r0,[r2]
output:
call hex
call gap
inc r2
inc r2
dec r5
jnz word_loop
call newline
dec r4
jnz line_loop
jmp idle
profile:
ldi r0,2
st r0,[r6],tab
call header
ldi r10,prof_title
call print
ld r0,[r12],CORE_STATUS-MODEL
call hex
ldi r10,model_title
call print
ld r0,[r12],MODEL-MODEL
call hex
ldi r10,alu_title
call print
ldi r2,32768
ldi r3,7
ldi r4,13
ld r5,[r12],SAMPLES-MODEL
bench:
mul r3,r4
add r3,r2
dec r2
jnz bench
ld r0,[r12],SAMPLES-MODEL
sub r0,r5
st r0,[r6],result
call hex
ldi r10,copy_title
call print
push r6
push r7
ldi r0,4
ldi r2,0
ldi r3,16
ldi r4,0
ldi r5,17
ldi r6,32768
ldi r7,0
ld r10,[r12],SAMPLES-MODEL
int 4
ld r0,[r12],SAMPLES-MODEL
sub r0,r10
pop r7
pop r6
call hex
jmp idle
idle:
ld r0,[r12],KEY-MODEL
test r0,r0
jz sleep
jl idle
ldi r1,27
cmp r0,r1
jz quit
ldi r1,68
cmp r0,r1
jz disk_page
ldi r1,77
cmp r0,r1
jz memory
ldi r1,80
cmp r0,r1
jz profile
ldi r1,67
cmp r0,r1
jz duplicate
ldi r1,66
cmp r0,r1
jz next_bank
ldi r1,78
cmp r0,r1
jz next
ldi r1,85
cmp r0,r1
jnz idle
ldi r1,-1
jmp move
sleep:
ldi r1,1024
st r1,[r12],ACK0-MODEL
wait 1024
jmp idle
next:
ldi r1,1
move:
ld r0,[r6],tab
test r0,r0
jnz move_memory
ld r0,[r6],selection
add r0,r1
ldi r1,63
and r0,r1
st r0,[r6],selection
jmp disk_page
move_memory:
ld r0,[r6],page
ldi r2,256
mul r1,r2
add r0,r1
st r0,[r6],page
jmp memory
next_bank:
ld r0,[r6],bank
inc r0
ldi r1,20
cmp r0,r1
jnc check_program
ldi r0,0
check_program:
ldi r1,4
cmp r0,r1
jnz set_bank
ldi r0,16
set_bank:
st r0,[r6],bank
jmp memory
quit:
int 1
header:
call screen
ldi r10,title
jmp print
hex:
push r1
push r2
mov r1,r0
ldi r2,4
digit:
push r1
ldi r0,12
shr r1,r0
mov r0,r1
ldi r1,10
cmp r0,r1
jnc numeric
ldi r1,7
add r0,r1
numeric:
ldi r1,48
add r0,r1
call put
pop r1
ldi r0,4
shl r1,r0
dec r2
jnz digit
pop r2
pop r1
ret
put:
push r1
ldi r1,32
cmp r0,r1
jnc empty
ldi r1,96
cmp r0,r1
jc empty
add r0,r0
ldi r10,ascii-64
add r10,r0
jmp put_end
empty:
ldi r10,space
put_end:
pop r1
jmp print
gap:
ldi r10,space
jmp print
newline:
ldi r10,lf
print:
push r0
push r1
push r2
push r3
push r4
push r5
push r6
push r7
ldi r11,0
int 0
pop r7
pop r6
pop r5
pop r4
pop r3
pop r2
pop r1
pop r0
ret
.include "screen.inc"
ascii: .word 32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47
.word 48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63
.word 64,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79
.word 80,81,82,83,84,85,86,87,88,89,90,91,92,93,94,95
title: .string "SYSTEM DESK   /   D DISK    M MEMORY    P TIMING    ESC FURYOS\n\n\0"
list_title: .string "ROOT PAGE     N NEXT   U UP    C COPY TO NEW SNAP.BIN (60 KIB MAX)\n\n SLOT NAME         HEAD SIZE HEX\n\0"
mem_title: .string "PRAM 00-03   DRAM 10-13    B BANK    N NEXT PAGE    U PREVIOUS\n\n\0"
prof_title: .string "GEMINI-16     /     LIVE TEST    P REPEAT    ALL VALUES HEX\n\nCORE STATUS  \0"
model_title: .string "     MODEL  \0"
alu_title: .string "\n\nELAPSED AUDIO FRAMES AT 22050 HZ\n\n32768 MULTIPLY AND ADD LOOPS    \0"
copy_title: .string "\n32768 BYTE DMA 2 COPY           \0"
space: .string " \0"
arrow: .string ">\0"
lf: .string "\n\0"
error_text: .string "DISK ERROR. CHECK FILE SIZE AND FREE SPACE. USE A NEW NAME.\nD TO REFRESH. ESC TO RETURN TO FURYOS.\0"
