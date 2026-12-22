; Elapsed time comes from the free-running Clover sample count. Each interval
; fits below 65536 samples. Console drawing is outside the measured intervals.
.global benchmark_start
.extern responder, print_number
.section PRAM
benchmark_start:
ldi r12,0
ldi r13,MODEL>>16
ldi r10,heading
ldi r11,0
int 0
; Time a dependent sequence of unsigned multiplies.
ldi r0,1
ldi r1,5
ldi r2,16384
ld r3,[r12],SAMPLES-MODEL
multiply_loop:
mul r0,r1
dec r2
jnz multiply_loop
ld r4,[r12],SAMPLES-MODEL
sub r4,r3
ldi r1,1
cmp r0,r1
jnz failed
push r4
ldi r10,cpu_task
call report_result

; Start Core 1 and synchronize before measuring the round trips.
ldi r0,responder&65535
st r0,[r12],BOOT_PC-MODEL
ldi r0,responder>>16
st r0,[r12],PC_H-MODEL
ldi r0,0
st r0,[r12],BOOT_SP-MODEL
ldi r0,19
st r0,[r12],SP_H-MODEL
ldi r0,1
st r0,[r12],CORE_CTL-MODEL
recv r0
ldi r1,1
cmp r0,r1
jnz failed
ldi r2,4096
ld r3,[r12],SAMPLES-MODEL
round_trip:
send r2
recv r0
not r0
cmp r0,r2
jnz failed
dec r2
jnz round_trip
ld r4,[r12],SAMPLES-MODEL
sub r4,r3
push r4
ldi r10,pipe_task
call report_result

; Transfer 256 KiB from DRAM to offscreen VRAM with a single descriptor.
ldi r0,0
st r0,[r12],D3_SRC-MODEL
st r0,[r12],D3_DST-MODEL
st r0,[r12],D3_LEN-MODEL
ldi r0,16
st r0,[r12],D3_SRC_H-MODEL
ldi r0,36
st r0,[r12],D3_DST_H-MODEL
ldi r0,4
st r0,[r12],D3_LEN_H-MODEL
ldi r0,64
st r0,[r12],ACK0-MODEL
ldi r0,6
st r0,[r12],D3_STATUS-MODEL
ldi r0,5
ld r3,[r12],SAMPLES-MODEL
st r0,[r12],D3_CTRL-MODEL
wait 64
ld r4,[r12],SAMPLES-MODEL
sub r4,r3
ld r0,[r12],D3_STATUS-MODEL
ldi r1,2
cmp r0,r1
jnz failed
push r4
ldi r10,dma_task
call report_result

; The preceding DMA put the command list at VRAM offset 0x40000.
ldi r0,0
st r0,[r12],LIST-MODEL
ldi r0,4
st r0,[r12],LIST_H-MODEL
ldi r0,12
st r0,[r12],WORDS-MODEL
ldi r0,1
ld r3,[r12],SAMPLES-MODEL
st r0,[r12],SUBMIT-MODEL
drawing:
ld r1,[r12],GPU-MODEL
cmp r1,r0
jz drawing
ld r4,[r12],SAMPLES-MODEL
sub r4,r3
ldi r0,2
cmp r1,r0
jnz failed
push r4
ldi r10,prism_task
call report_result

; Read the first 128 sectors into unused VRAM, including nonsequential seek.
ldi r0,0
st r0,[r12],LBA-MODEL
st r0,[r12],TARGET-MODEL
ldi r0,46
st r0,[r12],TARGET_H-MODEL
ldi r0,128
st r0,[r12],SECTORS-MODEL
ldi r0,1
st r0,[r12],CHANNEL-MODEL
ld r3,[r12],SAMPLES-MODEL
st r0,[r12],DISK-MODEL
reading:
ld r1,[r12],DISK_STATUS-MODEL
cmp r0,r1
jz reading
ld r4,[r12],SAMPLES-MODEL
sub r4,r3
ldi r0,2
cmp r1,r0
jnz failed
push r4
ldi r10,disk_task
call report_result
; Wait until startup audio has released before timing the Clover sequencer.
wait_release:
ld r0,[r12],SAMPLES_H-MODEL
ldi r1,0
cmp r0,r1
jnz configure
ld r0,[r12],SAMPLES-MODEL
ldi r1,51000
cmp r0,r1
jnc wait_release
configure:
ldi r0,64
st r0,[r12],ACK0-MODEL
ldi r0,24
st r0,[r12],D3_SRC-MODEL
st r0,[r12],D3_LEN-MODEL
ldi r0,48
st r0,[r12],D3_DST_H-MODEL
ldi r0,0
st r0,[r12],D3_LEN_H-MODEL
st r0,[r12],SEQ-MODEL
st r0,[r12],SEQ_H-MODEL
ldi r0,5
st r0,[r12],D3_CTRL-MODEL
wait 64
ld r0,[r12],D3_ERR-MODEL
ldi r1,0
cmp r0,r1
jnz failed
ldi r0,8192
st r0,[r12],ACK0-MODEL
ldi r0,1
ld r3,[r12],SAMPLES-MODEL
st r0,[r12],PLAY-MODEL
wait 8192
ld r4,[r12],SAMPLES-MODEL
sub r4,r3
ld r0,[r12],SOUND_ERR-MODEL
ld r1,[r12],PLAY-MODEL
or r0,r1
jnz failed
push r4
ldi r10,clover_task
call report_result
pop r2
pop r6
pop r1
pop r5
pop r4
pop r3
ldi r7,0x600d
int 1

report_result:
push r4
ldi r11,0
int 0
pop r0
call print_number
ldi r10,lf
ldi r11,0
int 0
ret
failed:
ldi r10,failure
ldi r11,0
int 0
ldi r7,0xdead
int 1
heading: .string "FURYBENCHMARK   /   22050 TICKS PER SECOND\n\n\0"
cpu_task: .string "16384 MUL LOOP              \0"
pipe_task: .string "4096 PIPE ROUND TRIPS       \0"
dma_task: .string "256 KIB DRAM TO VRAM        \0"
prism_task: .string "320 X 200 PRISM FILL        \0"
clover_task: .string "100 MS CLOVER SEQUENCE      \0"
disk_task: .string "64 KIB DISK WITH SEEK       \0"
lf: .byte 10,0
failure: .string "BENCHMARK FAILED.\n\0"

.section DRAM
; Prism command list and three 8-byte Clover events.
.word 1,10,0,5,320,200,320,7,0,0,0,2
.word 0,0,1,7040
.word 2205,0,2,0
.word 0,0,0,0
