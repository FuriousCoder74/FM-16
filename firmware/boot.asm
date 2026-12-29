.section ROM
jmp boot
.include "startup.inc"
.org 0xf00100
.include "vectors.inc"
.org 0xf00500
fatal: halt
boot:
ldi r12,0
ldi r13,242
call handoff_reset
; Remember a Shift override even if released before the count ends.
ldi r0,481
st r0,[r12],KEY_INDEX-MODEL
ld r0,[r12],KEY_DOWN-MODEL
push r0
ldi r0,4
st r0,[r12],MODE-MODEL
call display_assets
jmp draw_bar
display_assets:
ldi r2,colors&65535
ldi r3,240
ldi r4,65
palette_loop:
lpm r0,[r2]
st r0,[r12],COLOR-MODEL
inc r2
inc r2
dec r4
jnz palette_loop
ldi r2,arrow&65535
ldi r4,64
arrow_loop:
lpm r0,[r2]
st r0,[r12],CUR_DATA-MODEL
inc r2
inc r2
dec r4
jnz arrow_loop
; Seed the guest-writable F slot from the last 512 bytes of icon ROM.
ldi r2,(indicators+14*512)&65535
ldi r4,256
icon_loop:
lpm r0,[r2]
st r0,[r12],ICON_DATA-MODEL
inc r2
inc r2
dec r4
jnz icon_loop
ldi r0,1
st r0,[r12],CURSOR-MODEL
ldi r0,240
st r0,[r12],D0_SRC_H-MODEL
ret
draw_bar:
call expand_spectrum
ldi r2,0
ldi r4,32
ldi r6,0
ldi r7,32
ldi r5,640
bar:
call copy
add r2,r5
ldi r0,2560
cmp r0,r2
jnz more
ldi r2,0
more:
add r6,r5
dec r4
jnz bar
ldi r0,240
st r0,[r12],D0_SRC_H-MODEL
; Palette auto-increment continues after the 65 system colors.
ldi r2,logo_colors&65535
ldi r4,7
logo_palette:
lpm r0,[r2]
st r0,[r12],COLOR-MODEL
inc r2
inc r2
dec r4
jnz logo_palette
ldi r2,machine_title&65535
ldi r6,36*640+32
ldi r4,20
ldi r0,19
st r0,[r12],D0_SRC_H-MODEL
title_row:
ldi r10,probe_buffer
ldi r11,19
ldi r5,7
title_word:
lpm r0,[r2]
inc r2
inc r2
ldi r8,4
call expand_title
dec r5
jnz title_word
push r2
ldi r2,probe_buffer
ldi r5,112
call copy
pop r2
ldi r0,640
add r6,r0
dec r4
jnz title_row
ldi r0,240
st r0,[r12],D0_SRC_H-MODEL
ldi r2,logo_stripe&65535
ldi r5,112
ldi r6,57*640+32
ldi r4,3
title_stripe:
call copy
ldi r0,640
add r6,r0
dec r4
jnz title_stripe
ldi r8,48*640+32+112
ldi r9,32
ldi r10,heading&65535
call print
ldi r10,checking&65535
call print
call ram_check
ldi r2,0
ldi r3,241
ldi r4,4
ldi r5,256
ldi r6,48
enumerate:
ld r0,[r2]
inc r0
jz empty
inc r6
empty:
add r2,r5
dec r4
jnz enumerate
push r6
ldi r10,devices&65535
call print
pop r0
call glyph
call newline
call newline
pop r2
jmp startup
absent:
ldi r10,nodisk&65535
call print
ready:
call handoff_clear
call print
ldi r11,0
loop:
ld r0,[r12],KEY-MODEL
ldi r10,0
cmp r0,r10
jz idle
jl loop
ldi r1,13
cmp r0,r1
jz command
ldi r1,8
cmp r0,r1
jz erase
ldi r1,32
cmp r0,r1
jl loop
jmp input_char
erase:
ldi r0,0
cmp r11,r0
jz loop
jmp input_erase
erase_cell:
dec r11
ldi r0,8
sub r8,r0
jc go_back
dec r9
go_back: ldi r0,32
call glyph
ldi r0,8
sub r8,r0
jc loop
dec r9
jmp loop
idle:
ldi r0,1024
st r0,[r12],ACK0-MODEL
ld r0,[r12],KEYS-MODEL
cmp r0,r10
jnz loop
wait 1024
jmp loop
command:
mov r2,r11
ldi r3,16
ldi r0,0
stb r0,[r2]
call newline
ldi r10,cmdload&65535
call matches
jz diskload
ldi r10,cmdagain&65535
call matches
jz rerun
ldi r10,cmddir&65535
call matches
jz directory
ldi r10,dir_prefix&65535
call prefix
jz dir_path
ldi r10,cmdinfo&65535
call matches
jz info
ldi r10,cmdhelp&65535
call matches
jz help
ldi r10,cmdmem&65535
call matches
jz memory
jmp fs_commands
info:
ld r0,[r12],MEDIA-MODEL
ldi r1,0
cmp r0,r1
jz disk_error
ldi r1,1
cmp r0,r1
ldi r10,readonly&65535
jz report
ldi r10,writable&65535
jmp report
directory:
ldi r10,3
ldi r11,16
dir_path:
call fs_open
ldb r0,[r10]
test r0,r0
jz dir_page
call fs_require
ld r0,[r4],12
ldi r1,1
test r0,r1
jz fs_missing
ld r0,[r4],14
st r0,[r6],cwd
call check_directory
dir_page:
ldi r10,directory_buf
ldi r11,18
entry:
ld r0,[r10],12
ldi r1,4
test r0,r1
jnz next_entry
ldb r0,[r10]
ldi r1,0
cmp r0,r1
jz next_entry
ldi r2,12
name_loop:
ldb r0,[r10]
ldi r1,0
cmp r0,r1
jz end_name
ldi r1,32
cmp r0,r1
jl disk_error
ldi r1,95
cmp r0,r1
jg disk_error
push r2
call glyph
pop r2
inc r10
dec r2
jnz name_loop
end_name:
call newline
next_entry:
ldi r1,0xffe0
and r10,r1
ldi r1,32
add r10,r1
ldi r6,session
ldi r7,19
ld r1,[r6],dir_end
cmp r10,r1
jnz entry
ldi r6,session
ldi r7,19
call another_page
jnz dir_page
jmp ready
help: ldi r10,helptext&65535
call print
jmp fs_help
memory: ldi r10,ramtext&65535
call print
ldi r10,version_text&65535
report: call print
jmp ready
matches:
ldi r2,0
ldi r3,16
ldi r11,240
compare:
ldb r0,[r2]
lpmb r1,[r10]
cmp r0,r1
jnz return
inc r10
inc r2
ldi r1,0
cmp r0,r1
jnz compare
return: ret

