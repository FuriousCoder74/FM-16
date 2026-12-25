; Areas, screens and tiles: loading an area, the camera, scrolling between
; screens, entrances and exits, room events, doors, secrets and puzzles.
.section PRAM

; ------------------------------------------------------------ areas
; Enter area r0 at screen r1 with the hero at pixel r2, r3 facing r4.
enter_area:
 sv r0,AREA
 sv r4,HDIR
 push r1
 push r2
 push r3
 ldi r1,5
 shl r0,r1
 mov r6,r0
 ldi r7,16
 ; AREAS record: offset w h sw sh tileset_lo tileset_hi kind music name sx sy num scrbase
 mov r4,r6
 ldi r5,16
 ld r0,[r4],AREAS-DRAM
 ldi r1,WORLD_LO
 add r0,r1
 sv r0,AMAPLO
 ld r0,[r4],AREAS-DRAM+2
 sv r0,AREAW
 ld r0,[r4],AREAS-DRAM+4
 sv r0,AREAH
 ld r0,[r4],AREAS-DRAM+6
 sv r0,AREASW
 ld r0,[r4],AREAS-DRAM+8
 sv r0,AREASH
 ld r0,[r4],AREAS-DRAM+14
 sv r0,AKIND
 ld r0,[r4],AREAS-DRAM+24
 sv r0,ANUM
 ld r0,[r4],AREAS-DRAM+26
 sv r0,ASCRINFO
 ld r0,[r4],AREAS-DRAM+16
 push r0
 ; map 0 descriptor: tile art and size
 ld r0,[r4],AREAS-DRAM+10
 ld r1,[r4],AREAS-DRAM+12
 ldi r4,TILESTG
 ldi r5,STGH
 st r0,[r4],10
 st r1,[r4],12
 lv r0,AREAW
 lv r1,AREAH
 ldi r2,8
 shl r1,r2
 or r0,r1
 st r0,[r4],14
 ; attribute table
 lv r0,AKIND
 ldi r1,ATTR_OW&65535
 ldi r2,1
 cmp r0,r2
 jnz .attr
 ldi r1,ATTR_DG&65535
.attr:
 sv r1,ATTRP
 call expand_area
 pop r0
 call play_music
 pop r3
 pop r2
 pop r1
 mov r0,r1
 push r2
 push r3
 call set_screen
 pop r3
 pop r2
 ldi r0,4
 shl r2,r0
 shl r3,r0
 sv r2,HX
 sv r3,HY
 call hero_reset
 call ents_clear
 call hud_draw
 jmp room_enter

; Copy the area's tile map into VRAM as tilemap entries. Shutters open.
expand_area:
 lv r2,AMAPLO
 ldi r3,16
 ldi r4,EXPBUF
 ldi r5,STGH
 lv r6,AREAW
 lv r0,AREAH
 mul r6,r0
 push r6
 lv r1,AKIND
.loop:
 ldb r0,[r2]
 ldi r3,1
 cmp r1,r3
 jnz .store
 ldi r3,DG_N_SHUT_L
 cmp r0,r3
 jnc .store
 ldi r3,DG_E_SHUT+1
 cmp r0,r3
 jc .store
 ldi r3,22
 add r0,r3
 ldi r3,16
 stb r0,[r2]
.store:
 ldi r3,16
 st r0,[r4]
 ldi r0,0
 st r0,[r4],2
 inc r2
 ldi r0,4
 add r4,r0
 dec r6
 jnz .loop
 pop r4
 ldi r0,2
 shl r4,r0
 ldi r0,EXPBUF
 ldi r1,STGH
 ldi r2,AREAMAP
 ldi r3,VHI
 jmp dma2

; Make screen r0 of the current area the one on view.
set_screen:
 sv r0,SCRIDX
 lv r1,AREASW
 mov r2,r0
 div r2,r1
 sv r2,SCRY
 mov r3,r2
 mul r3,r1
 sub r0,r3
 sv r0,SCRX
 ldi r1,320
 mov r3,r0
 mul r3,r1
 sv r3,BGX
 ldi r1,176
 mov r3,r2
 mul r3,r1
 sv r3,BGY
 ; SCRBASE = SCRY*11*AREAW + SCRX*20
 lv r1,AREAW
 ldi r3,11
 mul r2,r3
 mul r2,r1
 ldi r3,20
 mul r0,r3
 add r0,r2
 sv r0,SCRBASE
 ; screen info record
 lv r0,ASCRINFO
 lv r1,SCRIDX
 add r0,r1
 ldi r1,3
 shl r0,r1
 sv r0,SCRREC
 ret

