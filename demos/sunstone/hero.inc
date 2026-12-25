; Wren: walking, the sword, items, getting hurt. Positions are in 1/16 pixel
; with the top-left corner of the 16x16 sprite at HX, HY on the playfield.
.section PRAM
.equ HSPEED,24                ; 1.5 pixels a frame
.equ ATK_LEN,14

hero_reset:
 ldi r0,0
 sv r0,HATK
 sv r0,HKT
 sv r0,HPUSH
 sv r0,HUSE
 ret

do_play:
 lv r0,EDGES
 ldi r1,ED_PAUSE
 test r0,r1
 jz .nopause
 ldi r0,0
 sr r0,MASTER
 call hud_paused
 ldi r0,GS_PAUSE
 jmp set_state
.nopause:
 ldi r1,ED_MENU
 test r0,r1
 jz .nomenu
 jmp open_menu
.nomenu:
 lv r0,MSGT
 test r0,r0
 jz .nomsg
 dec r0
 sv r0,MSGT
.nomsg:
 call hero_update
 lv r0,GSTATE
 ldi r1,GS_PLAY
 cmp r0,r1
 jnz .done
 call ents_update
 ; a room with no monsters left is clear
 lv r0,SPAWNED
 test r0,r0
 jz .life
 lv r0,ALIVE
 test r0,r0
 jnz .life
 lv r0,CLEARDONE
 test r0,r0
 jnz .life
 call room_cleared
.life:
 lv r0,HP
 test r0,r0
 jnz .done
 jmp hero_die
.done:
 ret

hero_update:
 lv r0,HHURT
 test r0,r0
 jz .h
 dec r0
 sv r0,HHURT
.h:
 lv r0,HUSE
 test r0,r0
 jz .u
 dec r0
 sv r0,HUSE
.u:
 ; knocked back: no control until it ends
 lv r0,HKT
 test r0,r0
 jz .control
 dec r0
 sv r0,HKT
 lv r0,HKX
 lv r1,HKY
 call hero_try_move
 jmp hero_edges
.control:
 lv r0,HATK
 test r0,r0
 jz .ready
 inc r0
 sv r0,HATK
 ldi r1,4
 cmp r0,r1
 jnz .noBeam
 call sword_beam
.noBeam:
 lv r0,HATK
 ldi r1,ATK_LEN
 cmp r0,r1
 jnc .busy
 ldi r0,0
 sv r0,HATK
.busy:
 ret
.ready:
 lv r0,EDGES
 ldi r1,ED_A
 test r0,r1
 jz .noA
 lv r1,ITEMS
 ldi r2,ITM_SWORD|ITM_SILVER
 test r1,r2
 jz .noA
 ldi r0,1
 sv r0,HATK
 jmp sfx_sword
.noA:
 lv r0,EDGES
 ldi r1,ED_B
 test r0,r1
 jz .walk
 call use_item
.walk:
 lv r6,HELD
 ldi r0,15
 and r6,r0
 jnz .moving
 ldi r0,0
 sv r0,HPUSH
 ret
.moving:
 ; one axis at a time: keep going the way you face if it is held
 lv r0,HDIR
 ldi r1,2
 cmp r0,r1
 jnc .vert_first
 ldi r1,IN_LEFT|IN_RIGHT
 test r6,r1
 jnz .horiz
 jmp .vert
.vert_first:
 ldi r1,IN_UP|IN_DOWN
 test r6,r1
 jnz .vert
.horiz:
 ldi r0,3
 ldi r1,IN_RIGHT
 test r6,r1
 jnz .go
 ldi r0,2
 jmp .go
.vert:
 ldi r0,0
 ldi r1,IN_DOWN
 test r6,r1
 jnz .go
 ldi r0,1
.go:
 lv r1,HDIR
 cmp r0,r1
 jz .same
 ldi r1,0
 sv r1,HPUSH
.same:
 sv r0,HDIR
 lv r1,FRAME
 ldi r2,5
 and r1,r2
 jnz .noanim
 lv r1,HANIM
 inc r1
 sv r1,HANIM