; Print a zero-terminated ROM string. R8:R9 tracks the next VRAM cell.
console:
ldi r0,240
st r0,[r12],D0_SRC_H-MODEL
call char
iret
print:
ldi r11,240
char:
lpmb r0,[r10]
ldi r1,0
cmp r0,r1
jz return
inc r10
ldi r1,10
cmp r0,r1
jnz regular
call newline
jmp char
regular:
call glyph
jmp char
newline:
; Next row at a 12-pixel baseline, 32-pixel margin.
ldi r0,32
sub r8,r0
jc norm
dec r9
norm:
mov r0,r9
ldi r1,32
sub r0,r1
ldi r1,256
mul r0,r1
mov r2,r8
ldi r1,8
shr r2,r1
add r0,r2
ldi r1,30
div r0,r1
inc r0
ldi r1,33
cmp r0,r1
jl row
jmp scroll
row: ldi r1,30
mul r0,r1
mov r9,r0
ldi r1,8
shr r9,r1
shl r0,r1
ldi r1,32
add r9,r1
add r0,r1
mov r8,r0
; Clear a full text row, starting at the left edge.
ldi r1,32
sub r0,r1
st r0,[r12],D0_DST-MODEL
st r9,[r12],D0_DST_H-MODEL
jmp clear_row

; The destination trails the source by one line of text. Forward word
; transfers preserve the overlapping source, including the spectrum bar.
.equ row_bytes,640*12
.equ retained,640*400-row_bytes
scroll:
ldi r0,row_bytes
st r0,[r12],D0_SRC-MODEL
ldi r0,32
st r0,[r12],D0_SRC_H-MODEL
st r0,[r12],D0_DST_H-MODEL
ldi r0,0
st r0,[r12],D0_DST-MODEL
ldi r0,retained&65535
st r0,[r12],D0_LEN-MODEL
ldi r0,retained>>16
st r0,[r12],D0_LEN_H-MODEL
ldi r0,5
call transfer

