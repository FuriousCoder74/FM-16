; Entities: monsters, shots, effects, treasure and people. Each is a
; 32-byte record in ENTS; r8:r9 points at the one being updated.
.section PRAM
; fields
.equ E_TYPE,0
.equ E_X,2
.equ E_Y,4
.equ E_DIR,6
.equ E_STATE,8
.equ E_TIMER,10
.equ E_HP,12
.equ E_HURT,14
.equ E_VX,16
.equ E_VY,18
.equ E_FRAME,20               ; sprite frame to show
.equ E_SFL,22                 ; sprite flags: 2 flip x, 4 flip y, 8 hidden
.equ E_PAR,24
.equ E_KX,26
.equ E_KY,28
.equ E_AUX,30
; non-monster types (the monsters come from consts.inc)
.equ ET_SEED,10
.equ ET_SPEAR,11
.equ ET_FIREBALL,12
.equ ET_BEAM,13
.equ ET_ARROW,14
.equ ET_BOMB,15
.equ ET_BOOM,16
.equ ET_FLAME,17
.equ ET_PUFF,18
.equ ET_DROP,19
.equ ET_ITEM,25
.equ ET_NPC,26
.equ ET_FIRE,27
.equ ET_KEY,28
.equ NTYPES,29
; type flags
.equ F_ENEMY,1
.equ F_FLY,2
.equ F_BIG,4
.equ F_SHOT,8
.equ F_PICK,16
.equ F_HSHOT,32
.equ F_BLOCK,64               ; a shield facing it stops it
.equ F_NOSWORD,128
.equ F_BOSS,256
.equ F_BOMBONLY,512
.equ F_SILVER,1024
; drops
.equ DR_HEART,0
.equ DR_GEM,1
.equ DR_GEM5,2
.equ DR_BOMBS,3

; Type table, 8 words: behavior, hit points, damage (half hearts), first
; frame, flags, speed (1/16 px a frame), drop chance (of 256), size.
etypes:
.word ai_none,0,0,0,0,0,0,16
.word ai_slime,1,1,FR_SLIME0,F_ENEMY,16,90,16
.word ai_slime,2,1,FR_SLIMEB0,F_ENEMY,24,110,16
.word ai_walker,1,1,FR_BEETLE0,F_ENEMY,12,80,16
.word ai_plant,2,1,FR_PLANT0,F_ENEMY,0,110,16
.word ai_bat,1,1,FR_BAT0,F_ENEMY|F_FLY,16,70,16
.word ai_walker,2,1,FR_SKEL0,F_ENEMY,14,110,16
.word ai_goblin,2,1,FR_GOB_DOWN0,F_ENEMY,14,140,16
.word ai_ghost,3,2,FR_GHOST0,F_ENEMY|F_FLY,8,140,16
.word ai_wisp,2,2,FR_WISP0,F_ENEMY,20,100,16
.word ai_shot,0,1,FR_SEED,F_SHOT|F_BLOCK,40,0,16
.word ai_shot,0,1,FR_SPEAR_V,F_SHOT|F_BLOCK,40,0,16
.word ai_shot,0,2,FR_FIREBALL,F_SHOT|F_FLY,32,0,16
.word ai_hshot,0,1,FR_STEEL_V,F_HSHOT,64,0,16
.word ai_hshot,0,2,FR_ARROW_V,F_HSHOT,64,0,16
.word ai_bomb,0,4,FR_BOMB,F_HSHOT,0,0,16
.word ai_boom,0,4,FR_BOOM0,F_HSHOT,0,0,16
.word ai_flame,0,1,FR_FLAME0,F_HSHOT,32,0,16
.word ai_puff,0,0,FR_PUFF0,0,0,0,16
.word ai_drop,0,0,FR_HEART,F_PICK,0,0,16
.word ai_boss1,10,2,BF_GLOOMGEL0,F_ENEMY|F_BIG|F_BOSS|F_FLY,12,0,32
.word ai_boss2,6,2,BF_WARDEN0,F_ENEMY|F_BIG|F_BOSS|F_FLY|F_NOSWORD,16,0,32
.word ai_boss3,6,2,BF_CLAWMAW0,F_ENEMY|F_BIG|F_BOSS|F_FLY|F_NOSWORD|F_BOMBONLY,24,0,32
.word ai_boss4,10,2,BF_BARROW0,F_ENEMY|F_BIG|F_BOSS|F_FLY,0,0,32
.word ai_boss5,16,2,BF_VORRAK0,F_ENEMY|F_BIG|F_BOSS|F_FLY|F_SILVER,0,0,32
.word ai_item,0,0,FR_WOOD,F_PICK,0,0,16
.word ai_npc,0,0,FR_HERMIT,0,0,0,16
.word ai_fire,0,0,FR_FIRE0,0,0,0,16
.word ai_drop,0,0,FR_KEY,F_PICK,0,0,16