; r0 = word r0 of the current screen's info record (0..3)
scr_word:
 add r0,r0
 lv r1,SCRREC
 add r0,r1
 ldi r1,16
 ld r0,[r0],SCRINFO-DRAM
 ret

; Does screen r0 (an index) of this area exist? Returns r0 nonzero if so.
screen_exists:
 lv r1,ASCRINFO
 add r0,r1
 ldi r1,3
 shl r0,r1
 ldi r1,16
 ld r0,[r0],SCRINFO-DRAM+6
 ldi r1,8
 shr r0,r1
 ret

; ------------------------------------------------------------ tiles
; r0 = tile x, r1 = tile y on this screen. Returns r0 = tile id,
; r4 = map offset in the area. Changes r1-r5.
tile_at:
 lv r2,AREAW
 mul r1,r2
 add r0,r1
 lv r1,SCRBASE
 add r0,r1
 mov r4,r0
 lv r2,AMAPLO
 add r2,r0
 ldi r3,16
 ldb r0,[r2]
 ret

; r0 = tile id. Returns r0 = its attribute bits. Changes r1.
tile_attr:
 lv r1,ATTRP
 add r0,r1
 ldi r1,16
 ldb r0,[r0]
 ret

; r0, r1 = pixel x, y on the playfield. Returns r0 = attribute bits there,
; 0x8000 off the screen, and r6 = tile id. Changes r1-r5.
attr_px:
 test r0,r0
 jl .off
 test r1,r1
 jl .off
 ldi r2,320
 cmp r0,r2
 jc .off
 ldi r2,176
 cmp r1,r2
 jc .off
 ldi r2,4
 shr r0,r2
 shr r1,r2
 call tile_at
 mov r6,r0
 jmp tile_attr
.off:
 ldi r0,0x8000
 ldi r6,0
 ret

; Set the tile at map offset r4 of the area to r2, in DRAM and in VRAM.
; Changes r0-r5.
set_tile_off:
 lv r0,AMAPLO
 add r0,r4
 ldi r1,16
 stb r2,[r0]
 push r4
 ldi r0,MISCSTG
 mov r1,r2
 ldi r2,0
 ldi r4,MISCSTG
 ldi r5,STGH
 st r1,[r4]
 st r2,[r4],2
 pop r2
 ldi r0,2
 shl r2,r0
 ldi r0,AREAMAP
 add r2,r0
 ldi r0,MISCSTG
 ldi r1,STGH
 ldi r3,VHI
 ldi r4,4
 jmp dma2

; Set the tile at screen tile r0, r1 to r2.
set_tile:
 push r2
 call tile_at
 pop r2
 jmp set_tile_off

; r0 = map offset of the screen's tile r0, r1. Changes r1, r2.
tile_off:
 lv r2,AREAW
 mul r1,r2
 add r0,r1
 lv r1,SCRBASE
 add r0,r1
 ret

; ------------------------------------------------------------ screen changes
; Called when the hero walks off the screen. r0 = dx, r1 = dy.
leave_screen:
 sv r0,TMP0
 sv r1,TMP1
 lv r2,AKIND
 ldi r3,2
 cmp r2,r3
 jz leave_area
 ldi r3,1
 cmp r2,r3
 jnz .move
 ; the dungeon's first room: walking out of the south door leaves
 test r1,r1
 jle .move
 call start_room_idx
 lv r2,SCRIDX
 cmp r2,r0
 jz leave_area
.move:
 lv r0,TMP0
 lv r1,TMP1
 lv r2,SCRX
 add r2,r0
 lv r3,SCRY
 add r3,r1
 test r2,r2
 jl .no
 test r3,r3
 jl .no
 lv r4,AREASW
 cmp r2,r4
 jc .no
 lv r5,AREASH
 cmp r3,r5
 jc .no
 mul r3,r4
 add r3,r2
 sv r3,TMP2
 mov r0,r3
 call screen_exists
 test r0,r0
 jz .no
 lv r0,TMP0
 lv r1,TMP1
 lv r3,TMP2
 jmp start_scroll
