; How each kind of entity behaves. Each routine runs once a frame for the
; entity at r8:r9 and may change r0-r7.
.section PRAM

ai_none:
 ret

; Show frame base + 0/1, changing every 8 (or 16) frames.
anim2:
 ldi r0,3
 call etype
 lv r1,FRAME
 ldi r2,3
 shr r1,r2
 ldi r2,1
 and r1,r2
 add r0,r1
 se r0,E_FRAME
 ret

; r0, r1 = the current entity's center in pixels. Changes r2.
ent_center:
 ldi r0,7
 call etype
 ldi r1,1
 shr r0,r1
 mov r2,r0
 le r0,E_X
 ldi r1,4
 sar r0,r1
 add r0,r2
 le r1,E_Y
 push r2
 ldi r2,4
 sar r1,r2
 pop r2
 add r1,r2
 ret

; r0, r1 = hero center minus entity center (pixels).
to_hero:
 call ent_center
 lv r2,HX
 ldi r3,4
 sar r2,r3
 ldi r3,8
 add r2,r3
 sub r2,r0
 lv r3,HY
 ldi r4,4
 sar r3,r4
 ldi r4,8
 add r3,r4
 sub r3,r1
 mov r0,r2
 mov r1,r3
 ret

; r0 = the direction (0 down 1 up 2 left 3 right) for r0, r1 = dx, dy.
dir_of:
 push r0
 push r1
 call abs
 mov r2,r0
 pop r0
 push r0
 call abs
 pop r1
 pop r3
 ; r2 = |dx|, r0 = |dy|, r3 = dx, r1 = dy
 cmp r2,r0
 jnc .vert
 ldi r0,3
 test r3,r3
 jge .done
 ldi r0,2
 ret
.vert:
 ldi r0,0
 test r1,r1
 jge .done
 ldi r0,1
.done:
 ret

; Walk about: a new random direction now and then, or after bumping into
; something. r6 = speed.
wander:
 le r0,E_TIMER
 test r0,r0
 jz .choose
 dec r0
 se r0,E_TIMER
 jmp .move
.choose:
 push r6
 ldi r0,4
 call rand_below
 se r0,E_DIR
 ldi r0,60
 call rand_below
 ldi r1,24
 add r0,r1
 se r0,E_TIMER
 pop r6
.move:
 le r0,E_DIR
 call dir_step
 mul r0,r6
 mul r1,r6
 call ent_move
 test r0,r0
 jz .done
 ldi r0,0
 se r0,E_TIMER
.done:
 ret

; Speed of this type in r6.
ent_speed:
 ldi r0,5
 call etype
 mov r6,r0
 ret

; Spawn type r0 from the current entity's center, aimed at the hero at
; speed r1 (1/16 px a frame).
spawn_aimed:
 sv r0,TMP2
 sv r1,TMP3
 call to_hero
 push r0
 push r1
 call abs
 mov r4,r0
 pop r1
 pop r0
 push r0
 push r1
 mov r0,r1
 call abs
 cmp r4,r0
 jc .m
 mov r4,r0
.m:
 test r4,r4
 jnz .nz
 inc r4
.nz:
 pop r1
 pop r0
 lv r2,TMP3
 mul r0,r2
 div.s r0,r4
 mul r1,r2
 div.s r1,r4
 sv r0,TMP0
 sv r1,TMP1
 call dir_of
 push r0
 call ent_center
 ldi r2,8
 sub r0,r2
 sub r1,r2
 ldi r2,4
 shl r0,r2
 shl r1,r2
 mov r2,r0
 mov r3,r1
 pop r1
 lv r0,TMP2
 call spawn_at
 ldi r1,0xFFFF
 cmp r0,r1
 jz .done
 ldi r1,16
 lv r2,TMP0
 st r2,[r0],E_VX
 lv r2,TMP1
 st r2,[r0],E_VY
.done:
 ret

; Spawn type r0 from the current entity going straight in direction r1 at
; speed r2. The frame is the type's (vertical) frame, turned to suit.
spawn_straight:
 sv r0,TMP2
 sv r1,TMP3
 push r2
 mov r0,r1
 call dir_step
 pop r2
 mul r0,r2
 mul r1,r2
 sv r0,TMP0
 sv r1,TMP1
 le r2,E_X
 le r3,E_Y
 lv r0,TMP2
 lv r1,TMP3
 call spawn_at
 ldi r1,0xFFFF
 cmp r0,r1
 jz .done
 ldi r1,16
 lv r2,TMP0
 st r2,[r0],E_VX
 lv r2,TMP1
 st r2,[r0],E_VY
 push r0
 lv r0,TMP3
 call shot_look
 pop r4
 ldi r5,16
 ld r2,[r4],E_FRAME
 add r2,r0
 st r2,[r4],E_FRAME
 st r1,[r4],E_SFL
