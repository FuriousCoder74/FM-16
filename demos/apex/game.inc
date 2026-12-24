; Apex Circuit game logic: states, player physics, rivals, laps and scores.
.section PRAM

update:
 ld r0,[r10],EDGES-DRAM
 ld r2,[r10],PAUSED-DRAM
 test r2,r2
 jz up_run
 ldi r3,ED_PAUSE|ED_START
 test r0,r3
 jnz up_resume
 ldi r3,ED_QUIT
 test r0,r3
 jnz quit_game
 ret
up_resume:
 ldi r0,0
 st r0,[r10],PAUSED-DRAM
 ldi r0,MASTER_VOL
 st r0,[r12],MASTER-MODEL
 ldi r0,0
 st r0,[r10],MSG-DRAM
 ret
up_run:
 ld r1,[r10],STATE-DRAM
 test r1,r1
 jnz up_game
 ldi r3,ED_QUIT
 test r0,r3
 jnz quit_game
 jmp up_dispatch
up_game:
 ldi r3,ED_PAUSE
 test r0,r3
 jz up_dispatch
 ldi r0,1
 st r0,[r10],PAUSED-DRAM
 ldi r0,0
 st r0,[r12],MASTER-MODEL
 ldi r0,m_pause
 ldi r1,0
 ldi r2,0
 jmp set_msg
up_dispatch:
 ; message timeout
 ld r0,[r10],MSG_T-DRAM
 test r0,r0
 jz up_nomt
 dec r0
 st r0,[r10],MSG_T-DRAM
 jnz up_nomt
 st r0,[r10],MSG-DRAM
up_nomt:
 ld r0,[r10],STATE_T-DRAM
 inc r0
 st r0,[r10],STATE_T-DRAM
 ld r1,[r10],STATE-DRAM
 ldi r2,ST_DRIVE
 cmp r1,r2
 jz do_drive
 ldi r2,ST_COUNT
 cmp r1,r2
 jz do_count
 ldi r2,ST_QRESULT
 cmp r1,r2
 jz do_qresult
 ldi r2,ST_FINISH
 cmp r1,r2
 jz do_finish
 ldi r2,ST_TIMEUP
 cmp r1,r2
 jz do_timeup
 ldi r2,ST_OVER
 cmp r1,r2
 jz do_over
 jmp do_title

quit_game:
 ldi r0,6
 ldi r2,255
 int 4
 int 1

; r0 = new state
set_state:
 st r0,[r10],STATE-DRAM
 ldi r0,0
 st r0,[r10],STATE_T-DRAM
 ret

; ------------------------------------------------------------ title
enter_title:
 ldi r0,ST_TITLE
 call set_state
 ldi r0,MD_ATTRACT
 st r0,[r10],GMODE-DRAM
 ldi r0,0
 st r0,[r10],CRASH_T-DRAM
 st r0,[r10],PX-DRAM
 st r0,[r10],GEAR-DRAM
 call engine_off
 ldi r0,setup_attract
 call setup_rivals
 ldi r0,m_press
 ldi r1,0
 ldi r2,0
 call set_msg
 ldi r0,1
 st r0,[r10],MSGBLINK-DRAM
 ret

do_title:
 ld r0,[r10],EDGES-DRAM
 ldi r1,ED_START
 test r0,r1
 jnz start_qual
 ldi r0,AUTOPILOT
 test r0,r0
 jz tt_auto
 ld r0,[r10],STATE_T-DRAM
 ldi r1,30
 cmp r0,r1
 jz start_qual
tt_auto:
 ; every two seconds the strip shows the next hint
 ld r0,[r10],STATE_T-DRAM
 mov r1,r0
 ldi r2,127
 and r1,r2
 ldi r2,1
 cmp r1,r2
 jnz tt_drive
 ldi r2,7
 shr r0,r2
 ldi r2,3
 and r0,r2
 push r0
 add r0,r0
 ldi r4,title_hints
 add r4,r0
 ldi r5,0
 lpm r0,[r4]
 ldi r1,0
 ldi r2,0
 call set_msg
 pop r0
 ldi r1,0
 test r0,r0
 jnz tt_blink
 ldi r1,1
