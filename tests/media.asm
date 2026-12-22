.section ROM
ldi r12,0
ldi r13,242
ldi r0,1
st r0,[r12],SECTORS-MODEL
ldi r0,65535
st r0,[r12],LBA-MODEL
ldi r4,0
ldi r5,16
ldi r2,0x1234
st r2,[r4]
st r5,[r12],TARGET_H-MODEL
ldi r0,2
call transfer
ldi r0,32
st r0,[r12],TARGET_H-MODEL
ldi r0,1
call transfer
ldi r0,48
st r0,[r12],TARGET_H-MODEL
ldi r0,1
call transfer
ldi r0,2
st r0,[r12],SECTORS-MODEL
ldi r0,1
call transfer
halt
transfer:
ldi r1,512
st r1,[r12],ACK0-MODEL
st r0,[r12],DISK-MODEL
wait 512
ld r2,[r12],DISK_STATUS-MODEL
ret
