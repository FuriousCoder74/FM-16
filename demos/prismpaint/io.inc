; R2 name, R4 exact length, R5 low-bank buffer. Z means success.
file_io:
ld r0,[r12],MEDIA_GEN-MODEL
ld r3,[r10],media_id
cmp r0,r3
jnz io_done
ldi r3,16
ldi r0,0
int 3
test r0,r0
jnz io_done
test r2,r2
jnz io_done
cmp r1,r4
jnz io_done
mov r2,r5
ld r0,[r10],io_op
int 3
push r0
ldi r0,4
int 3
pop r1
or r0,r1
io_done:
ret