tt_blink:
 st r1,[r10],MSGBLINK-DRAM
tt_drive:
 ; autopilot: cruise and hold the center line
 ld r0,[r10],SPEED-DRAM
 ldi r1,2000
 cmp r0,r1
 jc tt_fast
 ldi r1,10
 add r0,r1
 st r0,[r10],SPEED-DRAM
tt_fast:
 ld r0,[r10],PX-DRAM
 mov r1,r0
 ldi r2,3
 sar r1,r2
 sub r0,r1
 st r0,[r10],PX-DRAM
 call advance
 jmp move_rivals

start_qual:
 ldi r0,MD_QUAL
 st r0,[r10],GMODE-DRAM
 ldi r0,0
 st r0,[r10],SCORE-DRAM
 st r0,[r10],DISTACC-DRAM
 st r0,[r10],GRID-DRAM
 ldi r0,(64-PLAYER_D)&0x7FFF
 st r0,[r10],CAMZ-DRAM
 ldi r0,75*60
 st r0,[r10],TIME-DRAM
 ldi r0,setup_qual
 call setup_rivals
 ldi r0,m_qual
 jmp begin_countdown

; r0 = message shown during the countdown
begin_countdown:
 ldi r1,0
 ldi r2,0
 call set_msg
 ldi r0,0
 st r0,[r10],SPEED-DRAM
 st r0,[r10],CAMF-DRAM
 st r0,[r10],PX-DRAM
 st r0,[r10],GEAR-DRAM
 st r0,[r10],CRASH_T-DRAM
 st r0,[r10],PLAP-DRAM
 st r0,[r10],LAPT-DRAM
 st r0,[r10],OFFROAD-DRAM
 ld r0,[r10],CAMZ-DRAM
 ldi r1,PLAYER_D
 add r0,r1
 ldi r1,0x7FFF
 and r0,r1
 st r0,[r10],PZ-DRAM
 call engine_on
 ldi r0,ST_COUNT
 jmp set_state

; ------------------------------------------------------------ countdown
do_count:
 ld r0,[r10],STATE_T-DRAM
 ldi r1,90
 cmp r0,r1
 jnz sc_2
 ldi r0,m_3
 ldi r1,440*16
 jmp sc_beep
sc_2:
 ldi r1,150
 cmp r0,r1
 jnz sc_1
 ldi r0,m_2
 ldi r1,440*16
 jmp sc_beep
sc_1:
 ldi r1,210
 cmp r0,r1
 jnz sc_go
 ldi r0,m_1
 ldi r1,440*16
 jmp sc_beep
sc_go:
 ldi r1,270
 cmp r0,r1
 jnz sc_done
 ldi r0,ST_DRIVE
 call set_state
 ldi r0,m_go
 ldi r1,880*16
 call sc_beep
 ldi r0,60
 st r0,[r10],MSG_T-DRAM
sc_done:
 ret
sc_beep:
 push r1
 ldi r1,0
 ldi r2,0
 call set_msg
 pop r0
 jmp sfx_beep

; ------------------------------------------------------------ driving
do_drive:
 ld r0,[r10],LAPT-DRAM
 inc r0
 st r0,[r10],LAPT-DRAM
 ld r0,[r10],TIME-DRAM
 test r0,r0
 jz sd_timeout
 dec r0
 st r0,[r10],TIME-DRAM
 jnz sd_time_ok
sd_timeout:
 ld r0,[r10],GMODE-DRAM
 ldi r1,MD_QUAL
 cmp r0,r1
 jnz sd_timeup
 ldi r0,0
 st r0,[r10],GRID-DRAM
 ldi r0,ST_QRESULT
 call set_state
 ldi r0,m_notq
 ldi r1,0
 ldi r2,0
 call set_msg
 jmp coast
sd_timeup:
 ldi r0,ST_TIMEUP
 call set_state
 ldi r0,m_timeup
 ldi r1,0
 ldi r2,0
 call set_msg
 ldi r0,jingle_over
 call play_jingle
 jmp coast
