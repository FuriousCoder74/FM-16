; Each hardware vector saves the interrupted R0 before sharing the dispatcher.
irq0: push r0
ldi r0,0
jmp irq_enter
irq1: push r0
ldi r0,1
jmp irq_enter
irq2: push r0
ldi r0,2
jmp irq_enter
irq3: push r0
ldi r0,3
jmp irq_enter
irq4: push r0
ldi r0,4
jmp irq_enter
irq5: push r0
ldi r0,5
jmp irq_enter
irq6: push r0
ldi r0,6
jmp irq_enter
irq7: push r0
ldi r0,7
jmp irq_enter
irq8: push r0
ldi r0,8
jmp irq_enter
irq9: push r0
ldi r0,9
jmp irq_enter
irq10: push r0
ldi r0,10
jmp irq_enter
irq11: push r0
ldi r0,11
jmp irq_enter
irq12: push r0
ldi r0,12
jmp irq_enter
irq13: push r0
ldi r0,13
jmp irq_enter
irq15: push r0
ldi r0,15
jmp irq_enter
; Per-core table. A registered handler is called with R0 = vector,
; R1 = bit mask. RET returns here for register restoration and IRET.
.equ handlers,0xfd40
irq_enter:
push r1
push r2
push r3
push r4
push r5
ldi r1,1
shl r1,r0
call irq_address
ld r4,[r2]
ld r5,[r2],2
mov r2,r4
or r2,r5
jz default_irq
callr [r4]
irq_return:
pop r5
pop r4
pop r3
pop r2
pop r1
pop r0
iret
default_irq:
; Only the monitor can arm the error cue. Never use a guest's R12:R13
; as a device base to dispatch an unregistered application timer.
ldi r2,8
cmp r0,r2
jnz mask_irq
ldi r2,0xfd04
ldi r3,19
ld r2,[r2]
test r2,r2
jz mask_irq
pop r5
pop r4
pop r3
pop r2
pop r1
pop r0
jmp cue_irq
mask_irq:
coreid r2
ldi r3,3
shl r2,r3
ldi r3,242
ld r4,[r2],MASK0-MODEL
st r1,[r2],ACK0-MODEL
not r1
and r4,r1
st r4,[r2],MASK0-MODEL
jmp irq_return

irq_address:
coreid r2
ldi r3,4
shl r2,r3
add r2,r0
add r2,r2
add r2,r2
ldi r3,handlers
add r2,r3
ldi r3,19
ret

; INT 2: R0 vector, R2:R3 PRAM address (zero uninstalls).
install_irq:
push r1
push r2
push r3
push r4
push r5
ldi r1,16
cmp r0,r1
jc bad_irq
ldi r1,14
cmp r0,r1
jz bad_irq
ldi r1,4
cmp r3,r1
jc bad_irq
ldi r1,1
test r2,r1
jnz bad_irq
mov r4,r2
mov r5,r3
call irq_address
st r4,[r2]
st r5,[r2],2
ldi r0,0
jmp installed
bad_irq:
ldi r0,1
installed:
pop r5
pop r4
pop r3
pop r2
pop r1
iret
unknown_service:
ldi r0,65535
iret

clear_handlers:
push r2
push r3
push r4
ldi r2,handlers
ldi r3,19
ldi r4,64
clear_vector:
st r0,[r2]
inc r2
inc r2
dec r4
jnz clear_vector
pop r4
pop r3
pop r2
ret