; r0 = word r0 of the current entity's type record. Changes r1.
etype:
 add r0,r0
 push r2
 push r3
 le r2,E_TYPE
 ldi r1,4
 shl r2,r1
 add r2,r0
 ldi r3,0
 lpm r0,[r2],etypes
 pop r3
 pop r2
 ret

ents_clear:
 ldi r4,ENTS&65535
 ldi r5,16
 ldi r1,NENT*ESIZE>>1
 ldi r0,0
.loop:
 st r0,[r4]
 inc r4
 inc r4
 dec r1
 jnz .loop
 ret

; Spawn type r0 with parameter r1 at r2, r3 (1/16 px). Returns r0 = the slot
; address, or 0xFFFF if every slot is taken. Keeps r8.
spawn_at:
 ldi r4,ENTS&65535
 ldi r5,16
 ldi r6,NENT
.find:
 ld r7,[r4],E_TYPE
 test r7,r7
 jz .found
 ldi r7,ESIZE
 add r4,r7
 dec r6
 jnz .find
 ldi r0,0xFFFF
 ret
.found:
 push r8
 mov r8,r4
 push r0
 ldi r6,0
 ldi r7,16
.zero:
 st r6,[r4]
 inc r4
 inc r4
 dec r7
 jnz .zero
 pop r0
 se r0,E_TYPE
 se r2,E_X
 se r3,E_Y
 se r1,E_PAR
 se r1,E_DIR
 ldi r0,1
 call etype
 se r0,E_HP
 ldi r0,3
 call etype
 se r0,E_FRAME
 mov r0,r8
 pop r8
 ret

; r0 = 1 if an entity of type r0 exists.
find_type:
 ldi r4,ENTS&65535
 ldi r5,16
 ldi r6,NENT
.loop:
 ld r1,[r4],E_TYPE
 cmp r1,r0
 jz .yes
 ldi r1,ESIZE
 add r4,r1
 dec r6
 jnz .loop
 ldi r0,0
 ret
.yes:
 ldi r0,1
 ret

; ------------------------------------------------------------ update
ents_update:
 push r8
 push r7
 ldi r0,0
 sv r0,ALIVE
 ldi r8,ENTS&65535
 ldi r9,16
 ldi r7,NENT
.loop:
 le r0,E_TYPE
 test r0,r0
 jz .next
 push r7
 call ent_step
 pop r7
.next:
 ldi r0,ESIZE
 add r8,r0
 dec r7
 jnz .loop
 pop r7
 pop r8
 ret

ent_step:
 ; behavior
 ldi r0,0
 call etype
 mov r4,r0
 ldi r5,0
 callr [r4]
 le r0,E_TYPE
 test r0,r0
 jz .done
 ldi r0,4
 call etype
 mov r6,r0
 ldi r1,F_ENEMY
 test r6,r1
 jz .shot
 lv r0,ALIVE
 inc r0
 sv r0,ALIVE
 call enemy_common
 ret
.shot:
 ldi r1,F_SHOT
 test r6,r1
 jz .pick
 jmp shot_common
.pick:
 ldi r1,F_PICK
 test r6,r1
 jz .done
 call touch_hero
 jz .done
 le r0,E_TYPE
 ldi r1,ET_ITEM
 cmp r0,r1
 jz take_item
 jmp take_drop
.done:
 ret