sd_time_ok:
 ld r0,[r10],CRASH_T-DRAM
 test r0,r0
 jz sd_phys
 dec r0
 st r0,[r10],CRASH_T-DRAM
 ldi r1,0
 st r1,[r10],SPEED-DRAM
 test r0,r0
 jnz sd_move
 ; back on the road at the center line
 st r0,[r10],PX-DRAM
 call engine_on
 jmp sd_move
sd_phys:
 ldi r0,AUTOPILOT
 test r0,r0
 jz sd_human
 call auto_drive
sd_human:
 call physics
sd_move:
 call advance
 test r0,r0
 jz sd_rivals
 call lap_done
sd_rivals:
 call move_rivals
 jmp race_position

; States after the flag: no driver input, just roll to a stop.
coast:
 ldi r0,0
 st r0,[r10],INPUT-DRAM
 st r0,[r10],EDGES-DRAM
 ld r0,[r10],CRASH_T-DRAM
 test r0,r0
 jz co_phys
 dec r0
 st r0,[r10],CRASH_T-DRAM
 jmp co_move
co_phys:
 call physics
 ; hold the line through bends and ease back to the center
 ld r0,[r10],PX-DRAM
 ld r1,[r10],DRIFT-DRAM
 add r0,r1
 mov r1,r0
 ldi r2,4
 sar r1,r2
 sub r0,r1
 st r0,[r10],PX-DRAM
co_move:
 call advance
 jmp move_rivals

do_qresult:
 call coast
 ld r0,[r10],STATE_T-DRAM
 ldi r1,200
 cmp r0,r1
 jnz sq_done
 ld r0,[r10],GRID-DRAM
 test r0,r0
 jz game_over
 jmp start_race
sq_done:
 ret

do_finish:
 call coast
 ld r0,[r10],STATE_T-DRAM
 ldi r1,260
 cmp r0,r1
 jz game_over
 ret

do_timeup:
 call coast
 ld r0,[r10],STATE_T-DRAM
 ldi r1,150
 cmp r0,r1
 jz game_over
 ret

game_over:
 ldi r0,ST_OVER
 call set_state
 call engine_off
 ldi r0,m_over
 ldi r1,0
 ldi r2,0
 call set_msg
 ld r0,[r10],SCORE-DRAM
 ld r1,[r10],TOP-DRAM
 cmp r0,r1
 jnc go_same
 jz go_same
 st r0,[r10],TOP-DRAM
 call save_top
 ldi r0,m_newtop
 ldi r1,0
 ldi r2,0
 call set_msg
go_same:
 ret

do_over:
 call coast
 ld r0,[r10],STATE_T-DRAM
 ldi r1,240
 cmp r0,r1
 jz enter_title
 ret

; ------------------------------------------------------------ physics
; Gas, brake, gears, steering and the outward pull of a bend.
physics:
 ld r0,[r10],EDGES-DRAM
 ldi r1,ED_GEAR
 test r0,r1
 jz ph_nogear
 ld r0,[r10],GEAR-DRAM
 ldi r1,1
 xor r0,r1
 st r0,[r10],GEAR-DRAM
ph_nogear:
 ld r0,[r10],SPEED-DRAM
 ld r1,[r10],INPUT-DRAM
 ldi r2,IN_GAS
 test r1,r2
 jz ph_coast
 ld r2,[r10],GEAR-DRAM
 test r2,r2
 jnz ph_hi
 ; low gear: quick pull to 153 km/h, then the engine holds you back
 ldi r2,LO_TOP
 cmp r0,r2
 jc ph_lo_over
 ldi r3,13
 add r0,r3
 cmp r0,r2
 jnc ph_brake
 mov r0,r2
 jmp ph_brake
ph_lo_over:
 ldi r3,6
 sub r0,r3
 cmp r0,r2
 jc ph_brake
 mov r0,r2
 jmp ph_brake
ph_hi:
 ; high gear: sluggish from low speed, top speed 281 km/h
 ldi r3,2
 ldi r2,LO_TOP
 cmp r0,r2
 jnc ph_hi_add
 ldi r3,4
ph_hi_add:
 add r0,r3
 ldi r2,HI_TOP
 cmp r0,r2
 jnc ph_brake
 mov r0,r2
 jmp ph_brake