.no:
 ret

; r0 = the area's first screen index (from the area record).
start_room_idx:
 lv r0,AREA
 ldi r1,5
 shl r0,r1
 ldi r1,16
 ld r3,[r0],AREAS-DRAM+20
 ld r4,[r0],AREAS-DRAM+22
 ld r0,[r0],AREAS-DRAM+6
 mul r4,r0
 add r4,r3
 mov r0,r4
 ret

; Scroll to the neighbor screen r3 in direction r0 (dx), r1 (dy).
start_scroll:
 sv r0,SCROLLDX
 sv r1,SCROLLDY
 sv r3,NEXTSCR
 call ents_clear
 lv r0,SCROLLDX
 lv r1,SCROLLDY
 ldi r2,40
 test r0,r0
 jnz .n
 ldi r2,44
.n:
 sv r2,SCROLLN
 ; the hero walks from where they are to the far edge of the new screen
 lv r2,HX
 sv r2,SCROLLX0
 lv r2,HY
 sv r2,SCROLLY0
 lv r2,HX
 lv r3,HY
 test r0,r0
 jz .v
 ldi r2,2*16
 test r0,r0
 jg .h
 ldi r2,302*16
.h:
 jmp .set
.v:
 ldi r3,2*16
 test r1,r1
 jg .set
 ldi r3,158*16
.set:
 sv r2,SCROLLX1
 sv r3,SCROLLY1
 ldi r0,GS_SCROLL
 jmp set_state

do_scroll:
 lv r0,SCROLLDX
 ldi r1,3
 shl r0,r1
 lv r1,BGX
 add r1,r0
 sv r1,BGX
 lv r0,SCROLLDY
 ldi r1,2
 shl r0,r1
 lv r1,BGY
 add r1,r0
 sv r1,BGY
 ; hero position: interpolate between start and end on the screen,
 ; minus the distance the camera has moved
 lv r6,STATE_T
 lv r7,SCROLLN
 lv r0,SCROLLX1
 lv r1,SCROLLX0
 sub r0,r1
 ldi r2,4
 sar r0,r2
 mul r0,r6
 div.s r0,r7
 shl r0,r2
 add r0,r1
 sv r0,HX
 lv r0,SCROLLY1
 lv r1,SCROLLY0
 sub r0,r1
 ldi r2,4
 sar r0,r2
 mul r0,r6
 div.s r0,r7
 shl r0,r2
 add r0,r1
 sv r0,HY
 lv r0,FRAME
 ldi r1,7
 and r0,r1
 jnz .anim
 lv r0,HANIM
 inc r0
 sv r0,HANIM
.anim:
 cmp r6,r7
 jc .done
 ldi r7,16
 ret
.done:
 ldi r7,16
 lv r0,NEXTSCR
 call set_screen
 lv r0,SCROLLX1
 sv r0,HX
 lv r0,SCROLLY1
 sv r0,HY
 ldi r0,GS_PLAY
 call set_state
 call hud_draw
 jmp room_enter

; Go through an entrance at screen tile r0, r1 of the current area.
take_entrance:
 mov r6,r0
 mov r7,r1
 ldi r4,0