; Knockback, the sword and touching the hero, for monsters.
enemy_common:
 le r0,E_HURT
 test r0,r0
 jz .sword
 dec r0
 se r0,E_HURT
 ; pushed back for the first frames after a hit
 ldi r1,8
 cmp r0,r1
 jnc .sword
 le r0,E_KX
 le r1,E_KY
 call ent_move
 jmp .touch
.sword:
 call sword_box
 test r6,r6
 jz .touch
 call ent_overlaps
 jz .touch
 ldi r0,4
 call etype
 ldi r1,F_NOSWORD
 test r0,r1
 jnz .clank
 ldi r1,F_SILVER
 test r0,r1
 jz .hit
 lv r1,ITEMS
 ldi r2,ITM_SILVER
 test r1,r2
 jz .clank
.hit:
 lv r0,ITEMS
 ldi r1,ITM_SILVER
 and r0,r1
 ldi r1,4
 shr r0,r1
 inc r0
 lv r1,HX
 ldi r2,4
 sar r1,r2
 lv r2,HY
 ldi r3,4
 sar r2,r3
 call ent_damage
 jmp .touch
.clank:
 le r0,E_HURT
 test r0,r0
 jnz .touch
 ldi r0,12
 se r0,E_HURT
 call sfx_clank
.touch:
 le r0,E_TYPE
 test r0,r0
 jz .done
 call touch_hero
 jz .done
 ldi r0,2
 call etype
 test r0,r0
 jz .done
 le r1,E_X
 ldi r2,4
 sar r1,r2
 le r2,E_Y
 ldi r3,4
 sar r2,r3
 ldi r3,8
 add r1,r3
 add r2,r3
 jmp hero_hurt
.done:
 ret

; Enemy shots: hit the hero unless the shield faces them.
shot_common:
 call touch_hero
 jz .done
 ldi r0,4
 call etype
 ldi r1,F_BLOCK
 test r0,r1
 jz .hurt
 lv r1,HATK
 test r1,r1
 jnz .hurt
 lv r1,HUSE
 test r1,r1
 jnz .hurt
 ; blocked if the hero faces against the shot's travel
 le r0,E_DIR
 lv r1,HDIR
 ldi r2,1
 xor r0,r2
 cmp r0,r1
 jnz .hurt
 call sfx_clank
 jmp ent_remove
.hurt:
 ldi r0,2
 call etype
 le r1,E_X
 ldi r2,4
 sar r1,r2
 le r2,E_Y
 ldi r3,4
 sar r2,r3
 call hero_hurt
 jmp ent_remove
.done:
 ret

ent_remove:
 ldi r0,0
 se r0,E_TYPE
 ret

; Damage the current entity by r0, struck from pixel r1, r2.
ent_damage:
 le r3,E_HURT
 test r3,r3
 jnz .done
 le r3,E_HP
 sub r3,r0
 se r3,E_HP
 ldi r0,16
 se r0,E_HURT
 ; pushed away from the blow, unless it is a boss
 ldi r0,4
 call etype
 ldi r4,F_BOSS
 test r0,r4
 jnz .nopush
 le r3,E_X
 ldi r4,4
 sar r3,r4
 sub r3,r1
 le r4,E_Y
 ldi r5,4
 sar r4,r5
 sub r4,r2
 mov r0,r3
 call abs
 mov r5,r0
 mov r0,r4
 call abs
 ldi r1,0
 ldi r2,0
 cmp r5,r0
 jnc .v
 ldi r1,64
 test r3,r3
 jge .set
 ldi r1,-64
 jmp .set
.v:
 ldi r2,64
 test r4,r4
 jge .set
 ldi r2,-64
.set:
 se r1,E_KX
 se r2,E_KY
.nopush:
 le r0,E_HP
 test r0,r0
 jle ent_die
 jmp sfx_hit
.done:
 ret

