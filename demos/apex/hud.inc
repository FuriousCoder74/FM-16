; HUD and messages. Text is drawn by Prism: each glyph is a keyed COPY of an
; 8x8 cell from the font atlas. Colors: 0 white, 1 yellow, 2 red, 3 cyan.
.section PRAM

list_begin:
 ldi r0,LISTBUF
 st r0,[r10],LISTP-DRAM
 ret

; FILL: r0:r1 = VRAM offset, r2 = width (also pitch), r3 = height, r6 = byte.
list_fill:
 ld r4,[r10],LISTP-DRAM
 ldi r5,STGH
 st r0,[r4],4
 st r1,[r4],6
 st r2,[r4],8
 st r3,[r4],10
 st r2,[r4],12
 st r6,[r4],14
 ldi r0,1
 st r0,[r4],0
 ldi r0,10
 st r0,[r4],2
 ldi r0,0
 st r0,[r4],16
 st r0,[r4],18
 ldi r0,20
 add r4,r0
 st r4,[r10],LISTP-DRAM
 ret

; Close the list, copy it to VRAM and start Prism on it.
list_submit:
 ld r4,[r10],LISTP-DRAM
 ldi r5,STGH
 ldi r0,0
 st r0,[r4],0
 ldi r0,2
 st r0,[r4],2
 ldi r0,4
 add r4,r0
 st r4,[r10],LISTP-DRAM
lsub_busy:
 ld r0,[r12],GPU-MODEL
 ldi r1,1
 cmp r0,r1
 jz lsub_busy
 ldi r0,LISTBUF
 ldi r1,STGH
 ldi r2,LISTV
 ldi r3,0x20
 ld r4,[r10],LISTP-DRAM
 ldi r5,LISTBUF
 sub r4,r5
 push r4
 call dma2
 pop r4
 ldi r0,LISTV
 st r0,[r12],LIST-MODEL
 ldi r0,0
 st r0,[r12],LIST_H-MODEL
 ldi r0,1
 shr r4,r0
 st r4,[r12],WORDS-MODEL
 ldi r0,1
 st r0,[r12],SUBMIT-MODEL
 ret

list_submit_wait:
 call list_submit
lsw_busy:
 ld r0,[r12],GPU-MODEL
 ldi r1,1
 cmp r0,r1
 jz lsw_busy
 ret

; Keyed copy of one glyph. r0 = character, r1:r2 = destination offset,
; r3 = destination pitch, r4 = color.
glyph:
 ldi r5,32
 sub r0,r5
 jz gl_done
 jl gl_done
 ldi r5,64
 cmp r0,r5
 jc gl_done
 ldi r5,3
 shl r0,r5
 ldi r5,12
 shl r4,r5
 add r0,r4
 ldi r6,FONT>>16
 ldi r5,FONT&65535
 add r0,r5
 jnc gl_nc
 inc r6
gl_nc:
 ld r4,[r10],LISTP-DRAM
 ldi r5,STGH
 st r1,[r4],4
 st r2,[r4],6
 st r3,[r4],12
 st r0,[r4],14
 st r6,[r4],16
 ldi r1,7
 st r1,[r4],0
 ldi r1,10
 st r1,[r4],2
 ldi r1,8
 st r1,[r4],8
 st r1,[r4],10
 ldi r1,512
 st r1,[r4],18
 ldi r1,20
 add r4,r1
 st r4,[r10],LISTP-DRAM
gl_done:
 ret

; r0 = x, r1 = y, r2 = string, r3 = color. TSRC selects PRAM (0) or DRAM (1).
text:
 push r7
 push r8
 push r9
 st r3,[r10],TCOL-DRAM
 ldi r4,320
 mul r1,r4
 add r1,r0
 mov r7,r1
 mov r8,r2
 ldi r9,0
 ld r0,[r10],TSRC-DRAM
 test r0,r0
 jz tx_loop
 ldi r9,16
tx_loop:
 test r9,r9
 jnz tx_dram
 lpmb r0,[r8]
 jmp tx_got
tx_dram:
 ldb r0,[r8]
tx_got:
 test r0,r0
 jz tx_done
 mov r1,r7
 ldi r2,1
 ldi r3,320
 ld r4,[r10],TCOL-DRAM
 call glyph
 ldi r0,8
 add r7,r0
 inc r8
 jmp tx_loop
tx_done:
 ldi r0,0
 st r0,[r10],TSRC-DRAM
 pop r9
 pop r8
 pop r7
 ret

; Print a PRAM string: r0 = x, r1 = y, r2 = string, r3 = color.
ptext:
 push r0
 ldi r0,0
 st r0,[r10],TSRC-DRAM
 pop r0
 jmp text