.find:
 mov r2,r4
 ldi r3,16
 ld r0,[r2],ENTRANCES-DRAM
 ldi r1,0xFFFF
 cmp r0,r1
 jz .none
 lv r1,AREA
 cmp r0,r1
 jnz .next
 ld r0,[r2],ENTRANCES-DRAM+2
 lv r1,SCRIDX
 cmp r0,r1
 jnz .next
 ld r0,[r2],ENTRANCES-DRAM+4
 cmp r0,r6
 jnz .next
 ld r0,[r2],ENTRANCES-DRAM+6
 cmp r0,r7
 jnz .next
 ld r0,[r2],ENTRANCES-DRAM+8
 ; remember the way back
 lv r1,SCRIDX
 sv r1,RETSCR
 sv r6,RETX
 sv r7,RETY
 ldi r7,16
 push r0
 call sfx_stairs
 pop r0
 sv r0,NEXTAREA
 ; arrive in the area's first screen, at the bottom middle
 ldi r1,5
 shl r0,r1
 ldi r1,16
 ld r2,[r0],AREAS-DRAM+20
 ld r3,[r0],AREAS-DRAM+22
 ld r4,[r0],AREAS-DRAM+6
 mul r3,r4
 add r3,r2
 sv r3,NEXTSCR
 ldi r0,152
 sv r0,NEXTX
 ldi r0,140
 sv r0,NEXTY
 ldi r0,1
 sv r0,NEXTDIR
 ; dungeons are a checkpoint
 lv r0,NEXTAREA
 ldi r1,6
 cmp r0,r1
 jc .fade
 sv r0,RESPAREA
 lv r0,NEXTSCR
 sv r0,RESPSCR
 ldi r0,152
 sv r0,RESPX
 ldi r0,140
 sv r0,RESPY
.fade:
 ldi r0,GS_FADE
 jmp set_state
.next:
 ldi r0,12
 add r4,r0
 jmp .find
.none:
 ldi r7,16
 ret

; Leave a cave or a dungeon for the overworld, below the door you came in by.
leave_area:
 ldi r0,0
 sv r0,NEXTAREA
 lv r0,RETSCR
 sv r0,NEXTSCR
 lv r0,RETX
 ldi r1,4
 shl r0,r1
 sv r0,NEXTX
 lv r0,RETY
 inc r0
 ldi r1,4
 shl r0,r1
 inc r0
 inc r0
 sv r0,NEXTY
 ldi r0,0
 sv r0,NEXTDIR
 ldi r0,GS_FADE
 jmp set_state

do_fade:
 lv r0,STATE_T
 ldi r1,1
 cmp r0,r1
 jnz .t2
 call hud_blackout
 ret
.t2:
 ldi r1,3
 cmp r0,r1
 jnz .t3
 lv r0,NEXTAREA
 lv r1,NEXTSCR
 lv r2,NEXTX
 lv r3,NEXTY
 lv r4,NEXTDIR
 call enter_area
 ldi r0,GS_FADE
 sv r0,GSTATE
 ldi r0,3
 sv r0,STATE_T
 ret
.t3:
 ldi r1,12
 cmp r0,r1
 jnz .done
 call hud_clear_overlay
 call autosave_point
 lv r0,GSTATE
 ldi r1,GS_FADE
 cmp r0,r1
 jnz .done
 ldi r0,GS_PLAY
 call set_state
 jmp cave_greeting
.done:
 ret

; ------------------------------------------------------------ rooms
; Fill the screen just arrived on: monsters, items, people.
room_enter:
 ldi r0,0
 sv r0,SPAWNED
 sv r0,ALIVE
 sv r0,CLEARDONE
 call room_flags
 ldi r1,8
 or r0,r1
 call set_room_flags
 ldi r0,2
 call scr_word
 mov r1,r0
 ldi r2,255
 and r0,r2
 sv r0,ROOMSP
 ldi r2,8
 shr r1,r2
 sv r1,ROOMPAR
 lv r0,AKIND
 ldi r1,2
 cmp r0,r1
 jz cave_enter
 ldi r1,1
 cmp r0,r1
 jz .dungeon
 jmp spawn_enemies
.dungeon:
 call room_flags
 ldi r1,1
 test r0,r1
 jnz .cleared
 call spawn_enemies
 lv r0,ROOMSP
 ldi r1,SP_TORCHES
 cmp r0,r1
 jz .shut
 ldi r1,SP_PUSH
 cmp r0,r1
 jz .shut
 lv r0,SPAWNED
 test r0,r0
 jnz .shut
 ; nothing to fight: the room is clear already
 jmp room_cleared
.shut:
 ldi r0,1
 jmp shutters
.cleared:
 ldi r0,1
 sv r0,CLEARDONE
 ldi r0,0
 call shutters
 jmp room_rewards

; r0 = the current screen's flags byte, r4:r5 its address
room_flags:
 lv r4,AREA
 ldi r0,6
 shl r4,r0
 lv r0,SCRIDX
 add r4,r0
 ldi r0,ROOMST&65535
 add r4,r0
 ldi r5,16
 ldb r0,[r4]
 ret