; Restore ROM glyph reads and the short transfer length. Clear the
; newly exposed scanlines, keeping the next prompt at x=32, y=384.
ldi r0,240
st r0,[r12],D0_SRC_H-MODEL
ldi r0,0
st r0,[r12],D0_LEN_H-MODEL
ldi r0,retained&65535
st r0,[r12],D0_DST-MODEL
ldi r9,32+(retained>>16)
st r9,[r12],D0_DST_H-MODEL
ldi r8,(384*640+32)&65535
clear_row:
ldi r1,blank&65535
st r1,[r12],D0_SRC-MODEL
ldi r1,row_bytes
st r1,[r12],D0_LEN-MODEL
ldi r0,13
transfer:
ldi r1,8
st r1,[r12],ACK0-MODEL
st r0,[r12],D0_CTRL-MODEL
wait 8
ret
blank: .word 0

glyph:
ldi r1,32
sub r0,r1
push r3
ldi r1,3
shl r0,r1
ldi r2,font&65535
add r2,r0
ldi r3,240
mov r6,r8
mov r7,r9
ldi r4,8
ldi r5,8
st r5,[r12],D0_LEN-MODEL
ldi r1,(font+512)&65535
stroke:
lpmb r0,[r2]
inc r2
add r0,r1
st r0,[r12],D0_SRC-MODEL
st r6,[r12],D0_DST-MODEL
st r7,[r12],D0_DST_H-MODEL
st r5,[r12],ACK0-MODEL
ldi r0,5
st r0,[r12],D0_CTRL-MODEL
wait 8
ldi r0,640
add r6,r0
jnc stroke_end
inc r7
stroke_end: dec r4
jnz stroke
pop r3
add r8,r5
jc carry
ret
carry: inc r9
ret
copy:
st r2,[r12],D0_SRC-MODEL
st r6,[r12],D0_DST-MODEL
st r7,[r12],D0_DST_H-MODEL
st r5,[r12],D0_LEN-MODEL
ldi r0,8
st r0,[r12],ACK0-MODEL
ldi r0,5
st r0,[r12],D0_CTRL-MODEL
wait 8
ret
.include "ramcheck.inc"
.include "chime.inc"
.include "buzz.inc"
.include "loader.inc"
heading:
.string "    /    FURIO SYSTEMS    /    1992"
.byte 10,10
.string "GEMINI-16    2 X 12 MHZ"
.byte 10
.string "PRISM        GRAPHICS PROCESSOR"
.byte 10
.string "CLOVER       DIGITAL SOUND PROCESSOR"
.byte 10,10
ramtext:
.string "PROGRAM  256 KIB     DATA   256 KIB"
.byte 10
.string "VIDEO   1024 KIB     AUDIO  128 KIB"
.byte 10,0
checking: .string "RAM CHECK 0000 KIB     ESC TO SKIP"
.byte 0
check_error: .string " KIB     FAILED"
.byte 0
check_ok: .string " KIB     OK         "
version_text:
.byte 10
.string "FURYOS  2.1"
.byte 10,10,0
devices: .string "FURYLINK     INSTALLED DEVICES  "
.byte 0
prompt: .string "READY."
.byte 10
.string "> "
.byte 0
nodisk: .string "NO INTERNAL DISK."
.byte 10,0
unknown: .string "?  TYPE HELP"
.byte 10,0
cmdload: .string "DISKLOAD"
.byte 0
cmdhelp: .string "HELP"
.byte 0
cmdmem: .string "MEM"
.byte 0
cmddir: .string "DIR"
.byte 0
cmdinfo: .string "DISKINFO"
.byte 0
readonly: .string "FURYDISK 32 MIB   READ-ONLY"
.byte 10,0
writable: .string "FURYDISK 32 MIB   READ/WRITE"
.byte 10,0
helptext: .string "HELP FILES   MEM   DIR   DISKINFO   VOLUMES   DEVICES\nDISKLOAD   RUN FILE   RUN   LABEL   EJECT   FREE   ASSIGN"
.byte 10,0
invalid: .string "DISK ERROR OR UNSUPPORTED BOOT IMAGE."
.byte 10,0
.byte 0
.org 0xf01960
.include "drive.inc"
.org 0xf02000
.include "storage.inc"
.include "autoboot.inc"
.org 0xf02c80
.include "management.inc"
.include "handoff.inc"
.org 0xf03800
.include "assets.inc"
.org 0xf05e00
.include "irq.inc"
.include "exit.inc"
.org 0xf06300
.include "files.inc"
.org 0xf06f00
.include "services.inc"
.include "volumes.inc"
.org 0xf08000