ph_coast:
 ldi r3,3
 call ph_sub
ph_brake:
 ldi r2,IN_BRAKE
 test r1,r2
 jz ph_grass
 ldi r3,28
 call ph_sub
ph_grass:
 ; off the road: the grass drags you down to about 70 km/h
 ld r2,[r10],PX-DRAM
 ldi r3,4
 sar r2,r3
 test r2,r2
 jge ph_abs
 neg r2
ph_abs:
 ldi r3,0
 ldi r4,150
 cmp r2,r4
 jl ph_onroad
 ldi r3,1
 ldi r4,700
 cmp r0,r4
 jnc ph_onroad
 ldi r4,20
 sub r0,r4
ph_onroad:
 st r3,[r10],OFFROAD-DRAM
 st r0,[r10],SPEED-DRAM
 ; steering rate grows with speed up to 3 texels a frame
 mov r2,r0
 ldi r3,LO_TOP
 cmp r2,r3
 jnc ph_rate
 mov r2,r3
ph_rate:
 ldi r3,5
 shr r2,r3
 ld r4,[r10],PX-DRAM
 ldi r3,IN_LEFT
 test r1,r3
 jz ph_r
 sub r4,r2
ph_r:
 ldi r3,IN_RIGHT
 test r1,r3
 jz ph_drift
 add r4,r2
ph_drift:
 st r4,[r10],PX-DRAM
 ; drift = curvature * (speed/16)^2 >> 14, toward the outside of the bend
 ldi r1,4
 shr r0,r1
 mul r0,r0
 mov r1,r0
 ld r0,[r10],CURVP-DRAM
 call smul
 ldi r2,14
 shr r0,r2
 ldi r2,2
 shl r1,r2
 or r0,r1
 st r0,[r10],DRIFT-DRAM
 ld r4,[r10],PX-DRAM
 sub r4,r0
 ; keep the car within 400 texels of the center line
 ldi r2,6400
 cmp r4,r2
 jl ph_c1
 mov r4,r2
ph_c1:
 ldi r2,-6400
 cmp r4,r2
 jg ph_c2
 mov r4,r2
ph_c2:
 st r4,[r10],PX-DRAM
 ret
; r0 -= r3, not below zero
ph_sub:
 cmp r0,r3
 jc ph_sub_ok
 ldi r0,0
 ret
ph_sub_ok:
 sub r0,r3
 ret

; Move the camera by the current speed. Returns r0 = 1 when the player's
; car crossed the line.
advance:
 ld r0,[r10],CAMF-DRAM
 ld r1,[r10],SPEED-DRAM
 add r0,r1
 mov r1,r0
 ldi r2,255
 and r0,r2
 st r0,[r10],CAMF-DRAM
 ldi r2,8
 shr r1,r2
 push r1
 ld r0,[r10],CAMZ-DRAM
 add r0,r1
 ldi r2,0x7FFF
 and r0,r2
 st r0,[r10],CAMZ-DRAM
 ; distance points while racing or qualifying
 ld r2,[r10],GMODE-DRAM
 test r2,r2
 jz av_nopts
 ld r2,[r10],STATE-DRAM
 ldi r3,ST_DRIVE
 cmp r2,r3
 jnz av_nopts
 ld r2,[r10],DISTACC-DRAM
 add r2,r1
 ldi r3,128
 cmp r2,r3
 jnc av_pts_done
 sub r2,r3
 ld r4,[r10],SCORE-DRAM
 inc r4
 st r4,[r10],SCORE-DRAM
av_pts_done:
 st r2,[r10],DISTACC-DRAM
av_nopts:
 ; curvature under the car turns the mountains
 ldi r1,PLAYER_D
 add r0,r1
 ldi r1,0x7FFF
 and r0,r1
 push r0
 call curv_at
 st r0,[r10],CURVP-DRAM
 ld r1,[r10],SPEED-DRAM
 ldi r2,4
 shr r1,r2
 call smul
 ldi r2,8
 shr r0,r2
 shl r1,r2
 or r0,r1
 ld r1,[r10],BGX-DRAM
 add r0,r1
 ldi r1,0x3FFF
 and r0,r1
 st r0,[r10],BGX-DRAM
 ; lap detection
 pop r0
 pop r1
 ld r2,[r10],PZ-DRAM
 st r0,[r10],PZ-DRAM
 cmp r0,r2
 jc av_nolap
 ldi r0,1
 ret