.noanim:
 call hero_align
 lv r0,HDIR
 call dir_step
 ldi r2,HSPEED
 mul r0,r2
 mul r1,r2
 call hero_try_move
 test r0,r0
 jnz .blocked
 ldi r0,0
 sv r0,HPUSH
 call hero_door
 jmp hero_edges
.blocked:
 ; push against what stopped you
 lv r0,BLOCKX
 lv r1,BLOCKY
 lv r6,BLOCKT
 jmp bump_tile

; Ease toward the 8-pixel grid across the direction of travel, so corridors
; one tile wide are easy to enter.
hero_align:
 lv r0,HDIR
 ldi r1,2
 cmp r0,r1
 jnc .x
 lv r0,HY
 call .snap
 sv r0,HY
 ret
.x:
 lv r0,HX
 call .snap
 sv r0,HX
 ret
.snap:
 mov r1,r0
 ldi r2,127
 and r1,r2
 jz .done
 ldi r2,64
 cmp r1,r2
 jnc .down
 ; round up
 ldi r2,128
 sub r2,r1
 ldi r3,HSPEED
 cmp r2,r3
 jnc .up_small
 mov r2,r3
.up_small:
 add r0,r2
 ret
.down:
 ldi r3,HSPEED
 cmp r1,r3
 jnc .down_small
 mov r1,r3
.down_small:
 sub r0,r1
.done:
 ret

; Move the hero by r0, r1 (1/16 px). Returns r0 = 0 if it moved, 1 if a
; wall stopped it (BLOCKX, BLOCKY, BLOCKT name the tile in the way).
hero_try_move:
 lv r2,HX
 add r2,r0
 lv r3,HY
 add r3,r1
 sv r2,TMP0
 sv r3,TMP1
 ; the feet: x+3..x+12, y+8..y+15
 ldi r4,4
 sar r2,r4
 sar r3,r4
 sv r2,TMP2
 sv r3,TMP3
 ldi r0,3
 add r0,r2
 ldi r1,8
 add r1,r3
 call hero_point
 jnz .blocked
 lv r0,TMP2
 ldi r1,12
 add r0,r1
 lv r1,TMP3
 ldi r2,8
 add r1,r2
 call hero_point
 jnz .blocked
 lv r0,TMP2
 ldi r1,3
 add r0,r1
 lv r1,TMP3
 ldi r2,15
 add r1,r2
 call hero_point
 jnz .blocked
 lv r0,TMP2
 ldi r1,12
 add r0,r1
 lv r1,TMP3
 ldi r2,15
 add r1,r2
 call hero_point
 jnz .blocked
 lv r0,TMP0
 sv r0,HX
 lv r0,TMP1
 sv r0,HY
 ldi r0,0
 ret
.blocked:
 ldi r0,1
 ret

; Is pixel r0, r1 blocked for the hero? Sets Z clear if blocked. Off the
; screen is open: walking there changes screens.
hero_point:
 push r0
 push r1
 call attr_px
 pop r3
 pop r2
 ldi r1,0x8000
 cmp r0,r1
 jz .free
 ldi r1,1
 test r0,r1
 jz .free
 ldi r1,4
 shr r2,r1
 shr r3,r1
 sv r2,BLOCKX
 sv r3,BLOCKY
 sv r6,BLOCKT
 ldi r0,1
 test r0,r0
 ret
.free:
 ldi r0,0
 test r0,r0
 ret

; Walked onto a doorway: go in.
hero_door:
 lv r0,HX
 ldi r1,4
 sar r0,r1
 ldi r1,8
 add r0,r1
 lv r1,HY
 ldi r2,4
 sar r1,r2
 ldi r2,10
 add r1,r2
 push r0
 push r1
 call attr_px
 pop r3
 pop r2
 ldi r1,0x8000
 cmp r0,r1
 jz .no
 ldi r1,16
 test r0,r1
 jz .no
 lv r1,HDIR
 ldi r4,1
 cmp r1,r4
 jnz .no
 ldi r1,4
 shr r2,r1
 shr r3,r1
 mov r0,r2
 mov r1,r3
 jmp take_entrance
.no:
 ret