set_room_flags:
 push r0
 call room_flags
 pop r0
 stb r0,[r4]
 ret

; r0 = 1 closes the room's shutter doors, 0 opens them.
shutters:
 sv r0,TMP2
 ldi r7,0
.loop:
 ; border tiles: rows 0 and 10, columns 0 and 19
 mov r0,r7
 call border_tile
 sv r0,TMP0
 sv r1,TMP1
 call tile_at
 lv r1,TMP2
 test r1,r1
 jz .open
 ldi r1,DG_N_SOPEN_L
 cmp r0,r1
 jnc .next
 ldi r1,DG_E_SOPEN+1
 cmp r0,r1
 jc .next
 ldi r1,22
 sub r0,r1
 jmp .set
.open:
 ldi r1,DG_N_SHUT_L
 cmp r0,r1
 jnc .next
 ldi r1,DG_E_SHUT+1
 cmp r0,r1
 jc .next
 ldi r1,22
 add r0,r1
.set:
 mov r2,r0
 call set_tile_off
 ldi r0,1
 sv r0,TMP3
.next:
 inc r7
 ldi r0,58
 cmp r7,r0
 jnz .loop
 ldi r7,16
 ret

; r0 = 0..57: a border tile position. Returns r0 = x, r1 = y.
border_tile:
 ldi r1,20
 cmp r0,r1
 jc .b
 ldi r1,0
 ret
.b:
 ldi r1,40
 cmp r0,r1
 jc .c
 ldi r1,20
 sub r0,r1
 ldi r1,10
 ret
.c:
 ldi r1,49
 cmp r0,r1
 jc .d
 ldi r1,39
 sub r0,r1
 mov r1,r0
 ldi r0,0
 ret
.d:
 ldi r1,48
 sub r0,r1
 mov r1,r0
 ldi r0,19
 ret

; Every monster in the room is gone, or the puzzle is solved.
room_cleared:
 lv r0,CLEARDONE
 test r0,r0
 jnz .done
 ldi r0,1
 sv r0,CLEARDONE
 lv r0,AKIND
 ldi r1,1
 cmp r0,r1
 jnz .done
 call room_flags
 ldi r1,1
 test r0,r1
 jnz .rewards
 or r0,r1
 call set_room_flags
 ldi r0,0
 sv r0,TMP3
 ldi r0,0
 call shutters
 lv r0,TMP3
 test r0,r0
 jz .rewards
 call sfx_door
.rewards:
 jmp room_rewards
.done:
 ret

; Keys and treasure a cleared room still holds.
room_rewards:
 lv r0,ROOMSP
 ldi r1,SP_KEY_CLEAR
 cmp r0,r1
 jnz .item
 call room_flags
 ldi r1,2
 test r0,r1
 jnz .done
 ldi r0,ET_KEY
 jmp .spawn
.item:
 ldi r1,SP_ITEM_CLEAR
 cmp r0,r1
 jnz .boss
 call room_flags
 ldi r1,4
 test r0,r1
 jnz .done
 ldi r0,ET_ITEM
 lv r1,ROOMPAR
 jmp .spawn_par
.boss:
 ldi r1,SP_BOSS
 cmp r0,r1
 jnz .done
 call room_flags
 ldi r1,4
 test r0,r1
 jnz .shard_only
 ; a heart container and, except on the last floor, a shard
 lv r0,ANUM
 ldi r1,5
 cmp r0,r1
 jz .done
 ldi r0,ET_ITEM
 ldi r1,IT_CONTAINER
 ldi r2,120*16
 ldi r3,80*16
 call spawn_at
.shard_only:
 lv r0,ANUM
 ldi r1,5
 cmp r0,r1
 jz .done
 call room_flags
 ldi r1,2
 test r0,r1
 jnz .done
 ldi r0,ET_ITEM
 ldi r1,IT_SHARD
 ldi r2,184*16
 ldi r3,80*16
 jmp spawn_at
.spawn:
 ldi r1,0
.spawn_par:
 ldi r2,152*16
 ldi r3,80*16
 jmp spawn_at
.done:
 ret

