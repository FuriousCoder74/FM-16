.global responder, print_number
.section PRAM
responder:
coreid r0
send r0
ldi r2,4096
respond:
recv r0
not r0
send r0
dec r2
jnz respond
halt

; Print the unsigned value in R0 through the existing PRAM string service.
print_number:
ldi r1,10
mov r2,r0
mod r2,r1
div r0,r1
ldi r3,0
cmp r0,r3
jz digit
push r2
call print_number
pop r2
digit:
ldi r10,numerals
add r10,r2
add r10,r2
ldi r11,0
int 0
ret
numerals: .string "0\x001\x002\x003\x004\x005\x006\x007\x008\x009\x00"