; Print r2 as r4 decimal digits with leading zeros at r0, r1 in color r3.
number:
 push r0
 push r1
 push r3
 mov r0,r2
 mov r1,r4
 call digits
 pop r3
 pop r1
 pop r0
 ldi r2,NUMBUF&65535
 push r0
 ldi r0,1
 st r0,[r10],TSRC-DRAM
 pop r0
 jmp text

; NUMBUF = r1 digits of r0 and a terminator.
digits:
 ldi r2,NUMBUF&65535
 add r2,r1
 ldi r3,16
 ldi r4,0
 stb r4,[r2]
dg_loop:
 dec r2
 mov r4,r0
 ldi r5,10
 mod r4,r5
 div r0,r5
 ldi r5,48
 add r4,r5
 stb r4,[r2]
 dec r1
 jnz dg_loop
 ret

; Messages: r0 = PRAM string, r1 = frames to show (0 = until replaced),
; r2 = character to append or 0.
set_msg:
 push r8
 push r9
 mov r4,r0
 ldi r5,0
 ldi r8,MSGTXT&65535
 ldi r9,16
sm_copy:
 lpmb r0,[r4]
 test r0,r0
 jz sm_end
 stb r0,[r8]
 inc r4
 inc r8
 jmp sm_copy
sm_end:
 test r2,r2
 jz sm_term
 stb r2,[r8]
 inc r8
sm_term:
 ldi r0,0
 stb r0,[r8]
 st r1,[r10],MSG_T-DRAM
 ldi r0,1
 st r0,[r10],MSG-DRAM
 st r0,[r10],MSGDIRTY-DRAM
 ldi r0,0
 st r0,[r10],MSGBLINK-DRAM
 pop r9
 pop r8
 ret

; Render MSGTXT, centered, into the four 64x8 blocks the message sprites show.
draw_msg:
 push r7
 push r8
 push r9
 ldi r0,MSGBUF
 ldi r1,0
 ldi r2,64
 ldi r3,32
 ldi r6,0
 call list_fill
 ldi r8,MSGTXT&65535
 ldi r9,16
 ldi r7,0
dm_len:
 ldb r0,[r8]
 test r0,r0
 jz dm_start
 inc r8
 inc r7
 jmp dm_len
dm_start:
 ldi r0,16
 sub r0,r7
 ldi r1,1
 shr r0,r1
 mov r7,r0
 ldi r8,MSGTXT&65535
dm_loop:
 ldb r0,[r8]
 test r0,r0
 jz dm_done
 ldi r1,15
 cmp r7,r1
 jg dm_done
 ; block (pos/4) * 512 + (pos%4) * 8
 mov r1,r7
 ldi r2,2
 shr r1,r2
 ldi r2,9
 shl r1,r2
 mov r2,r7
 ldi r3,3
 and r2,r3
 ldi r3,3
 shl r2,r3
 add r1,r2
 ldi r2,MSGBUF
 add r1,r2
 ldi r2,0
 ldi r3,64
 ldi r4,1
 call glyph
 inc r7
 inc r8
 jmp dm_loop
dm_done:
 pop r9
 pop r8
 pop r7
 ret

build_hud:
 call list_begin
 ld r0,[r10],MSGDIRTY-DRAM
 test r0,r0
 jz bh_clear
 ldi r0,0
 st r0,[r10],MSGDIRTY-DRAM
 call draw_msg
bh_clear:
 ldi r0,0
 ldi r1,1
 ldi r2,320
 ldi r3,40
 ldi r6,1
 call list_fill
 ld r0,[r10],STATE-DRAM
 test r0,r0
 jnz bh_game
 call hud_title
 jmp bh_submit
bh_game:
 call hud_game
bh_submit:
 ; draw the top rows after Prism has scanned past them
 ld r0,[r12],LINE-MODEL
 ldi r1,100
 cmp r0,r1
 jnc bh_submit
 jmp list_submit

hud_title:
 ; keyed copy of the 256x24 logo to (32, 5)
 ld r4,[r10],LISTP-DRAM
 ldi r5,STGH
 ldi r0,7
 st r0,[r4],0
 ldi r0,10
 st r0,[r4],2
 ldi r0,5*320+32
 st r0,[r4],4
 ldi r0,1
 st r0,[r4],6
 ldi r0,LOGO_W
 st r0,[r4],8
 st r0,[r4],18
 ldi r0,LOGO_H
 st r0,[r4],10
 ldi r0,320
 st r0,[r4],12
 ldi r0,LOGO&65535
 st r0,[r4],14
 ldi r0,LOGO>>16
 st r0,[r4],16
 ldi r0,20
 add r4,r0
 st r4,[r10],LISTP-DRAM
 ldi r0,88
 ldi r1,31
 ldi r2,s_topscore
 ldi r3,1
 call ptext
 ldi r0,176
 ldi r1,31
 ld r2,[r10],TOP-DRAM
 ldi r3,0
 ldi r4,5
 call number
 ldi r0,216
 ldi r1,31
 ldi r2,s_zero
 ldi r3,0
 jmp ptext