; Monsters for this screen, from its info record.
spawn_enemies:
 ldi r0,0
 call scr_word
 call spawn_group
 ldi r0,1
 call scr_word
 jmp spawn_group

; r0 = type | count << 8
spawn_group:
 mov r6,r0
 ldi r1,255
 and r6,r1
 jz .done
 ldi r1,8
 shr r0,r1
 mov r7,r0
 jz .done
.loop:
 push r6
 push r7
 call free_spot
 pop r7
 pop r6
 mov r0,r6
 ldi r1,0
 push r6
 push r7
 call spawn_at
 pop r7
 pop r6
 inc r0
 jz .skip
 lv r0,SPAWNED
 inc r0
 sv r0,SPAWNED
.skip:
 dec r7
 jnz .loop
.done:
 ldi r7,16
 ret

; Find a free tile away from the hero. Returns r2, r3 = position in 1/16 px.
free_spot:
 ldi r7,40
.try:
 ldi r0,16
 call rand_below
 inc r0
 inc r0
 push r0
 ldi r0,7
 call rand_below
 inc r0
 inc r0
 mov r1,r0
 pop r0
 push r0
 push r1
 call tile_at
 call tile_attr
 pop r3
 pop r2
 ldi r1,255
 test r0,r1
 jnz .again
 ; at least 48 pixels from the hero
 ldi r0,4
 shl r2,r0
 shl r3,r0
 lv r0,HX
 ldi r1,4
 sar r0,r1
 sub r0,r2
 call abs
 ldi r1,48
 cmp r0,r1
 jc .ok
 lv r0,HY
 ldi r1,4
 sar r0,r1
 sub r0,r3
 call abs
 ldi r1,48
 cmp r0,r1
 jc .ok
.again:
 dec r7
 jnz .try
 ldi r2,144
 ldi r3,64
.ok:
 ldi r0,4
 shl r2,r0
 shl r3,r0
 ret

; ------------------------------------------------------------ caves
cave_enter:
 lv r0,ROOMSP
 ldi r1,SP_SHOP
 cmp r0,r1
 jz .shop
 ; the old one or a spirit, between two fires
 ldi r0,ET_NPC
 ldi r1,0
 ldi r2,152*16
 ldi r3,48*16
 call spawn_at
 call room_flags
 ldi r1,4
 test r0,r1
 jnz .fires
 lv r0,ROOMSP
 ldi r1,SP_HERMIT
 cmp r0,r1
 jnz .gift
 ldi r0,ET_ITEM
 ldi r1,IT_SWORD
 jmp .item
.gift:
 ldi r0,ET_ITEM
 ldi r1,IT_HEART
.item:
 ldi r2,152*16
 ldi r3,80*16
 call spawn_at
 jmp .fires
.shop:
 ldi r0,ET_NPC
 ldi r1,1
 ldi r2,152*16
 ldi r3,48*16
 call spawn_at
 ldi r0,ET_ITEM
 ldi r1,IT_POTION|128
 ldi r2,120*16
 ldi r3,84*16
 call spawn_at
 ldi r0,ET_ITEM
 ldi r1,IT_BOMBS|128
 ldi r2,184*16
 ldi r3,84*16
 call spawn_at
.fires:
 ldi r0,ET_FIRE
 ldi r1,0
 ldi r2,88*16
 ldi r3,48*16
 call spawn_at
 ldi r0,ET_FIRE
 ldi r1,0
 ldi r2,216*16
 ldi r3,48*16
 jmp spawn_at

; Show the cave's words once the screen is visible.
cave_greeting:
 lv r0,AKIND
 ldi r1,2
 cmp r0,r1
 jnz .done
 lv r0,ROOMSP
 ldi r1,SP_SHOP
 cmp r0,r1
 jnz .other
 ldi r0,t_shop&65535
 jmp show_dialog
.other:
 call room_flags
 ldi r1,4
 test r0,r1
 jnz .after
 lv r0,ROOMSP
 ldi r1,SP_HERMIT
 cmp r0,r1
 jnz .gift
 ldi r0,t_hermit&65535
 jmp show_dialog
.gift:
 ldi r0,t_gift&65535
 jmp show_dialog