av_nolap:
 ldi r0,0
 ret

lap_done:
 ld r0,[r10],GMODE-DRAM
 ldi r1,MD_QUAL
 cmp r0,r1
 jnz ld_race
 ; qualifying: the lap time decides the grid slot
 ld r0,[r10],LAPT-DRAM
 st r0,[r10],QTIME-DRAM
 ldi r2,0
 ldi r4,qual_times
 ldi r5,0
ld_q:
 inc r2
 lpm r1,[r4]
 inc r4
 inc r4
 cmp r0,r1
 jc ld_q
 st r2,[r10],GRID-DRAM
 ; bonus 4000, 2000, 1400, 1000, 800, 600, 400, 200 points
 add r2,r2
 ldi r4,grid_bonus-2
 add r4,r2
 ldi r5,0
 lpm r1,[r4]
 ld r0,[r10],SCORE-DRAM
 add r0,r1
 st r0,[r10],SCORE-DRAM
 ldi r0,ST_QRESULT
 call set_state
 ld r2,[r10],GRID-DRAM
 ldi r0,48
 add r2,r0
 ldi r0,m_grid
 ldi r1,0
 call set_msg
 ldi r0,jingle_lap
 jmp play_jingle
ld_race:
 ldi r0,0
 st r0,[r10],LAPT-DRAM
 ld r0,[r10],PLAP-DRAM
 inc r0
 st r0,[r10],PLAP-DRAM
 ldi r1,RACE_LAPS
 cmp r0,r1
 jnc ld_more
 ; finished
 call race_position
 ldi r0,ST_FINISH
 call set_state
 ld r1,[r10],POS-DRAM
 add r1,r1
 ldi r4,finish_bonus-2
 add r4,r1
 ldi r5,0
 lpm r1,[r4]
 ld r0,[r10],TIME-DRAM
 ldi r2,60
 div r0,r2
 ldi r2,20
 mul r0,r2
 add r0,r1
 ld r1,[r10],SCORE-DRAM
 add r0,r1
 st r0,[r10],SCORE-DRAM
 ld r2,[r10],POS-DRAM
 ldi r0,48
 add r2,r0
 ldi r0,m_finish
 ldi r1,0
 call set_msg
 ldi r0,jingle_finish
 jmp play_jingle
ld_more:
 ld r0,[r10],TIME-DRAM
 ldi r1,58*60
 add r0,r1
 ldi r1,99*60
 cmp r0,r1
 jnc ld_tcap
 mov r0,r1
ld_tcap:
 st r0,[r10],TIME-DRAM
 ld r0,[r10],PLAP-DRAM
 ldi r1,RACE_LAPS-1
 cmp r0,r1
 ldi r0,m_ext
 jnz ld_msg
 ldi r0,m_final
ld_msg:
 ldi r1,150
 ldi r2,0
 call set_msg
 ldi r0,jingle_lap
 jmp play_jingle

start_race:
 push r7
 ldi r0,MD_RACE
 st r0,[r10],GMODE-DRAM
 ldi r0,75*60
 st r0,[r10],TIME-DRAM
 ; grid slot k sits at z = 1100 - 72(k-1), alternating sides
 ldi r0,0
 st r0,[r10],NRIV-DRAM
 ldi r7,1
sr_slot:
 ldi r0,72
 mov r1,r7
 dec r1
 mul r0,r1
 ldi r1,1100
 sub r1,r0
 mov r2,r7
 ldi r3,1
 and r2,r3
 ldi r3,56
 jz sr_side
 ldi r3,-56
sr_side:
 ld r0,[r10],GRID-DRAM
 cmp r0,r7
 jnz sr_rival
 ldi r0,PLAYER_D
 sub r1,r0
 st r1,[r10],CAMZ-DRAM
 jmp sr_next
