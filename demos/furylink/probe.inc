; R12 points at system MMIO. R6:R7 holds a FuryLink port.
; R0 = desired ID. Return Z on match, R6=1024 on failure.
find_port:
ldi r6,0
ldi r7,241
find_next:
ld r1,[r6]
cmp r1,r0
jnz find_skip
ld r1,[r6],4
test r1,r1
jz find_skip
ld r1,[r6],6
ldi r2,3
and r1,r2
cmp r1,r2
jz found_port
find_skip:
ldi r1,256
add r6,r1
ldi r1,1024
cmp r6,r1
jl find_next
test r6,r6
found_port:
ret