.after:
 ldi r0,t_after&65535
 jmp show_dialog
.done:
 ret

; ------------------------------------------------------------ doors and secrets
; The hero pushes against the tile at screen tile r0, r1 (id r6).
bump_tile:
 sv r0,TMP0
 sv r1,TMP1
 lv r2,AKIND
 ldi r3,1
 cmp r2,r3
 jz .dungeon
 test r2,r2
 jnz .done
 ; the spire gate opens for the four shards
 ldi r2,OW_SGATE
 cmp r6,r2
 jnz .done
 lv r2,SHARDS
 ldi r3,4
 cmp r2,r3
 jnc .sealed
 ldi r2,OW_SGATE_OPEN
 call set_tile
 call sfx_secret
 ldi r0,8
 sv r0,SHAKE
 ret
.sealed:
 lv r0,MSGT
 test r0,r0
 jnz .done
 ldi r0,t_sealed&65535
 jmp show_dialog
.dungeon:
 ldi r2,DG_N_LOCK_L
 cmp r6,r2
 jnc .push
 ldi r2,DG_E_LOCK+1
 cmp r6,r2
 jc .push
 lv r2,NKEYS
 test r2,r2
 jz .done
 dec r2
 sv r2,NKEYS
 ldi r0,1
 sv r0,HUDDIRTY
 call hud_draw
 ldi r0,6
 sv r0,TMP2
 jmp open_door
.push:
 ldi r2,DG_PUSH
 cmp r6,r2
 jnz .done
 lv r2,HPUSH
 inc r2
 sv r2,HPUSH
 ldi r3,24
 cmp r2,r3
 jnc .done
 jmp push_block
.done:
 ret

; Open the door at screen tile TMP0, TMP1 whose tile is r6: subtract TMP2
; from it, from its other half and from the matching door in the next room.
open_door:
 lv r0,TMP0
 lv r1,TMP1
 call tile_off
 mov r7,r0
 ; which side: n doors are on row 0, s on row 10, w column 0, e column 19
 lv r1,TMP1
 test r1,r1
 jnz .s
 lv r0,AREAW
 neg r0
 jmp .pair
.s:
 ldi r2,10
 cmp r1,r2
 jnz .we
 lv r0,AREAW
 jmp .pair
.we:
 lv r1,TMP0
 ldi r0,-1
 test r1,r1
 jz .single
 ldi r0,1
 jmp .single
.pair:
 sv r0,TMP3
 ; the two halves of a north or south door
 mov r4,r7
 call door_step
 lv r1,TMP0
 ldi r2,9
 cmp r1,r2
 jz .right
 dec r7
 jmp .both
.right:
 inc r7
.both:
 mov r4,r7
 call door_step
 lv r0,TMP3
 add r7,r0
 mov r4,r7
 call door_step
 lv r1,TMP0
 ldi r2,9
 cmp r1,r2
 jz .left
 inc r7
 jmp .last
.left:
 dec r7
.last:
 mov r4,r7
 call door_step
 jmp .sound
.single:
 sv r0,TMP3
 mov r4,r7
 call door_step
 lv r0,TMP3
 add r7,r0
 mov r4,r7
 call door_step
.sound:
 ldi r7,16
 jmp sfx_door

; Subtract TMP2 from the tile at area offset r4.
door_step:
 lv r0,AMAPLO
 add r0,r4
 ldi r1,16
 ldb r2,[r0]
 lv r0,TMP2
 sub r2,r0
 jmp set_tile_off

; Move the push block at TMP0, TMP1 one tile the way the hero faces.
push_block:
 ldi r0,0
 sv r0,HPUSH
 lv r0,ROOMSP
 ldi r1,SP_PUSH
 cmp r0,r1
 jnz .done
 lv r0,HDIR
 call dir_step
 lv r2,TMP0
 add r2,r0
 lv r3,TMP1
 add r3,r1
 sv r2,TMP2
 sv r3,TMP3
 mov r0,r2
 mov r1,r3
 call tile_at
 test r0,r0
 jz .free
 ldi r1,DG_FLOOR2
 cmp r0,r1
 jnz .done
