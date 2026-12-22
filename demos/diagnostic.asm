.section PRAM
ldi r12,0
ldi r13,242
ldi r10,title
ldi r11,0
int 0
ldi r10,cpu_error
coreid r0
ldi r1,0
cmp r0,r1
jnz failed
ldi r0,65535
inc r0
jnc failed
jnz failed
ldi r4,8192
ldi r5,16
ldi r0,0x3cc3
st r0,[r4]
ld r1,[r4]
cmp r1,r0
jnz failed
; A failed CAS must report the actual value and preserve the word.
ldi r2,0x1234
ldi r3,0
cas r3,[r4],r2
jz failed
cmp r3,r1
jnz failed
cas r3,[r4],r2
jnz failed
xchg r3,[r4]
cmp r3,r2
jnz failed
ld r3,[r4]
cmp r3,r1
jnz failed
ldi r10,pipe_error
ldi r0,worker
st r0,[r12],BOOT_PC-MODEL
ldi r0,19
st r0,[r12],SP_H-MODEL
ldi r0,1
st r0,[r12],CORE_CTL-MODEL
send r1
ldi r3,4096
await_worker:
tryrecv r2
jc worker_done
dec r3
jnz await_worker
jmp failed
worker_done:
ldi r0,0xc33c
cmp r2,r0
jnz failed
ldi r10,processors
ldi r11,0
int 0
; Bound the disk, DMA and display waits with a half-second timer.
ldi r10,disk_failure
ldi r0,256
st r0,[r12],ACK0-MODEL
ldi r0,12000000&65535
st r0,[r12],TIMER1-MODEL
ldi r0,12000000>>16
st r0,[r12],PERIOD_H1-MODEL
ldi r0,1
st r0,[r12],TIMER_CTL1-MODEL
; Read the superblock into unused VRAM.
ldi r0,0
st r0,[r12],LBA-MODEL
st r0,[r12],TARGET-MODEL
ldi r0,1
st r0,[r12],SECTORS-MODEL
st r0,[r12],CHANNEL-MODEL
ldi r0,46
st r0,[r12],TARGET_H-MODEL
ldi r0,512
st r0,[r12],ACK0-MODEL
ldi r0,0x1001
st r0,[r12],DISK-MODEL
wait 512|256
ld r0,[r12],DISK_STATUS-MODEL
ldi r1,2
cmp r0,r1
jnz failed
; Return the first word via another channel.
ldi r10,dma_failure
ldi r0,64
st r0,[r12],ACK0-MODEL
ldi r0,6
st r0,[r12],D3_STATUS-MODEL
ldi r0,46
st r0,[r12],D3_SRC_H-MODEL
ldi r4,8192
ldi r5,16
st r4,[r12],D3_DST-MODEL
st r5,[r12],D3_DST_H-MODEL
st r1,[r12],D3_LEN-MODEL
ldi r0,5
st r0,[r12],D3_CTRL-MODEL
wait 64|256
ld r0,[r12],D3_STATUS-MODEL
cmp r0,r1
jnz failed
ld r0,[r4]
ldi r1,0x5546
cmp r0,r1
jnz failed
ldi r10,storage_ok
ldi r11,0
int 0
; Both clocks must advance while the CPU waits.
ldi r10,clock_error
ld r0,[r12],SAMPLES-MODEL
ldi r1,128
st r1,[r12],ACK0-MODEL
wait 128|256
st r1,[r12],ACK0-MODEL
wait 128|256
ld r1,[r12],SAMPLES-MODEL
sub r1,r0
ldi r0,367
cmp r1,r0
jl failed
ld r0,[r12],VIDEO_ERR-MODEL
ld r1,[r12],SOUND_ERR-MODEL
or r0,r1
jnz failed
ldi r0,0
st r0,[r12],TIMER_CTL1-MODEL
ld r1,[r12],TIMER_STATUS1-MODEL
cmp r0,r1
jnz failed
; Exercise timer event delivery without claiming ownership of ROM IRQ vectors.
ldi r10,timer_error
ldi r0,256
st r0,[r12],ACK0-MODEL
st r0,[r12],TIMER_STATUS1-MODEL
st r0,[r12],TIMER1-MODEL
ldi r1,0
st r1,[r12],PERIOD_H1-MODEL
ldi r2,1
st r2,[r12],TIMER_CTL1-MODEL
ldi r3,4096
timer_poll:
ld r4,[r12],PENDING0-MODEL
test r4,r0
jnz expired
dec r3
jnz timer_poll
jmp failed
expired:
wait 256
ld r4,[r12],TIMER_STATUS1-MODEL
cmp r4,r2
jnz failed
st r1,[r12],TIMER_CTL1-MODEL
st r1,[r12],TIMER1-MODEL
st r0,[r12],TIMER_STATUS1-MODEL
st r0,[r12],ACK0-MODEL
st r0,[r12],ACK1-MODEL
ld r4,[r12],PENDING0-MODEL
test r4,r0
jnz failed
ldi r10,clocks_ok
ldi r11,0
int 0
; Skip absent slots. Only probe an empty ID 1 loopback, never an unknown device.
ldi r10,link_error
ldi r4,L0_ID&65535
ldi r5,L0_ID>>16
ldi r6,0
ldi r7,1
probe:
ld r0,[r4]
ldi r1,65535
cmp r0,r1
jz next_slot
ldi r1,1
cmp r0,r1
jnz skip_slot
ld r0,[r4],L0_STATUS-L0_ID
ldi r2,0
cmp r0,r2
jnz skip_slot
ldi r3,0x5a00
or r3,r7
st r3,[r4],L0_OUT-L0_ID
ld r0,[r4],L0_STATUS-L0_ID
cmp r0,r1
jnz failed
ld r0,[r4],L0_IN-L0_ID
cmp r0,r3
jnz failed
ld r0,[r4],L0_STATUS-L0_ID
cmp r0,r2
jnz failed
or r6,r7
jmp next_slot
skip_slot:
ldi r0,256
or r6,r0
next_slot:
ldi r0,L1_ID-L0_ID
add r4,r0
add r7,r7
ldi r0,16
cmp r7,r0
jnz probe
ldi r0,256
test r6,r0
ldi r10,links_skipped
jnz show_links
ldi r0,0
cmp r6,r0
ldi r10,links_absent
jz show_links
ldi r10,links_ok
show_links:
push r6
ldi r11,0
int 0
ldi r10,success
ldi r11,0
int 0
pop r6
ldi r7,0x600d
int 1
failed:
; R10 points to the current test name until its successful result is printed.
ldi r11,0
int 0
ldi r7,0xdead
int 1
worker:
coreid r3
ldi r2,1
cmp r3,r2
jnz wrong_core
recv r0
not r0
send r0
halt
wrong_core: halt
title: .string "FM-16 HARDWARE CHECK"
.byte 10,10,0
processors: .string "GEMINI    DRAM   PIPES         OK"
.byte 10,0
storage_ok: .string "FURYDISK  DMA    VIDEO RAM     OK"
.byte 10,0
clocks_ok: .string "PRISM     CLOVER TIMER         OK"
.byte 10,0
links_absent: .string "FURYLINK                       ABSENT"
.byte 0
links_skipped: .string "FURYLINK                       SKIPPED"
.byte 0
links_ok: .string "FURYLINK  LOOPBACK             OK"
.byte 0
success:
.byte 10,10
.string "CHECKS PASSED."
.byte 10,0
cpu_error: .string "GEMINI OR DRAM FAILED.\n\0"
pipe_error: .string "CORE 1 OR PIPES FAILED.\n\0"
disk_failure: .string "FURYDISK READ FAILED.\n\0"
dma_failure: .string "DMA OR VRAM FAILED.\n\0"
clock_error: .string "VIDEO OR AUDIO CLOCK FAILED.\n\0"
timer_error: .string "TIMER FAILED.\n\0"
link_error: .string "FURYLINK LOOPBACK FAILED.\n\0"