sr_rival:
 push r8
 push r9
 ld r8,[r10],NRIV-DRAM
 add r8,r8
 ldi r9,16
 st r1,[r8],RZ-DRAM
 st r3,[r8],RLAT-DRAM
 st r3,[r8],RTGT-DRAM
 ldi r0,0
 st r0,[r8],RF-DRAM
 st r0,[r8],RSPD-DRAM
 st r0,[r8],RLAP-DRAM
 ldi r0,34
 mul r0,r7
 ldi r1,2740
 sub r1,r0
 st r1,[r8],RBASE-DRAM
 ldi r0,61
 mul r0,r7
 st r0,[r8],RTIMER-DRAM
 mov r0,r8
 ldi r1,1
 shr r0,r1
 ldi r1,5
 mod r0,r1
 inc r0
 st r0,[r8],RLIV-DRAM
 ldi r0,1
 st r0,[r8],RAHEAD-DRAM
 ld r0,[r10],NRIV-DRAM
 inc r0
 st r0,[r10],NRIV-DRAM
 pop r9
 pop r8
sr_next:
 inc r7
 ldi r0,9
 cmp r7,r0
 jnz sr_slot
 ; everyone sits behind the line; RAHEAD for rivals behind the player is 0
 call refresh_ahead
 ldi r0,m_race
 call begin_countdown
 ; begin_countdown resets PX, so put the car in its grid lane afterwards
 ld r0,[r10],GRID-DRAM
 ldi r1,1
 and r0,r1
 ldi r0,56*16
 jz sr_px
 ldi r0,-56*16
sr_px:
 st r0,[r10],PX-DRAM
 call race_position
 pop r7
 ret

; r0 = table of NRIV, then z, lateral, base speed, livery per rival
setup_rivals:
 push r8
 push r9
 mov r4,r0
 ldi r5,0
 lpm r0,[r4]
 st r0,[r10],NRIV-DRAM
 mov r6,r0
 ldi r8,0
 ldi r9,16
sv_loop:
 lpm r0,[r4],2
 st r0,[r8],RZ-DRAM
 lpm r0,[r4],4
 st r0,[r8],RLAT-DRAM
 st r0,[r8],RTGT-DRAM
 lpm r0,[r4],6
 st r0,[r8],RBASE-DRAM
 st r0,[r8],RSPD-DRAM
 lpm r0,[r4],8
 st r0,[r8],RLIV-DRAM
 ldi r0,8
 add r4,r0
 ldi r0,0
 st r0,[r8],RF-DRAM
 st r0,[r8],RLAP-DRAM
 ldi r0,40
 mul r0,r8
 st r0,[r8],RTIMER-DRAM
 inc r8
 inc r8
 dec r6
 jnz sv_loop
 pop r9
 pop r8
 jmp refresh_ahead

; Rival i is "ahead" when it is in front of the player's car.
refresh_ahead:
 push r8
 push r9
 ldi r9,16
 ld r8,[r10],NRIV-DRAM
rf_loop:
 dec r8
 jl rf_done
 push r8
 add r8,r8
 call rival_rel
 ldi r1,0
 test r0,r0
 jle rf_set
 ldi r1,1
rf_set:
 st r1,[r8],RAHEAD-DRAM
 pop r8
 jmp rf_loop
rf_done:
 pop r9
 pop r8
 ret

; r8 = rival index*2, r9 = 16. Returns r0 = signed distance from the
; player's car to the rival along the track.
rival_rel:
 ld r0,[r8],RZ-DRAM
 ld r1,[r10],CAMZ-DRAM
 sub r0,r1
 ldi r1,PLAYER_D
 sub r0,r1
 ldi r1,0x7FFF
 and r0,r1
 ldi r1,16384
 cmp r0,r1
 jnc rr_done
 ldi r1,32768
 sub r0,r1
rr_done:
 ret

move_rivals:
 push r7
 push r8
 push r9
 ldi r9,16
 ld r7,[r10],NRIV-DRAM
 ldi r8,0
mr_loop:
 test r7,r7
 jz mr_done
 ; slow down for bends
 ld r0,[r8],RZ-DRAM
 call curv_at
 test r0,r0
 jge mr_c
 neg r0