; A monster falls: a puff, perhaps something left behind.
ent_die:
 ldi r0,4
 call etype
 ldi r1,F_BOSS
 test r0,r1
 jnz boss_die
 call sfx_kill
 ldi r0,6
 call etype
 mov r6,r0
 ldi r0,ET_PUFF
 se r0,E_TYPE
 ldi r0,0
 se r0,E_TIMER
 se r0,E_HURT
 ; decide the drop now: E_PAR = drop kind + 1, or 0
 call rand
 ldi r1,255
 and r0,r1
 ldi r1,0
 cmp r0,r6
 jc .none
 call rand
 ldi r1,7
 and r0,r1
 ldi r1,DR_GEM+1
 ldi r2,3
 cmp r0,r2
 jnc .set
 ldi r1,DR_HEART+1
 ldi r2,6
 cmp r0,r2
 jnc .set
 ldi r1,DR_GEM5+1
 lv r2,ITEMS
 ldi r3,ITM_BOMBS
 test r2,r3
 jz .set
 ldi r1,DR_BOMBS+1
.set:
.none:
 se r1,E_PAR
 ret

boss_die:
 ldi r0,30
 sv r0,SHAKE
 call sfx_boom
 le r2,E_X
 le r3,E_Y
 ldi r0,8*16
 add r2,r0
 add r3,r0
 push r2
 push r3
 ldi r0,ET_PUFF
 ldi r1,0
 call spawn_at
 pop r3
 pop r2
 ldi r0,ET_PUFF
 ldi r1,0
 ldi r4,16*16
 add r2,r4
 call spawn_at
 call ent_remove
 ldi r0,0
 sv r0,SPAWNED
 ldi r0,0
 call play_music
 lv r0,ANUM
 ldi r1,5
 cmp r0,r1
 jz vorrak_falls
 lv r0,AREA
 ldi r1,MU_DUNGEON
 jmp room_cleared

; Does the current entity overlap box r0, r1 .. r2, r3 (pixels)? Z clear if so.
ent_overlaps:
 push r0
 push r1
 push r2
 push r3
 call ent_box
 ; r4, r5 = entity left, top; r6, r7 = right, bottom
 pop r3
 pop r2
 pop r1
 pop r0
 cmp r2,r4
 jl .no
 cmp r6,r0
 jl .no
 cmp r3,r5
 jl .no
 cmp r7,r1
 jl .no
 ldi r0,1
 test r0,r0
 ret
.no:
 ldi r0,0
 test r0,r0
 ret

; r4, r5, r6, r7 = the current entity's hit box in pixels.
ent_box:
 le r4,E_X
 ldi r0,4
 sar r4,r0
 le r5,E_Y
 sar r5,r0
 ldi r0,7
 call etype
 ldi r1,2
 add r4,r1
 add r5,r1
 mov r6,r4
 mov r7,r5
 sub r0,r1
 sub r0,r1
 dec r0
 add r6,r0
 add r7,r0
 ret

; Is the current entity touching the hero? Z clear if so.
touch_hero:
 lv r0,HX
 ldi r1,4
 sar r0,r1
 lv r1,HY
 ldi r2,4
 sar r1,r2
 ldi r2,3
 add r0,r2
 add r1,r2
 mov r2,r0
 mov r3,r1
 ldi r4,9
 add r2,r4
 ldi r4,11
 add r3,r4
 push r7
 call ent_overlaps
 pop r7
 ret

; Hero shot r8 strikes every monster it overlaps. r0 = damage, r1 = kind
; (0 sword-like, 1 arrow, 2 bomb). Returns r0 = how many it hit.
hit_enemies:
 push r7
 sv r0,TMP2
 sv r1,TMP3
 ldi r0,0
 sv r0,HITS
 call ent_box
 sv r4,BOXL
 sv r5,BOXT
 sv r6,BOXR
 sv r7,BOXB
 sv r8,SHOTP
 push r8
 ldi r8,ENTS&65535
 ldi r7,NENT
.loop:
 le r0,E_TYPE
 test r0,r0
 jz .next
 lv r1,SHOTP
 cmp r1,r8
 jz .next
 ldi r0,4
 call etype
 mov r6,r0
 ldi r1,F_ENEMY
 test r6,r1
 jz .next
 lv r0,BOXL
 lv r1,BOXT
 lv r2,BOXR
 lv r3,BOXB
 push r7
 push r6
 call ent_overlaps
 pop r6
 pop r7
 jz .next
 ; what this monster minds
 lv r0,TMP3
 ldi r1,F_BOMBONLY
 test r6,r1
 jz .notbombonly
 ldi r1,2
 cmp r0,r1
 jnz .clank
