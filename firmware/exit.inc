; FuryOS reserves 13FD00..13FDFF for launch state and IRQ vectors.
.equ session,0xfd00
; Core 0 alone returns to the monitor. Workers may stop themselves.
os_exit:
coreid r0
test r0,r0
jz exit_primary
halt
exit_primary:
di
ldi r12,0
ldi r13,242
ldi r0,3
st r0,[r12],CORE_CTL-MODEL
; A disk command owns its DMA channel until the final sector commits.
; Disable layers first so a saturated VRAM bus can drain.
ldi r0,0
st r0,[r12],MASK0-MODEL
st r0,[r12],SPRITE_COUNT-MODEL
st r0,[r12],TILE_COUNT-MODEL
st r0,[r12],RASTER_SLOTS-MODEL
st r0,[r12],FLIP-MODEL
st r0,[r12],TOKEN-MODEL
st r0,[r12],TIMER_CTL0-MODEL
st r0,[r12],TIMER_CTL1-MODEL
st r0,[r12],TIMER_STATUS0-MODEL
st r0,[r12],TIMER_STATUS1-MODEL
st r0,[r12],PLAY-MODEL
st r0,[r12],MASTER-MODEL
st r0,[r12],V0_RELEASE-MODEL
st r0,[r12],V1_RELEASE-MODEL
st r0,[r12],V2_RELEASE-MODEL
st r0,[r12],V3_RELEASE-MODEL
ldi r0,2
st r0,[r12],V0_GATE-MODEL
st r0,[r12],V1_GATE-MODEL
st r0,[r12],V2_GATE-MODEL
st r0,[r12],V3_GATE-MODEL
exit_disk:
ld r0,[r12],DISK_STATUS-MODEL
dec r0
jz exit_disk
ldi r0,2
st r0,[r12],D0_CTRL-MODEL
st r0,[r12],D1_CTRL-MODEL
st r0,[r12],D2_CTRL-MODEL
st r0,[r12],D3_CTRL-MODEL
exit_gpu:
ld r0,[r12],GPU-MODEL
dec r0
jz exit_gpu
; Discard the interrupt frame, including any nested guest calls.
ldi r14,0
ldi r15,20
push r1
push r2
push r3
push r4
push r5
push r6
push r7
ldi r2,L0_ID&65535
ldi r3,L0_ID>>16
ldi r4,4
exit_port:
ld r0,[r2]
ldi r1,2
cmp r0,r1
jnz exit_next
ldi r0,0
st r0,[r2],L0_CTRL-L0_ID
exit_next:
ldi r0,1
st r0,[r2],L0_CMD-L0_ID
ldi r0,3
st r0,[r2],L0_DMA-L0_ID
ldi r0,15
st r0,[r2],L0_MASK-L0_ID
ldi r0,256
add r2,r0
dec r4
jnz exit_port
ldi r0,0
call clear_handlers
ldi r2,session
ldi r3,19
st r0,[r2],196
st r0,[r2],48
ldi r2,cue_state
ldi r3,19
st r0,[r2]
st r0,[r12],VIDEO_ERR-MODEL
st r0,[r12],SOUND_ERR-MODEL
st r0,[r12],BOOT_PC-MODEL
st r0,[r12],PC_H-MODEL
st r0,[r12],BOOT_SP-MODEL
st r0,[r12],SP_H-MODEL
st r0,[r12],SECTORS_H-MODEL
st r0,[r12],CHANNEL-MODEL
st r0,[r12],D0_LEN_H-MODEL
st r0,[r12],HOT-MODEL
st r0,[r12],PAL-MODEL
st r0,[r12],CUR_INDEX-MODEL
st r0,[r12],ICON_INDEX-MODEL
st r0,[r12],CUR_PAL-MODEL
st r0,[r12],ICON_PAL-MODEL
ldi r2,overlay_colors&65535
ldi r3,240
ldi r4,16
restore_overlay:
lpm r0,[r2]
st r0,[r12],ICON_COLOR-MODEL
ldi r0,0
ldi r1,15
cmp r4,r1
jnz restore_color
ldi r0,65535
restore_color:
st r0,[r12],CUR_COLOR-MODEL
inc r2
inc r2
dec r4
jnz restore_overlay
ldi r0,620
st r0,[r12],ICON_X-MODEL
ldi r0,380
st r0,[r12],ICON_Y-MODEL
call display_assets
; Keep ordinary console output. Validate cursor, mode, page and pitch
; before using a guest-supplied text location as a DMA destination.
ld r0,[r12],MODE-MODEL
ldi r1,4
cmp r0,r1
jnz fresh_console
ld r0,[r12],FRONT-MODEL
ld r1,[r12],FRONT_H-MODEL
or r0,r1
ld r1,[r12],STRIDE-MODEL
or r0,r1
jnz fresh_console
mov r0,r9
ldi r1,32
sub r0,r1
jnc fresh_console
ldi r1,4
cmp r0,r1
jc fresh_console
ldi r1,3
cmp r0,r1
jnz cursor_ok
ldi r1,(384*640+608)&65535
cmp r8,r1
jc fresh_console
cursor_ok:
ldi r1,32
cmp r9,r1
jnz cursor_line
cmp r8,r1
jnc fresh_console
cursor_line:
call newline
jmp warm_prompt
fresh_console:
ldi r0,0
st r0,[r12],STRIDE-MODEL
st r0,[r12],FRONT-MODEL
st r0,[r12],FRONT_H-MODEL
st r0,[r12],D0_DST-MODEL
ldi r0,4
st r0,[r12],MODE-MODEL
ldi r0,32
st r0,[r12],D0_DST_H-MODEL
ldi r0,blank&65535
st r0,[r12],D0_SRC-MODEL
ldi r0,256000&65535
st r0,[r12],D0_LEN-MODEL
ldi r0,3
st r0,[r12],D0_LEN_H-MODEL
ldi r0,13
call transfer
ldi r0,0
st r0,[r12],D0_LEN_H-MODEL
ldi r8,32
ldi r9,32
warm_prompt:
ldi r10,prompt&65535
call print
ldi r0,6
st r0,[r12],D0_STATUS-MODEL
st r0,[r12],D1_STATUS-MODEL
st r0,[r12],D2_STATUS-MODEL
st r0,[r12],D3_STATUS-MODEL
ldi r0,65535
st r0,[r12],ACK0-MODEL
st r0,[r12],ACK1-MODEL
pop r7
pop r6
pop r5
pop r4
pop r3
pop r2
pop r1
ldi r11,0
jmp loop

rerun:
ldi r2,session
ldi r3,19
ld r0,[r2]
ldi r1,0x4616
cmp r0,r1
jnz no_program
ld r0,[r2],2
ld r1,[r12],MEDIA_GEN-MODEL
cmp r0,r1
jnz no_program
ld r0,[r2],58
test r0,r0
jz diskload
ld r0,[r2],44
st r0,[r2],24
ldi r10,session+8
ldi r11,19
jmp fs_run
no_program:
ldi r10,nothing_loaded&65535
jmp report
overlay_colors:
.word 0x0803,0xffff,0x243d,0x47ff,0xfe40,0xf940,0x57ec,0x4310
.word 0x0000,0xbdf7,0x801f,0xf81f,0xfd20,0xffe0,0x07e0,0x07ff
nothing_loaded: .string "NO PROGRAM LOADED FROM THIS DISK.\n\0"
cmdagain: .string "RUN\0"