hud_game:
 ; TOP 000000   TIME 00   SCORE 000000
 ldi r0,8
 ldi r1,3
 ldi r2,s_top
 ldi r3,1
 call ptext
 ldi r0,40
 ldi r1,3
 ld r2,[r10],TOP-DRAM
 ldi r3,0
 ldi r4,5
 call number
 ldi r0,80
 ldi r1,3
 ldi r2,s_zero
 ldi r3,0
 call ptext
 ldi r0,120
 ldi r1,3
 ldi r2,s_time
 ldi r3,1
 call ptext
 ld r2,[r10],TIME-DRAM
 ldi r0,59
 add r2,r0
 ldi r0,60
 div r2,r0
 ldi r3,0
 ldi r0,11
 cmp r2,r0
 jc hg_tcol
 ldi r3,2
hg_tcol:
 ldi r0,160
 ldi r1,3
 ldi r4,2
 call number
 ldi r0,200
 ldi r1,3
 ldi r2,s_score
 ldi r3,1
 call ptext
 ldi r0,248
 ldi r1,3
 ld r2,[r10],SCORE-DRAM
 ldi r3,0
 ldi r4,5
 call number
 ldi r0,288
 ldi r1,3
 ldi r2,s_zero
 ldi r3,0
 call ptext
 ; LAP 1/3  0:00.0  POS 8  000KM  LO
 ld r0,[r10],GMODE-DRAM
 ldi r1,MD_RACE
 cmp r0,r1
 jz hg_race
 ldi r0,8
 ldi r1,13
 ldi r2,s_qual
 ldi r3,1
 call ptext
 jmp hg_laptime
hg_race:
 ldi r0,8
 ldi r1,13
 ldi r2,s_lap
 ldi r3,1
 call ptext
 ld r2,[r10],PLAP-DRAM
 inc r2
 ldi r0,RACE_LAPS
 cmp r2,r0
 jnc hg_lapn
 mov r2,r0
hg_lapn:
 ldi r0,40
 ldi r1,13
 ldi r3,0
 ldi r4,1
 call number
 ldi r0,48
 ldi r1,13
 ldi r2,s_of3
 ldi r3,0
 call ptext
 ldi r0,144
 ldi r1,13
 ldi r2,s_pos
 ldi r3,1
 call ptext
 ldi r0,176
 ldi r1,13
 ld r2,[r10],POS-DRAM
 ldi r3,3
 ldi r4,1
 call number
hg_laptime:
 call lap_string
 ldi r0,80
 ldi r1,13
 ldi r2,NUMBUF&65535
 ldi r3,0
 push r0
 ldi r0,1
 st r0,[r10],TSRC-DRAM
 pop r0
 call text
 ; speed in km/h
 ld r2,[r10],SPEED-DRAM
 ldi r0,10
 div r2,r0
 ldi r0,208
 ldi r1,13
 ldi r3,0
 ldi r4,3
 call number
 ldi r0,232
 ldi r1,13
 ldi r2,s_km
 ldi r3,1
 call ptext
 ld r0,[r10],GEAR-DRAM
 ldi r2,s_lo
 ldi r3,3
 test r0,r0
 jz hg_gear
 ldi r2,s_hi
 ldi r3,2
hg_gear:
 ldi r0,280
 ldi r1,13
 jmp ptext

; NUMBUF = lap time as M:SS.T
lap_string:
 ld r0,[r10],LAPT-DRAM
 ldi r1,60
 mov r2,r0
 mod r2,r1
 div r0,r1
 ldi r1,6
 div r2,r1
 ldi r3,16
 ldi r4,NUMBUF&65535
 ldi r5,16
 ldi r1,48
 add r2,r1
 stb r2,[r4],5
 ldi r1,46
 stb r1,[r4],4
 ldi r1,60
 mov r2,r0
 mod r2,r1
 div r0,r1
 ldi r1,10
 cmp r0,r1
 jnc ls_min
 ldi r0,9
 ldi r2,59
ls_min:
 ldi r1,10
 mov r3,r2
 div r3,r1
 mod r2,r1
 ldi r1,48
 add r3,r1
 add r2,r1
 add r0,r1
 stb r0,[r4],0
 ldi r1,58
 stb r1,[r4],1
 stb r3,[r4],2
 stb r2,[r4],3
 ldi r1,0
 stb r1,[r4],6
 ret