.notbombonly:
 ldi r1,F_SILVER
 test r6,r1
 jz .sword_ok
 test r0,r0
 jnz .clank
 lv r1,ITEMS
 ldi r2,ITM_SILVER
 test r1,r2
 jz .clank
.sword_ok:
 test r0,r0
 jnz .damage
 ldi r1,F_NOSWORD
 test r6,r1
 jnz .clank
.damage:
 lv r0,HITS
 inc r0
 sv r0,HITS
 push r7
 lv r4,SHOTP
 ldi r5,16
 ld r1,[r4],E_X
 ldi r2,4
 sar r1,r2
 ld r2,[r4],E_Y
 ldi r3,4
 sar r2,r3
 lv r0,TMP2
 call ent_damage
 pop r7
 jmp .next
.clank:
 lv r0,HITS
 inc r0
 sv r0,HITS
 le r0,E_HURT
 test r0,r0
 jnz .next
 ldi r0,12
 se r0,E_HURT
 push r7
 call sfx_clank
 pop r7
.next:
 ldi r0,ESIZE
 add r8,r0
 dec r7
 jnz .loop
 pop r8
 pop r7
 lv r0,HITS
 ret

; Move the current entity by r0, r1 (1/16 px). Walls stop it unless it
; flies. Returns r0 = 1 if it was stopped.
ent_move:
 le r2,E_X
 add r2,r0
 le r3,E_Y
 add r3,r1
 sv r2,TMP0
 sv r3,TMP1
 ldi r0,4
 call etype
 ldi r1,F_FLY
 test r0,r1
 jnz .ok
 ldi r1,F_BIG
 test r0,r1
 jnz .big
 lv r0,TMP0
 lv r1,TMP1
 ldi r2,2
 ldi r3,13
 call ent_area_free
 jnz .blocked
 jmp .ok
.big:
 lv r0,TMP0
 lv r1,TMP1
 ldi r2,2
 ldi r3,29
 call ent_area_free
 jnz .blocked
.ok:
 ; keep inside the playfield
 lv r2,TMP0
 lv r3,TMP1
 test r2,r2
 jl .blocked
 test r3,r3
 jl .blocked
 ldi r0,7
 call etype
 ldi r1,320
 sub r1,r0
 ldi r4,4
 shl r1,r4
 cmp r2,r1
 jg .blocked
 ldi r1,176
 sub r1,r0
 shl r1,r4
 cmp r3,r1
 jg .blocked
 se r2,E_X
 se r3,E_Y
 ldi r0,0
 ret
.blocked:
 ldi r0,1
 ret

; Is the box from r0+r2 to r0+r3 (and the same in y, r1) clear of walls?
; r0, r1 in 1/16 px. Z set if clear.
ent_area_free:
 ldi r4,4
 sar r0,r4
 sar r1,r4
 sv r0,BOXL
 sv r1,BOXT
 sv r2,BOXR
 sv r3,BOXB
 lv r0,BOXL
 add r0,r2
 lv r1,BOXT
 add r1,r2
 call ent_wall
 jnz .done
 lv r0,BOXL
 lv r2,BOXB
 add r0,r2
 lv r1,BOXT
 lv r2,BOXR
 add r1,r2
 call ent_wall
 jnz .done
 lv r0,BOXL
 lv r2,BOXR
 add r0,r2
 lv r1,BOXT
 lv r2,BOXB
 add r1,r2
 call ent_wall
 jnz .done
 lv r0,BOXL
 lv r2,BOXB
 add r0,r2
 lv r1,BOXT
 add r1,r2
 call ent_wall
.done:
 ret

; Z clear if pixel r0, r1 is a wall (or off screen) for monsters.
ent_wall:
 call attr_px
 ldi r1,0x8000
 cmp r0,r1
 jz .wall
 ldi r1,1|16
 test r0,r1
 ret
.wall:
 ldi r0,1
 test r0,r0
 ret

; ------------------------------------------------------------ pickups
take_drop:
 le r0,E_TYPE
 ldi r1,ET_KEY
 cmp r0,r1
 jnz .drop
 lv r0,NKEYS
 inc r0
 sv r0,NKEYS
 call room_flags
 ldi r1,2
 or r0,r1
 call set_room_flags
 jmp .done