mr_c:
 ldi r1,14
 mul r0,r1
 ld r1,[r8],RBASE-DRAM
 sub r1,r0
 ld r0,[r8],RSPD-DRAM
 cmp r0,r1
 jc mr_slow
 ldi r2,9
 add r0,r2
 cmp r0,r1
 jnc mr_spd
 mov r0,r1
 jmp mr_spd
mr_slow:
 ldi r2,10
 sub r0,r2
 cmp r0,r1
 jc mr_spd
 mov r0,r1
mr_spd:
 st r0,[r8],RSPD-DRAM
 ld r1,[r8],RF-DRAM
 add r0,r1
 mov r1,r0
 ldi r2,255
 and r0,r2
 st r0,[r8],RF-DRAM
 ldi r2,8
 shr r1,r2
 ld r0,[r8],RZ-DRAM
 add r0,r1
 ldi r1,32768
 cmp r0,r1
 jnc mr_nowrap
 sub r0,r1
 ld r1,[r8],RLAP-DRAM
 inc r1
 st r1,[r8],RLAP-DRAM
mr_nowrap:
 st r0,[r8],RZ-DRAM
 ; change lanes now and then
 ld r0,[r8],RTIMER-DRAM
 dec r0
 jnz mr_keep
 call rand
 mov r1,r0
 ldi r2,3
 and r1,r2
 add r1,r1
 ldi r2,lanes
 add r2,r1
 ldi r3,0
 lpm r1,[r2]
 st r1,[r8],RTGT-DRAM
 ldi r1,127
 and r0,r1
 ldi r1,100
 add r0,r1
mr_keep:
 st r0,[r8],RTIMER-DRAM
 ld r0,[r8],RLAT-DRAM
 ld r1,[r8],RTGT-DRAM
 cmp r0,r1
 jz mr_lane
 jg mr_left
 inc r0
 jmp mr_lane
mr_left:
 dec r0
mr_lane:
 st r0,[r8],RLAT-DRAM
 ; passing and contact only matter while driving
 ld r0,[r10],GMODE-DRAM
 test r0,r0
 jz mr_next
 call rival_rel
 mov r4,r0
 ldi r1,0
 test r0,r0
 jle mr_behind
 ldi r1,1
mr_behind:
 ld r2,[r8],RAHEAD-DRAM
 st r1,[r8],RAHEAD-DRAM
 test r2,r2
 jz mr_contact
 test r1,r1
 jnz mr_contact
 ; just passed: 200 points if it was close, not a lap wrap
 ldi r2,-2000
 cmp r4,r2
 jl mr_contact
 ld r2,[r10],STATE-DRAM
 ldi r3,ST_DRIVE
 cmp r2,r3
 jnz mr_contact
 ld r2,[r10],SCORE-DRAM
 ldi r3,20
 add r2,r3
 st r2,[r10],SCORE-DRAM
mr_contact:
 ld r2,[r10],STATE-DRAM
 ldi r3,ST_DRIVE
 cmp r2,r3
 jnz mr_next
 ld r2,[r10],CRASH_T-DRAM
 test r2,r2
 jnz mr_next
 mov r0,r4
 test r0,r0
 jge mr_d
 neg r0
mr_d:
 ldi r1,24
 cmp r0,r1
 jc mr_next
 ld r0,[r8],RLAT-DRAM
 ld r1,[r10],PX-DRAM
 ldi r2,4
 sar r1,r2
 sub r0,r1
 jge mr_d2
 neg r0
mr_d2:
 ldi r1,54
 cmp r0,r1
 jc mr_next
 call crash
mr_next:
 inc r8
 inc r8
 dec r7
 jmp mr_loop
mr_done:
 pop r9
 pop r8
 pop r7
 ret

crash:
 ldi r0,CRASH_FRAMES
 st r0,[r10],CRASH_T-DRAM
 ldi r0,0
 st r0,[r10],SPEED-DRAM
 call engine_off
 jmp sfx_crash

; POS = 1 + rivals further around the race than the player.
race_position:
 push r8
 push r9
 ldi r9,16
 ld r8,[r10],NRIV-DRAM
 add r8,r8
 ldi r4,1
 ld r5,[r10],PLAP-DRAM
 ld r6,[r10],PZ-DRAM
