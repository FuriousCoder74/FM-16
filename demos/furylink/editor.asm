; FuryEdit. Cursor and end are byte offsets within DRAM bank 16.
.equ document,1024
.equ limit,document+8192
.equ scratch,limit
.section PRAM
ldi r12,0
ldi r13,242
ldi r4,document
mov r5,r4
redraw:
ldi r6,help_text
status_line:
call clear_screen
mov r10,r6
call say
; Find the first visible byte by walking backwards at most 12 lines.
mov r2,r4
ldi r3,16
ldi r6,12
ldi r7,0
previous:
ldi r0,document
cmp r2,r0
jz draw
dec r2
ldb r0,[r2]
ldi r1,10
cmp r0,r1
jz previous_line
inc r7
ldi r0,68
cmp r7,r0
jl previous
previous_line:
ldi r7,0
dec r6
jnz previous
inc r2
draw:
ldi r6,26
ldi r7,0
draw_next:
cmp r2,r4
jnz no_cursor
ldi r0,95
call put_char
no_cursor:
cmp r2,r5
jz edit_key
ldb r0,[r2]
inc r2
ldi r1,10
cmp r0,r1
jz draw_line
call put_char
inc r7
ldi r1,68
cmp r7,r1
jl draw_next
draw_line:
ldi r0,10
call put_char
ldi r7,0
dec r6
jnz draw_next
edit_key:
call key_press
ldi r1,27
cmp r0,r1
jz ask_exit
ldi r1,314
cmp r0,r1
jz print_doc
inc r1
cmp r0,r1
jz save_doc
inc r1
cmp r0,r1
jz open_doc
ldi r1,335
cmp r0,r1
jz right_key
inc r1
cmp r0,r1
jz left_key
ldi r1,8
cmp r0,r1
jz erase
ldi r1,13
cmp r0,r1
jnz check_ascii
ldi r0,10
jmp insert
check_ascii:
ldi r1,32
cmp r0,r1
jl edit_key
ldi r1,95
cmp r0,r1
jg edit_key
insert:
ldi r1,limit
cmp r5,r1
jz full
mov r2,r5
ldi r3,16
shift_right:
cmp r2,r4
jz place
ldb r1,[r2],-1
stb r1,[r2]
dec r2
jmp shift_right
place:
stb r0,[r2]
inc r4
inc r5
jmp redraw
full:
ldi r6,full_text
jmp status_line
right_key:
cmp r4,r5
jz edit_key
inc r4
jmp redraw
left_key:
ldi r1,document
cmp r4,r1
jz edit_key
dec r4
jmp redraw
erase:
ldi r1,document
cmp r4,r1
jz edit_key
mov r2,r4
ldi r3,16
dec r4
shift_left:
cmp r2,r5
jz erased
ldb r1,[r2]
stb r1,[r2],-1
inc r2
jmp shift_left
erased:
dec r5
jmp redraw
ask_exit:
call clear_screen
ldi r10,confirm
call say
call key_press
ldi r1,89
cmp r0,r1
jnz redraw
int 1

print_doc:
ldi r0,document
cmp r5,r0
jz redraw
ldi r0,4
call find_port
jnz unavailable
ldi r0,1
st r0,[r6],12
ldi r0,2
st r0,[r6],12
call clear_screen
ldi r10,printing
call say
ldi r2,document
ldi r3,16
send_text:
ld r0,[r6]
ldi r1,4
cmp r0,r1
jnz unavailable
ld r0,[r12],KEY-MODEL
ldi r1,27
cmp r0,r1
jz cancel_job
ld r0,[r6],36
ldi r1,128
test r0,r1
jnz cancel_job
cmp r2,r5
jz drain
ldi r1,2
test r0,r1
jz send_text
ldb r0,[r2]
st r0,[r6],16
inc r2
jmp send_text
drain:
ldi r1,64
test r0,r1
jnz send_text
ldi r0,3
st r0,[r6],12
ld r0,[r6],36
ldi r1,32
test r0,r1
jz unavailable
ldi r6,printed
jmp status_line
cancel_job:
ldi r0,1
st r0,[r6],12
unavailable:
ldi r6,no_printer
jmp status_line

; Stage Open separately so a failed read cannot destroy the document.
save_doc:
ldi r0,document
cmp r5,r0
jz redraw
ldi r6,7
ldi r7,save_msg
jmp filename
open_doc:
ldi r6,0
ldi r7,open_msg
filename:
call clear_screen
mov r10,r7
call say
ldi r2,0
ldi r3,16
name_key:
call key_press
ldi r1,27
cmp r0,r1
jz redraw
ldi r1,13
cmp r0,r1
jz named
ldi r1,33
cmp r0,r1
jl name_key
ldi r1,90
cmp r0,r1
jg name_key
ldi r1,12
cmp r2,r1
jge name_key
stb r0,[r2]
inc r2
call put_char
jmp name_key
named:
test r2,r2
jz redraw
ldi r0,0
stb r0,[r2]
push r4
push r5
ldi r2,0
ldi r4,document
sub r5,r4
mov r4,r5
mov r0,r6
int 3
test r0,r0
jnz file_error
test r6,r6
jnz write_doc
test r2,r2
jnz close_error
ldi r0,8192
cmp r1,r0
jg close_error
test r1,r1
jle close_error
mov r4,r1
ldi r2,scratch
ldi r0,1
int 3
test r0,r0
jnz close_error
ldi r0,4
int 3
test r0,r0
jnz file_error
ldi r2,document
mov r6,r4
copy_doc:
ldb r0,[r2],8192
stb r0,[r2]
inc r2
dec r6
jnz copy_doc
pop r5
pop r4
mov r5,r2
ldi r4,document
jmp redraw
write_doc:
ldi r2,document
ldi r0,2
int 3
test r0,r0
jnz close_error
ldi r0,4
int 3
test r0,r0
jnz file_error
pop r5
pop r4
ldi r6,saved_text
jmp status_line
close_error:
ldi r0,4
int 3
file_error:
pop r5
pop r4
ldi r6,error_text
jmp status_line
.include "common.inc"
help_text: .string "FURYEDIT    F1 PRINT    F2 SAVE AS    F3 OPEN    ESC EXIT\n\n\0"
full_text: .string "DOCUMENT FULL   8192 BYTES\n\n\0"
confirm: .string "EXIT AND DISCARD UNSAVED CHANGES? Y TO CONFIRM\n\0"
printing: .string "PRINTING   CHECK PAPER IF PAUSED   ESC CANCEL\n\0"
printed: .string "PRINTED   OPEN THE JOB IN THE MAC FURYLINK MENU\n\n\0"
no_printer: .string "PRINT CANCELLED OR PRINTER UNAVAILABLE   F1 RETRY\n\n\0"
save_msg: .string "SAVE AS   NEW NAME UP TO 12 CHARACTERS   ESC CANCEL\n\0"
open_msg: .string "OPEN REPLACES CURRENT TEXT   ENTER NAME OR ESC TO CANCEL\n\0"
error_text: .string "FILE ERROR   CHECK NAME SIZE AND DISK ACCESS\n\n\0"
saved_text: .string "SAVED   F1 PRINT   F2 SAVE AS   F3 OPEN   ESC EXIT\n\n\0"
