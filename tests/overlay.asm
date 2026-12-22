; A full VRAM replacement takes two seconds. Both CPUs can sleep throughout.
.section ROM
ldi r12,0
ldi r13,242
ldi r0,256
st r0,[r12],LBA-MODEL
ldi r0,2048
st r0,[r12],SECTORS-MODEL
ldi r0,32
st r0,[r12],TARGET_H-MODEL
ldi r0,512
st r0,[r12],ACK0-MODEL
ldi r0,0x1001
st r0,[r12],DISK-MODEL
wait 512
halt
.org 0xf02000
.include "../firmware/assets.inc"