.free:
 lv r0,TMP2
 lv r1,TMP3
 ldi r2,DG_BLOCK
 call set_tile
 lv r0,TMP0
 lv r1,TMP1
 ldi r2,DG_FLOOR
 call set_tile
 call sfx_secret
 jmp room_cleared
.done:
 ret

; r0 = direction (0 down, 1 up, 2 left, 3 right). Returns r0 = dx, r1 = dy.
dir_step:
 add r0,r0
 mov r2,r0
 ldi r3,0
 lpm r1,[r2],dir_dy
 lpm r0,[r2],dir_dx
 ret
dir_dx:
.word 0,0,-1,1
dir_dy:
.word 1,-1,0,0

; A blast, a flame or an arrow reached the tile at screen tile r0, r1.
; r2 = what: 4 bomb, 8 fire, 64 arrow. Returns r0 nonzero if it changed.
hit_tile:
 sv r0,TMP0
 sv r1,TMP1
 sv r2,TMP2
 call tile_at
 mov r6,r0
 sv r4,TMP3
 call tile_attr
 lv r2,TMP2
 test r0,r2
 jnz .match
 ; fire lights torches
 ldi r1,8
 cmp r2,r1
 jnz .no
 lv r0,AKIND
 ldi r1,1
 cmp r0,r1
 jnz .no
 ldi r1,DG_TORCH
 cmp r6,r1
 jnz .no
 lv r4,TMP3
 ldi r2,DG_TORCH_LIT
 call set_tile_off
 call sfx_secret
 call torches_left
 test r0,r0
 jnz .yes
 call room_cleared
.yes:
 ldi r0,1
 ret
.no:
 ldi r0,0
 ret
.match:
 lv r0,AKIND
 ldi r1,1
 cmp r0,r1
 jz .door
 ; overworld: a secret, or the screen's own ground
 lv r0,TMP3
 call find_secret
 test r0,r0
 jnz .yes
 lv r0,SCRIDX
 ldi r1,16
 ldb r2,[r0],OVGROUND-DRAM
 lv r4,TMP3
 call set_tile_off
 ldi r0,1
 ret
.door:
 ; a cracked dungeon wall becomes a hole
 ldi r0,6
 neg r0
 sv r0,TMP2
 call open_door
 call sfx_secret
 ldi r0,1
 ret

; r0 = 1 if any torch in the room is still unlit
torches_left:
 ldi r7,1
.row:
 ldi r6,1
.col:
 mov r0,r6
 mov r1,r7
 call tile_at
 ldi r1,DG_TORCH
 cmp r0,r1
 jz .yes
 inc r6
 ldi r0,19
 cmp r6,r0
 jnz .col
 inc r7
 ldi r0,10
 cmp r7,r0
 jnz .row
 ldi r7,16
 ldi r0,0
 ret
.yes:
 ldi r7,16
 ldi r0,1
 ret

; Look up the secret for overworld map offset r0. Applies it and returns
; r0 = 1, or r0 = 0 if there is none.
find_secret:
 mov r6,r0
 ldi r4,0
.loop:
 mov r2,r4
 ldi r3,16
 ld r0,[r2],SECRETS-DRAM
 ldi r1,0xFFFF
 cmp r0,r1
 jz .none
 ld r0,[r2],SECRETS-DRAM+2
 ld r1,[r2],SECRETS-DRAM+6
 cmp r0,r6
 jz .found
 ; skip: 4 words plus 2 per extra change
 add r1,r1
 add r1,r1
 add r4,r1
 ldi r0,8
 add r4,r0
 jmp .loop
.found:
 ld r0,[r2],SECRETS-DRAM+4
 push r4
 push r1
 mov r4,r6
 mov r2,r0
 call set_tile_off
 pop r7
 pop r4
 ldi r0,8
 add r4,r0
.extra:
 test r7,r7
 jz .done
 mov r2,r4
 ldi r3,16
 ld r0,[r2],SECRETS-DRAM
 ld r1,[r2],SECRETS-DRAM+2
 push r4
 mov r4,r0
 mov r2,r1
 call set_tile_off
 pop r4
 ldi r0,4
 add r4,r0
 dec r7
 jmp .extra
.done:
 ldi r7,16
 call sfx_secret
 ldi r0,1
 ret
.none:
 ldi r0,0
 ret