.done:
 ret

; r0 = direction. Returns r0 = frame offset (0 vertical, 1 horizontal) and
; r1 = flips for art that points up (or right, when horizontal).
shot_look:
 add r0,r0
 mov r2,r0
 ldi r3,0
 lpm r1,[r2],look_flip
 lpm r0,[r2],look_frame
 ret
look_frame:
.word 0,0,1,1
look_flip:
.word 4,0,2,0

; ------------------------------------------------------------ monsters
ai_slime:
 call anim2
 ; hop: move in bursts
 lv r0,FRAME
 ldi r1,16
 test r0,r1
 jz .rest
 call ent_speed
 jmp wander
.rest:
 ret

ai_walker:
 call anim2
 call ent_speed
 jmp wander

ai_plant:
 call anim2
 le r0,E_TIMER
 inc r0
 se r0,E_TIMER
 ldi r1,100
 cmp r0,r1
 jnc .done
 ldi r0,0
 se r0,E_TIMER
 call rand
 ldi r1,32
 and r0,r1
 se r0,E_TIMER
 ldi r0,ET_SEED
 ldi r1,40
 jmp spawn_aimed
.done:
 ret

ai_bat:
 call anim2
 le r0,E_TIMER
 test r0,r0
 jz .turn
 dec r0
 se r0,E_TIMER
 jmp .fly
.turn:
 ldi r0,40
 call rand_below
 ldi r1,20
 add r0,r1
 se r0,E_TIMER
 ldi r0,49
 call rand_below
 ldi r1,24
 sub r0,r1
 se r0,E_VX
 ldi r0,49
 call rand_below
 ldi r1,24
 sub r0,r1
 se r0,E_VY
.fly:
 le r0,E_VX
 le r1,E_VY
 call ent_move
 test r0,r0
 jz .done
 ldi r0,0
 se r0,E_TIMER
.done:
 ret

ai_goblin:
 ; frame by direction
 le r0,E_DIR
 add r0,r0
 mov r2,r0
 ldi r3,0
 lpm r1,[r2],gob_frames
 lv r0,FRAME
 ldi r2,3
 shr r0,r2
 ldi r2,1
 and r0,r2
 add r1,r0
 se r1,E_FRAME
 ldi r1,0
 le r0,E_DIR
 ldi r2,2
 cmp r0,r2
 jnz .nf
 ldi r1,2
.nf:
 se r1,E_SFL
 call ent_speed
 call wander
 ; throw a spear when the hero is in line
 le r0,E_AUX
 test r0,r0
 jz .ready
 dec r0
 se r0,E_AUX
 ret
.ready:
 call to_hero
 mov r4,r0
 mov r5,r1
 mov r0,r4
 call abs
 ldi r2,8
 cmp r0,r2
 jnc .inline
 mov r0,r5
 call abs
 ldi r2,8
 cmp r0,r2
 jc .done
.inline:
 mov r0,r4
 mov r1,r5
 call dir_of
 le r1,E_DIR
 cmp r0,r1
 jnz .done
 ldi r0,90
 se r0,E_AUX
 ldi r0,ET_SPEAR
 le r1,E_DIR
 ldi r2,40
 jmp spawn_straight
.done:
 ret
gob_frames:
.word FR_GOB_DOWN0,FR_GOB_UP0,FR_GOB_SIDE0,FR_GOB_SIDE0

ai_ghost:
 call anim2
 lv r0,FRAME
 ldi r1,1
 test r0,r1
 jz .done
 call to_hero
 ldi r6,12
 jmp step_toward
.done:
 ret

ai_wisp:
 call anim2
 le r0,E_VX
 test r0,r0
 jnz .move
 ldi r0,20
 se r0,E_VX
 se r0,E_VY
.move:
 le r0,E_VX
 ldi r1,0
 call ent_move
 test r0,r0
 jz .y
 le r0,E_VX
 neg r0
 se r0,E_VX
.y:
 ldi r0,0
 le r1,E_VY
 call ent_move
 test r0,r0
 jz .done
 le r0,E_VY
 neg r0
 se r0,E_VY
.done:
 ret

; ------------------------------------------------------------ shots
ai_shot:
 le r0,E_VX
 le r1,E_VY
 call ent_move
 test r0,r0
 jz .done
 jmp ent_remove
.done:
 ret