.drop:
 le r0,E_PAR
 test r0,r0
 jnz .gem
 lv r0,HP
 inc r0
 inc r0
 lv r1,HPMAX
 cmp r0,r1
 jnc .hp
 mov r0,r1
.hp:
 sv r0,HP
 jmp .done
.gem:
 ldi r1,DR_GEM
 cmp r0,r1
 jnz .gem5
 ldi r1,1
 jmp .addgems
.gem5:
 ldi r1,DR_GEM5
 cmp r0,r1
 jnz .bombs
 ldi r1,5
.addgems:
 lv r0,GEMS
 add r0,r1
 ldi r1,999
 cmp r0,r1
 jnc .g
 mov r0,r1
.g:
 sv r0,GEMS
 jmp .done
.bombs:
 lv r0,BOMBS
 ldi r1,4
 add r0,r1
 ldi r1,12
 cmp r0,r1
 jnc .b
 mov r0,r1
.b:
 sv r0,BOMBS
.done:
 call ent_remove
 call hud_draw
 jmp sfx_pickup

; Treasure: E_PAR is the item; with 128 set it is for sale.
take_item:
 le r6,E_PAR
 ldi r0,128
 test r6,r0
 jz .free
 ; for sale: potions 40 gems, bombs 20 (and only with a bomb bag)
 lv r0,MSGT
 test r0,r0
 jnz .r
 ldi r0,127
 and r6,r0
 ldi r1,40
 ldi r0,IT_BOMBS
 cmp r6,r0
 jnz .price
 lv r0,ITEMS
 ldi r2,ITM_BOMBS
 test r0,r2
 jz .cant
 ldi r1,20
.price:
 lv r0,GEMS
 cmp r0,r1
 jnc .cant
 sub r0,r1
 sv r0,GEMS
 ldi r0,IT_BOMBS
 cmp r6,r0
 jnz .potion
 lv r0,BOMBS
 ldi r1,4
 add r0,r1
 ldi r1,12
 cmp r0,r1
 jnc .bset
 mov r0,r1
.bset:
 sv r0,BOMBS
 jmp .sold
.potion:
 lv r0,POTIONS
 inc r0
 ldi r1,3
 cmp r0,r1
 jnc .pset
 mov r0,r1
.pset:
 sv r0,POTIONS
 lv r0,BSEL
 test r0,r0
 jnz .sold
 ldi r0,4
 sv r0,BSEL
.sold:
 ldi r0,50
 sv r0,MSGT
 call hud_draw
 call sfx_pickup
 ; the shelf restocks: move the hero back so they can buy again
 lv r0,HY
 ldi r1,12*16
 add r0,r1
 sv r0,HY
 ret
.cant:
 lv r0,MSGT
 test r0,r0
 jnz .r
 ldi r0,90
 sv r0,MSGT
 lv r0,HY
 ldi r1,8*16
 add r0,r1
 sv r0,HY
 ldi r0,t_nogems&65535
 jmp show_dialog
.r:
 ret
.free:
 call ent_remove
 call room_flags
 ldi r1,4
 ldi r2,IT_SHARD
 cmp r6,r2
 jnz .flag
 ldi r1,2
.flag:
 or r0,r1
 call set_room_flags
 mov r0,r6
 ldi r1,IT_SWORD
 cmp r0,r1
 jnz .bombs
 lv r0,ITEMS
 ldi r1,ITM_SWORD
 or r0,r1
 sv r0,ITEMS
 ldi r1,t_gotsword&65535
 jmp .hold
.bombs:
 ldi r1,IT_BOMBS
 cmp r0,r1
 jnz .bow
 lv r0,ITEMS
 ldi r1,ITM_BOMBS
 or r0,r1
 sv r0,ITEMS
 ldi r0,8
 sv r0,BOMBS
 ldi r0,1
 sv r0,BSEL
 ldi r1,t_gotbombs&65535
 jmp .hold
.bow:
 ldi r1,IT_BOW
 cmp r0,r1
 jnz .lantern
 lv r0,ITEMS
 ldi r1,ITM_BOW
 or r0,r1
 sv r0,ITEMS
 ldi r0,2
 sv r0,BSEL
 ldi r1,t_gotbow&65535
 jmp .hold