; Off the edge of the screen: go to the next one, or stay put.
hero_edges:
 lv r0,GSTATE
 ldi r1,GS_PLAY
 cmp r0,r1
 jnz .done
 lv r2,HX
 ldi r3,4
 sar r2,r3
 lv r4,HY
 sar r4,r3
 ldi r0,-1
 ldi r1,0
 test r2,r2
 jl .leave
 ldi r0,1
 ldi r5,304
 cmp r2,r5
 jg .leave
 ldi r0,0
 ldi r1,-1
 test r4,r4
 jl .leave
 ldi r1,1
 ldi r5,160
 cmp r4,r5
 jg .leave
.done:
 ret
.leave:
 call leave_screen
 lv r0,GSTATE
 ldi r1,GS_PLAY
 cmp r0,r1
 jnz .done
 ; nowhere to go: stay on this screen
 lv r0,HX
 ldi r1,0
 test r0,r0
 jge .x1
 sv r1,HX
.x1:
 ldi r1,304*16
 cmp r0,r1
 jle .x2
 sv r1,HX
.x2:
 lv r0,HY
 ldi r1,0
 test r0,r0
 jge .y1
 sv r1,HY
.y1:
 ldi r1,160*16
 cmp r0,r1
 jle .y2
 sv r1,HY
.y2:
 ret

; ------------------------------------------------------------ sword
; The sword's reach for the current attack: r0, r1 = left, top and r2, r3 =
; right, bottom in pixels. Returns r6 = 0 when the blade is not out.
sword_box:
 ldi r6,0
 lv r0,HATK
 ldi r1,3
 cmp r0,r1
 jnc .none
 ldi r1,12
 cmp r0,r1
 jc .none
 ldi r6,1
 lv r4,HX
 ldi r5,4
 sar r4,r5
 lv r5,HY
 ldi r0,4
 sar r5,r0
 lv r0,HDIR
 add r0,r0
 add r0,r0
 add r0,r0
 mov r2,r0
 ldi r3,0
 lpm r0,[r2],sword_reach
 add r0,r4
 lpm r1,[r2],sword_reach+2
 add r1,r5
 push r1
 lpm r1,[r2],sword_reach+4
 lpm r3,[r2],sword_reach+6
 add r3,r5
 mov r2,r1
 add r2,r4
 pop r1
.none:
 ret
; left, top, right, bottom relative to the hero, per direction
sword_reach:
.word 5,14,11,27, 4,-11,10,2, -11,6,1,12, 15,6,27,12

; A full-health swing throws the blade's light.
sword_beam:
 lv r0,HP
 lv r1,HPMAX
 cmp r0,r1
 jnz .done
 ldi r0,ET_BEAM
 call find_type
 test r0,r0
 jnz .done
 ldi r0,ET_BEAM
 jmp spawn_shot
.done:
 ret

; Spawn hero shot type r0 in front of the hero, moving the way they face.
spawn_shot:
 push r0
 lv r0,HDIR
 call dir_step
 ldi r2,12*16
 mul r0,r2
 mul r1,r2
 lv r2,HX
 add r2,r0
 lv r3,HY
 add r3,r1
 pop r0
 lv r1,HDIR
 jmp spawn_at

; ------------------------------------------------------------ items
use_item:
 lv r0,BSEL
 ldi r1,1
 cmp r0,r1
 jnz .bow
 lv r0,BOMBS
 test r0,r0
 jz .done
 ldi r0,ET_BOMB
 call find_type
 test r0,r0
 jnz .done
 lv r0,BOMBS
 dec r0
 sv r0,BOMBS
 call hud_draw
 ldi r0,8
 sv r0,HUSE
 ldi r0,ET_BOMB
 call spawn_shot
 jmp sfx_drop
.bow:
 ldi r1,2
 cmp r0,r1
 jnz .lantern
 ldi r0,ET_ARROW
 call find_type
 test r0,r0
 jnz .done
 ldi r0,8
 sv r0,HUSE
 ldi r0,ET_ARROW
 call spawn_shot
 jmp sfx_bow
.lantern:
 ldi r1,3
 cmp r0,r1
 jnz .potion
 ldi r0,ET_FLAME
 call find_type
 test r0,r0
 jnz .done
 ldi r0,8
 sv r0,HUSE
 ldi r0,ET_FLAME
 call spawn_shot
 jmp sfx_flame