; The sword's light and arrows.
ai_hshot:
 le r0,E_STATE
 test r0,r0
 jnz .moving
 inc r0
 se r0,E_STATE
 le r0,E_DIR
 call shot_look
 le r2,E_FRAME
 add r2,r0
 se r2,E_FRAME
 se r1,E_SFL
.moving:
 call ent_speed
 le r0,E_DIR
 call dir_step
 mul r0,r6
 mul r1,r6
 call ent_move
 test r0,r0
 jnz .gone
 le r0,E_TYPE
 ldi r1,ET_ARROW
 cmp r0,r1
 jz .arrow
 ; the light: as strong as the sword
 lv r0,ITEMS
 ldi r1,ITM_SILVER
 and r0,r1
 ldi r1,4
 shr r0,r1
 inc r0
 ldi r1,0
 call hit_enemies
 test r0,r0
 jnz .gone
 ret
.arrow:
 ldi r0,2
 ldi r1,1
 call hit_enemies
 test r0,r0
 jnz .gone
 ret
.gone:
 le r0,E_TYPE
 ldi r1,ET_ARROW
 cmp r0,r1
 jnz .rm
 ; an arrow into a wall eye
 call ent_center
 push r0
 push r1
 le r2,E_DIR
 mov r0,r2
 call dir_step
 ldi r2,10
 mul r0,r2
 mul r1,r2
 pop r3
 pop r2
 add r0,r2
 add r1,r3
 ldi r2,4
 shr r0,r2
 shr r1,r2
 ldi r2,64
 call hit_tile
.rm:
 jmp ent_remove

ai_bomb:
 le r0,E_TIMER
 inc r0
 se r0,E_TIMER
 ldi r1,8
 and r1,r0
 ldi r2,FR_BOMB
 se r2,E_FRAME
 ldi r1,48
 cmp r0,r1
 jnc .done
 ldi r0,ET_BOOM
 se r0,E_TYPE
 ldi r0,0
 se r0,E_TIMER
 se r0,E_SFL
.done:
 ret

ai_boom:
 le r0,E_TIMER
 inc r0
 se r0,E_TIMER
 ldi r1,1
 cmp r0,r1
 jnz .anim
 call sfx_boom
 ldi r0,12
 sv r0,SHAKE
 ; walls and monsters nearby
 ldi r0,4
 ldi r1,2
 call hit_enemies
 call ent_center
 ldi r2,4
 shr r0,r2
 shr r1,r2
 sv r0,BOXL
 sv r1,BOXT
 ldi r7,0
.tiles:
 mov r2,r7
 add r2,r2
 ldi r3,0
 lpm r0,[r2],blast_dx
 lpm r1,[r2],blast_dy
 lv r2,BOXL
 add r0,r2
 lv r2,BOXT
 add r1,r2
 test r0,r0
 jl .skip
 test r1,r1
 jl .skip
 ldi r2,20
 cmp r0,r2
 jc .skip
 ldi r2,11
 cmp r1,r2
 jc .skip
 push r7
 ldi r2,4
 call hit_tile
 pop r7
.skip:
 inc r7
 ldi r0,9
 cmp r7,r0
 jnz .tiles
.anim:
 le r0,E_TIMER
 ldi r1,2
 shr r0,r1
 ldi r1,1
 and r0,r1
 ldi r1,FR_BOOM0
 add r0,r1
 se r0,E_FRAME
 le r0,E_TIMER
 ldi r1,20
 cmp r0,r1
 jnc .done
 jmp ent_remove
.done:
 ret
blast_dx:
.word 0,-1,1,0,0,-1,1,-1,1
blast_dy:
.word 0,0,0,-1,1,-1,-1,1,1

ai_flame:
 call anim2
 le r0,E_TIMER
 inc r0
 se r0,E_TIMER
 ldi r1,20
 cmp r0,r1
 jc .burn
 call ent_speed
 le r0,E_DIR
 call dir_step
 mul r0,r6
 mul r1,r6
 call ent_move
 test r0,r0
 jz .hit
 ldi r0,20
 se r0,E_TIMER
.burn:
 le r0,E_TIMER
 ldi r1,20
 cmp r0,r1
 jnz .later
 ; set what it rests on alight
 call ent_center
 ldi r2,4
 shr r0,r2
 shr r1,r2
 push r0
 push r1
 ldi r2,8
 call hit_tile
 pop r1
 pop r0
 ; and what it ran into
 push r0
 push r1
 le r0,E_DIR
 call dir_step
 pop r3
 pop r2
 add r0,r2
 add r1,r3
 ldi r2,8
 call hit_tile
.later:
 le r0,E_TIMER
 ldi r1,64
 cmp r0,r1
 jnc .hit
 jmp ent_remove
