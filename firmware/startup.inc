; One-use startup record, supplied before the first tick. Copy to private
; workspace 0x13FCD6..0x13FCE5 and erase all 16 bytes before any guest preload.
.equ startup_buf,0xfcd6
.equ boot_index,-28
.equ boot_reason,-26
startup:
ldi r0,481
st r0,[r12],KEY_INDEX-MODEL
ld r11,[r12],KEY_DOWN-MODEL
or r11,r2
ldi r2,0xff00
ldi r3,16
ldi r4,startup_buf
ldi r5,19
ldi r6,8
ldi r1,0
consume_record:
ld r0,[r2]
st r0,[r4]
st r1,[r2]
inc r2
inc r2
inc r4
inc r4
dec r6
jnz consume_record
st r1,[r4]
test r11,r11
jnz ready
ldi r2,startup_header&65535
ldi r3,240
ldi r4,startup_buf
ldi r6,3
call verify
jnz legacy_start
; Validate every byte before trying even the first device.
ld r0,[r4],8
ldb r1,[r4],7
or r0,r1
jnz legacy_start
ldb r0,[r4]
ldb r6,[r4],1
test r0,r0
jz check_order
dec r0
or r0,r6
jnz legacy_start
jmp check_unused
check_order:
test r6,r6
jz legacy_start
ldi r0,6
cmp r6,r0
jc legacy_start
ldi r7,0
check_id:
ldb r0,[r4],2
ldi r1,5
cmp r0,r1
jc legacy_start
ldi r1,1
shl r1,r0
test r7,r1
jnz legacy_start
or r7,r1
inc r4
dec r6
jnz check_id
check_unused:
ldi r0,startup_buf+11
cmp r4,r0
jz order_valid
ldb r0,[r4],2
test r0,r0
jnz legacy_start
inc r4
jmp check_unused
order_valid:
ldi r6,session
ldi r7,19
jmp next_boot
legacy_start:
ld r0,[r12],MEDIA-MODEL
test r0,r0
jz absent
jmp diskload
startup_header:
.string "FMBO"
.byte 1,16