.lantern:
 ldi r1,IT_LANTERN
 cmp r0,r1
 jnz .silver
 lv r0,ITEMS
 ldi r1,ITM_LANTERN
 or r0,r1
 sv r0,ITEMS
 ldi r0,3
 sv r0,BSEL
 ldi r1,t_gotlantern&65535
 jmp .hold
.silver:
 ldi r1,IT_SILVER
 cmp r0,r1
 jnz .heart
 lv r0,ITEMS
 ldi r1,ITM_SILVER
 or r0,r1
 sv r0,ITEMS
 ldi r1,t_gotsilver&65535
 jmp .hold
.heart:
 ldi r1,IT_HEART
 cmp r0,r1
 jnz .shard
 lv r0,HPMAX
 inc r0
 inc r0
 ldi r1,20
 cmp r0,r1
 jnc .hm
 mov r0,r1
.hm:
 sv r0,HPMAX
 sv r0,HP
 ldi r1,t_gotheart&65535
 jmp .hold
.shard:
 lv r0,SHARDS
 inc r0
 sv r0,SHARDS
 ldi r0,JG_SHARD&65535
 call play_jingle
 mov r0,r6
 ldi r1,t_gotshard&65535
 call hold_item
 jmp .save
.hold:
 push r1
 ldi r0,JG_ITEM&65535
 call play_jingle
 pop r1
 mov r0,r6
 call hold_item
.save:
 call hud_draw
 jmp save_game

; ------------------------------------------------------------ sprites
; Write this frame's sprite records: monsters and the rest, then the hero
; and the sword on top.
build_sprites:
 push r8
 push r7
 ldi r6,DESCSTG
 sv r6,SPRP
 ldi r0,0
 sv r0,SPRCNT
 lv r0,GSTATE
 ldi r1,GS_TITLE
 cmp r0,r1
 jz .done
 ldi r1,GS_END
 cmp r0,r1
 jz .done
 ldi r8,ENTS&65535
 ldi r9,16
 ldi r7,NENT
.loop:
 le r0,E_TYPE
 test r0,r0
 jz .next
 le r0,E_SFL
 ldi r1,8
 test r0,r1
 jnz .next
 ; monsters flash while hurt
 le r0,E_HURT
 ldi r1,2
 and r0,r1
 jnz .next
 ldi r0,4
 call etype
 le r1,E_X
 ldi r2,4
 sar r1,r2
 le r2,E_Y
 ldi r3,4
 sar r2,r3
 le r3,E_FRAME
 le r4,E_SFL
 ldi r5,6
 and r4,r5
 ldi r5,F_BIG
 test r0,r5
 jz .small
 call put_boss_sprite
 jmp .next
.small:
 call put_sprite
.next:
 ldi r0,ESIZE
 add r8,r0
 dec r7
 jnz .loop
 call hero_sprites
.done:
 pop r7
 pop r8
 ret

; One 16x16 sprite: r1, r2 = playfield position, r3 = frame, r4 = flips.
put_sprite:
 lv r0,SPRCNT
 ldi r5,NSPR
 cmp r0,r5
 jc .full
 inc r0
 sv r0,SPRCNT
 lv r6,SPRP
 ldi r5,STGH
 push r4
 mov r4,r6
 pop r0
 ldi r6,0x0129
 or r0,r6
 st r0,[r4]
 st r1,[r4],2
 ldi r0,PFY
 add r2,r0
 st r2,[r4],4
 ldi r0,8
 shl r3,r0
 st r3,[r4],6
 ldi r0,SPR_HI
 st r0,[r4],8
 ldi r0,0
 st r0,[r4],10
 ldi r0,16
 add r4,r0
 sv r4,SPRP
.full:
 ret