.hit:
 ldi r0,1
 ldi r1,1
 jmp hit_enemies

; A monster's last breath, then what it left.
ai_puff:
 le r0,E_TIMER
 inc r0
 se r0,E_TIMER
 ldi r1,2
 shr r0,r1
 ldi r1,1
 and r0,r1
 ldi r1,FR_PUFF0
 add r0,r1
 se r0,E_FRAME
 le r0,E_TIMER
 ldi r1,14
 cmp r0,r1
 jnc .done
 le r0,E_PAR
 test r0,r0
 jz ent_remove
 dec r0
 se r0,E_PAR
 ldi r1,ET_DROP
 se r1,E_TYPE
 ldi r1,0
 se r1,E_TIMER
 add r0,r0
 mov r2,r0
 ldi r3,0
 lpm r0,[r2],drop_frames
 se r0,E_FRAME
.done:
 ret
drop_frames:
.word FR_HEART,FR_GEM,FR_GEM5,FR_BOMBS

; Drops fade after a while; keys stay.
ai_drop:
 le r0,E_TYPE
 ldi r1,ET_KEY
 cmp r0,r1
 jz .done
 le r0,E_TIMER
 inc r0
 se r0,E_TIMER
 ldi r1,360
 cmp r0,r1
 jc .gone
 ldi r1,260
 cmp r0,r1
 jnc .show
 ldi r1,4
 and r0,r1
 ldi r1,2
 shl r0,r1
 se r0,E_SFL
 ret
.show:
 ldi r0,0
 se r0,E_SFL
.done:
 ret
.gone:
 jmp ent_remove

ai_item:
 le r0,E_PAR
 ldi r1,127
 and r0,r1
 call item_frame
 se r0,E_FRAME
 ret

ai_npc:
 ldi r0,FR_HERMIT
 le r1,E_PAR
 add r0,r1
 se r0,E_FRAME
 ret

ai_fire:
 jmp anim2

; ------------------------------------------------------------ bosses
; Animate a boss and keep it inside the room's walls.
boss_common:
 ldi r0,3
 call etype
 lv r1,FRAME
 ldi r2,4
 shr r1,r2
 ldi r2,1
 and r1,r2
 add r0,r1
 se r0,E_FRAME
 le r0,E_X
 ldi r1,16*16
 cmp r0,r1
 jge .x1
 se r1,E_X
.x1:
 ldi r1,272*16
 cmp r0,r1
 jle .x2
 se r1,E_X
.x2:
 le r0,E_Y
 ldi r1,16*16
 cmp r0,r1
 jge .y1
 se r1,E_Y
.y1:
 ldi r1,128*16
 cmp r0,r1
 jle .y2
 se r1,E_Y
.y2:
 ret

; Drift toward the hero at speed r6.
chase:
 call to_hero
step_toward:
 push r1
 call sgn_mul
 pop r1
 push r0
 mov r0,r1
 call sgn_mul
 mov r1,r0
 pop r0
 jmp ent_move

; r0 = r6 times the sign of r0.
sgn_mul:
 test r0,r0
 jz .done
 jl .neg
 mov r0,r6
 ret
.neg:
 mov r0,r6
 neg r0
.done:
 ret

; Bounce around the room at E_VX, E_VY.
bounce:
 le r0,E_VX
 le r1,E_VY
 call ent_move
 le r0,E_X
 ldi r1,16*16
 cmp r0,r1
 jle .flipx
 ldi r1,272*16
 cmp r0,r1
 jl .y
.flipx:
 le r0,E_VX
 neg r0
 se r0,E_VX
 le r0,E_X
 le r1,E_VX
 add r0,r1
 se r0,E_X
.y:
 le r0,E_Y
 ldi r1,16*16
 cmp r0,r1
 jle .flipy
 ldi r1,128*16
 cmp r0,r1
 jl .done
.flipy:
 le r0,E_VY
 neg r0
 se r0,E_VY
 le r0,E_Y
 le r1,E_VY
 add r0,r1
 se r0,E_Y
.done:
 ret

; Count the boss's timer: r0 = 1 every r1 frames.
boss_tick:
 le r0,E_TIMER
 inc r0
 se r0,E_TIMER
 cmp r0,r1
 jnc .no
 ldi r0,0
 se r0,E_TIMER
 ldi r0,1
 ret
.no:
 ldi r0,0
 ret

; The Gloomgel: a great slime that leaves little ones behind it.
ai_boss1:
 call boss_common
 ldi r6,8
 call chase
 ldi r1,110
 call boss_tick
 test r0,r0
 jz .done
 ldi r0,ET_SLIME
 call count_type
 ldi r1,3
 cmp r0,r1
 jc .done
 le r2,E_X
 le r3,E_Y
 ldi r0,8*16
 add r2,r0
 add r3,r0
 ldi r0,ET_SLIME
 ldi r1,0
 jmp spawn_at