.potion:
 ldi r1,4
 cmp r0,r1
 jnz .done
 lv r0,POTIONS
 test r0,r0
 jz .done
 dec r0
 sv r0,POTIONS
 lv r0,HPMAX
 sv r0,HP
 call hud_draw
 ldi r0,JG_SECRET&65535
 jmp play_jingle
.done:
 ret

; ------------------------------------------------------------ getting hurt
; r0 = damage in half hearts, r1, r2 = where it came from (pixels).
hero_hurt:
 lv r3,HHURT
 test r3,r3
 jnz .done
 lv r3,HP
 sub r3,r0
 jge .alive
 ldi r3,0
.alive:
 sv r3,HP
 ldi r0,60
 sv r0,HHURT
 ; knocked back along the larger difference
 lv r3,HX
 ldi r0,4
 sar r3,r0
 sub r3,r1
 lv r4,HY
 sar r4,r0
 sub r4,r2
 mov r0,r3
 call abs
 mov r5,r0
 mov r0,r4
 call abs
 ldi r1,0
 ldi r2,0
 cmp r5,r0
 jnc .vert
 ldi r1,64
 test r3,r3
 jge .set
 ldi r1,-64
 jmp .set
.vert:
 ldi r2,64
 test r4,r4
 jge .set
 ldi r2,-64
.set:
 sv r1,HKX
 sv r2,HKY
 ldi r0,8
 sv r0,HKT
 ldi r0,0
 sv r0,HATK
 call hud_draw
 jmp sfx_hurt
.done:
 ret

hero_die:
 ldi r0,0
 call play_music
 ldi r0,JG_DEATH&65535
 call play_jingle
 call ents_clear
 ldi r0,GS_DEAD
 jmp set_state

do_dead:
 ; spin, then the choice
 lv r0,STATE_T
 ldi r1,5
 and r0,r1
 jnz .wait
 lv r0,HDIR
 add r0,r0
 mov r4,r0
 ldi r5,0
 ldi r0,spin_next
 add r4,r0
 lpm r0,[r4]
 sv r0,HDIR
.wait:
 lv r0,STATE_T
 ldi r1,90
 cmp r0,r1
 jnc .done
 ldi r0,0
 sv r0,MENUSEL
 call hud_gameover
 ldi r0,GS_OVER
 jmp set_state
.done:
 ret
spin_next:
.word 2,3,1,0

; Game over: continue from the last checkpoint, or save and quit.
do_over:
 lv r0,EDGES
 ldi r1,ED_UP|ED_DOWN
 test r0,r1
 jz .ok
 lv r1,MENUSEL
 ldi r2,1
 xor r1,r2
 sv r1,MENUSEL
 call hud_gameover
 call sfx_tick
 ret
.ok:
 ldi r1,ED_OK|ED_A
 test r0,r1
 jz .done
 lv r0,MENUSEL
 test r0,r0
 jz respawn
 call save_game
 jmp quit_game
.done:
 ret

respawn:
 lv r0,DEATHS
 inc r0
 sv r0,DEATHS
 lv r0,HPMAX
 ldi r1,6
 cmp r0,r1
 jnc .hp
 mov r0,r1
.hp:
 sv r0,HP
 call hud_clear_overlay
 ldi r0,GS_PLAY
 call set_state
 lv r0,RESPAREA
 lv r1,RESPSCR
 lv r2,RESPX
 lv r3,RESPY
 ldi r4,1
 jmp enter_area

; Hold up a treasure. r0 = item id, r1 = text to show after.
hold_item:
 sv r0,HHOLD
 sv r1,HHOLDT
 ldi r0,0
 sv r0,HATK
 ldi r0,GS_HOLD
 jmp set_state

do_hold:
 lv r0,STATE_T
 ldi r1,70
 cmp r0,r1
 jnc .done
 ldi r0,0
 sv r0,HHOLD
 ldi r0,GS_PLAY
 call set_state
 lv r0,HHOLDT
 test r0,r0
 jz .done
 jmp show_dialog
.done:
 ret