; One 32x32 boss sprite: as put_sprite, with a boss frame.
put_boss_sprite:
 lv r0,SPRCNT
 ldi r5,NSPR
 cmp r0,r5
 jc .full
 inc r0
 sv r0,SPRCNT
 lv r6,SPRP
 ldi r5,STGH
 push r4
 mov r4,r6
 pop r0
 ldi r6,0x0151
 or r0,r6
 st r0,[r4]
 st r1,[r4],2
 ldi r0,PFY
 add r2,r0
 st r2,[r4],4
 ldi r0,10
 shl r3,r0
 st r3,[r4],6
 ldi r0,BOSS_HI
 st r0,[r4],8
 ldi r0,0
 st r0,[r4],10
 ldi r0,16
 add r4,r0
 sv r4,SPRP
.full:
 ret

hero_sprites:
 lv r0,GSTATE
 ldi r1,GS_MENU
 cmp r0,r1
 jz .done
 lv r0,HHURT
 test r0,r0
 jz .show
 lv r0,FRAME
 ldi r1,2
 test r0,r1
 jnz .done
.show:
 lv r1,HX
 ldi r0,4
 sar r1,r0
 lv r2,HY
 sar r2,r0
 sv r1,TMP0
 sv r2,TMP1
 lv r0,GSTATE
 ldi r3,GS_HOLD
 cmp r0,r3
 jnz .pose
 ; holding a treasure overhead
 ldi r3,FR_WREN_HOLD
 ldi r4,0
 call put_sprite
 lv r0,HHOLD
 call item_frame
 mov r3,r0
 lv r1,TMP0
 lv r2,TMP1
 ldi r0,14
 sub r2,r0
 ldi r4,0
 jmp put_sprite
.pose:
 lv r0,HDIR
 add r0,r0
 mov r4,r0
 ldi r5,0
 lv r0,HATK
 lv r1,HUSE
 or r0,r1
 jz .walk
 ldi r0,atk_frames
 add r4,r0
 lpm r3,[r4]
 jmp .flip
.walk:
 add r4,r4
 lv r0,HANIM
 ldi r1,1
 and r0,r1
 add r0,r0
 add r4,r0
 ldi r0,walk_frames
 add r4,r0
 lpm r3,[r4]
.flip:
 ldi r4,0
 lv r0,HDIR
 ldi r6,2
 cmp r0,r6
 jnz .noflip
 ldi r4,2
.noflip:
 lv r1,TMP0
 lv r2,TMP1
 call put_sprite
 ; the blade
 call sword_box
 test r6,r6
 jz .done
 lv r0,HDIR
 ldi r1,3
 shl r0,r1
 ldi r6,blade_place
 add r6,r0
 ldi r7,0
 lpm r1,[r6]
 lpm r2,[r6],2
 lpm r3,[r6],4
 lpm r4,[r6],6
 lv r0,TMP0
 add r1,r0
 lv r0,TMP1
 add r2,r0
 ; the steel blade with the silver sword's light, wood before that
 lv r0,ITEMS
 ldi r5,ITM_SILVER
 test r0,r5
 jz .wood
 ldi r0,FR_SILVER_V-FR_WOOD_V
 add r3,r0
 jmp .put
.wood:
 lv r0,ITEMS
 ldi r5,ITM_SWORD
 test r0,r5
 jnz .put
.put:
 jmp put_sprite
.done:
 ret
; frames: down, up, left, right
atk_frames:
.word FR_WREN_ATK_DOWN,FR_WREN_ATK_UP,FR_WREN_ATK_SIDE,FR_WREN_ATK_SIDE
walk_frames:
.word FR_WREN_DOWN0,FR_WREN_DOWN1,FR_WREN_UP0,FR_WREN_UP1,FR_WREN_SIDE0,FR_WREN_SIDE1,FR_WREN_SIDE0,FR_WREN_SIDE1
; blade sprite: x, y relative to the hero, frame, flips
blade_place:
.word 1,10,FR_WOOD_V,4, 2,-11,FR_WOOD_V,0, -11,3,FR_WOOD_H,2, 11,3,FR_WOOD_H,0

; r0 = item id. Returns r0 = its sprite frame.
item_frame:
 add r0,r0
 mov r2,r0
 ldi r3,0
 lpm r0,[r2],item_frames
 ret
item_frames:
.word FR_GEM,FR_WOOD,FR_BOMBS,FR_BOW,FR_LANTERN,FR_SILVER,FR_CONTAINER,FR_POTION,FR_KEY,FR_SHARD