.done:
 ret

; r0 = how many entities of type r0 exist.
count_type:
 ldi r4,ENTS&65535
 ldi r5,16
 ldi r6,NENT
 ldi r2,0
.loop:
 ld r1,[r4],E_TYPE
 cmp r1,r0
 jnz .n
 inc r2
.n:
 ldi r1,ESIZE
 add r4,r1
 dec r6
 jnz .loop
 mov r0,r2
 ret

; The Iron Warden: armor turns the sword; arrows find the gaps. Paces the
; far wall and throws spears.
ai_boss2:
 call boss_common
 le r0,E_VX
 test r0,r0
 jnz .pace
 ldi r0,16
 se r0,E_VX
.pace:
 le r0,E_VX
 ldi r1,0
 call ent_move
 le r0,E_X
 ldi r1,48*16
 cmp r0,r1
 jle .turn
 ldi r1,240*16
 cmp r0,r1
 jl .throw
.turn:
 le r0,E_VX
 neg r0
 se r0,E_VX
 le r0,E_X
 le r1,E_VX
 add r0,r1
 add r0,r1
 se r0,E_X
.throw:
 ldi r1,70
 call boss_tick
 test r0,r0
 jz .done
 ldi r0,ET_SPEAR
 ldi r1,40
 jmp spawn_aimed
.done:
 ret

; Clawmaw: a shell no blade can crack. Only a blast will do.
ai_boss3:
 call boss_common
 le r0,E_VX
 test r0,r0
 jnz .move
 ldi r0,20
 se r0,E_VX
 ldi r0,12
 se r0,E_VY
.move:
 call bounce
 ldi r1,80
 call boss_tick
 test r0,r0
 jz .done
 ldi r0,ET_FIREBALL
 ldi r1,32
 jmp spawn_aimed
.done:
 ret

; The Barrow King: fades out, rises elsewhere, and throws fire.
ai_boss4:
 call boss_common
 ldi r1,150
 call boss_tick
 test r0,r0
 jz .state
 ; fade out and come back somewhere else
 ldi r0,12
 call rand_below
 ldi r1,8
 shl r0,r1
 ldi r1,64*16
 add r0,r1
 se r0,E_X
 ldi r0,6
 call rand_below
 ldi r1,8
 shl r0,r1
 ldi r1,24*16
 add r0,r1
 se r0,E_Y
 ldi r0,30
 se r0,E_AUX
.state:
 le r0,E_AUX
 test r0,r0
 jz .seen
 dec r0
 se r0,E_AUX
 ; hidden while it rises
 ldi r1,4
 and r0,r1
 ldi r1,1
 shl r0,r1
 se r0,E_SFL
 ret
.seen:
 ldi r0,0
 se r0,E_SFL
 le r0,E_TIMER
 ldi r1,60
 cmp r0,r1
 jz .fire
 ldi r1,90
 cmp r0,r1
 jnz .done
.fire:
 ldi r0,ET_FIREBALL
 ldi r1,28
 call spawn_aimed
 ldi r0,ET_FIREBALL
 ldi r1,20
 jmp spawn_aimed
.done:
 ret

; Vorrak the Ashen: only the silver blade can touch him.
ai_boss5:
 call boss_common
 le r0,E_VX
 test r0,r0
 jnz .move
 ldi r0,14
 se r0,E_VX
 ldi r0,10
 se r0,E_VY
.move:
 call bounce
 ; faster as he weakens
 le r0,E_HP
 ldi r1,8
 cmp r0,r1
 jge .slow
 ldi r1,40
 jmp .tick
.slow:
 ldi r1,70
.tick:
 call boss_tick
 test r0,r0
 jz .done
 ldi r0,ET_FIREBALL
 ldi r1,36
 call spawn_aimed
 call rand
 ldi r1,1
 test r0,r1
 jz .done
 ldi r0,ET_BAT
 call count_type
 ldi r1,2
 cmp r0,r1
 jc .done
 call free_spot
 ldi r0,ET_BAT
 ldi r1,0
 jmp spawn_at
.done:
 ret

; Vorrak is gone: the land is free.
vorrak_falls:
 ldi r0,1
 sv r0,WON
 call save_game
 ldi r0,JG_FANFARE&65535
 call play_jingle
 ldi r0,0
 sv r0,HHOLD
 ldi r0,GS_END
 call set_state
 jmp hud_ending