rp_loop:
 test r8,r8
 jz rp_done
 dec r8
 dec r8
 ld r0,[r8],RLAP-DRAM
 cmp r0,r5
 jg rp_ahead
 jl rp_loop
 ld r0,[r8],RZ-DRAM
 cmp r0,r6
 jnc rp_loop
 jz rp_loop
rp_ahead:
 inc r4
 jmp rp_loop
rp_done:
 st r4,[r10],POS-DRAM
 pop r9
 pop r8
 ret

; ------------------------------------------------------------ top score
load_top:
 ldi r0,0
 ldi r2,SCOREFILE&65535
 ldi r3,SCOREFILE>>16
 int 3
 ldi r1,255
 and r0,r1
 jnz lt_bad
 ldi r0,1
 ldi r2,TOP&65535
 ldi r3,TOP>>16
 ldi r4,4
 int 3
 push r0
 ldi r0,4
 int 3
 pop r0
 ldi r1,255
 and r0,r1
 jnz lt_bad
 ld r0,[r10],TOP-DRAM
 ldi r1,0x5A5A
 xor r0,r1
 ld r1,[r10],TOPCHK-DRAM
 cmp r0,r1
 jnz lt_bad
 ret
lt_bad:
 ldi r0,2000
 st r0,[r10],TOP-DRAM
 ret

; Best effort: a read-only disk simply keeps the score until power off.
save_top:
 ld r0,[r10],TOP-DRAM
 ldi r1,0x5A5A
 xor r0,r1
 st r0,[r10],TOPCHK-DRAM
 ldi r0,0
 ldi r2,SCOREFILE&65535
 ldi r3,SCOREFILE>>16
 int 3
 ldi r1,255
 and r0,r1
 jnz st_fail
 ldi r0,2
 ldi r2,TOP&65535
 ldi r3,TOP>>16
 ldi r4,4
 int 3
 ldi r0,4
 int 3
st_fail:
 ret

; ------------------------------------------------------------ data
; Qualifying lap limits in frames for grid slots 1-7; slower is slot 8.
qual_times:
.word 3330,3450,3570,3720,3900,4080,4260,65535
grid_bonus:
.word 400,200,140,100,80,60,40,20
finish_bonus:
.word 500,300,200,120,80,60,40,20
lanes:
.word -84,-28,28,84
title_hints:
.word m_press,m_drive,m_shift,m_esc
setup_attract:
.word 5
.word 1800,-84,2050,1
.word 5200,28,2150,2
.word 9300,-28,1950,3
.word 15800,84,2250,4
.word 23000,-84,2100,5
setup_qual:
.word 4
.word 3600,-28,2000,1
.word 10400,84,2150,2
.word 17300,-84,1950,3
.word 25600,28,2200,4

; Test driver, built only with build.py --autopilot. It uses the same
; inputs a player has: full gas, high gear above 150 km/h, steer for the
; center line and lift when the bend pulls harder than the wheel.
auto_drive:
 ld r0,[r10],SPEED-DRAM
 ldi r1,1500
 cmp r0,r1
 ldi r2,0
 jnc ap_gear
 ldi r2,1
ap_gear:
 st r2,[r10],GEAR-DRAM
 ldi r3,IN_GAS
 ld r0,[r10],DRIFT-DRAM
 test r0,r0
 jge ap_dabs
 neg r0
ap_dabs:
 ldi r1,44
 cmp r0,r1
 jnc ap_steer
 ldi r3,0
ap_steer:
 ld r0,[r10],PX-DRAM
 ld r1,[r10],DRIFT-DRAM
 sub r0,r1
 ldi r1,64
 cmp r0,r1
 jl ap_r
 ldi r1,IN_LEFT
 or r3,r1
 jmp ap_set
ap_r:
 ldi r1,-64
 cmp r0,r1
 jg ap_set
 ldi r1,IN_RIGHT
 or r3,r1
ap_set:
 st r3,[r10],INPUT-DRAM
 ldi r0,0
 st r0,[r10],EDGES-DRAM
 ret
