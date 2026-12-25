; Saving and starting. SAVE.DAT holds the SAVEBLK variables and then the
; whole world map, which records every door opened and secret found.
.section PRAM

; Is there a game to continue? Sets HASSAVE.
probe_save:
 ldi r0,0
 sv r0,HASSAVE
 ldi r0,0
 ldi r2,s_savefile&65535
 ldi r3,s_savefile>>16
 int 3
 ldi r1,255
 and r0,r1
 jnz .done
 ldi r0,1
 ldi r2,TMP0&65535
 ldi r3,16
 ldi r4,2
 int 3
 ldi r0,4
 int 3
 lv r0,TMP0
 ldi r1,SAVE_MAGIC
 cmp r0,r1
 jnz .done
 ldi r0,1
 sv r0,HASSAVE
.done:
 ret

save_game:
 ldi r0,SAVE_MAGIC
 sv r0,MAGIC
 ldi r0,0
 ldi r2,s_savefile&65535
 ldi r3,s_savefile>>16
 int 3
 ldi r1,255
 and r0,r1
 jnz .done
 ldi r0,2
 ldi r2,SAVEBLK&65535
 ldi r3,16
 ldi r4,SAVEBYTES
 int 3
 ldi r0,2
 ldi r2,WORLD_LO
 ldi r3,16
 ldi r4,WORLD_BYTES
 int 3
 ldi r0,4
 int 3
 ldi r0,1
 sv r0,HASSAVE
.done:
 ret

load_game:
 ldi r0,0
 ldi r2,s_savefile&65535
 ldi r3,s_savefile>>16
 int 3
 ldi r1,255
 and r0,r1
 jnz new_game
 ldi r0,1
 ldi r2,SAVEBLK&65535
 ldi r3,16
 ldi r4,SAVEBYTES
 int 3
 ldi r0,1
 ldi r2,WORLD_LO
 ldi r3,16
 ldi r4,WORLD_BYTES
 int 3
 ldi r0,4
 int 3
 lv r0,MAGIC
 ldi r1,SAVE_MAGIC
 cmp r0,r1
 jnz new_game
 lv r0,HPMAX
 sv r0,HP
 jmp begin_play

new_game:
 call load_world
 ; a fresh save block
 ldi r4,SAVEBLK&65535
 ldi r5,16
 ldi r6,SAVEBYTES
 ldi r0,0
.zero:
 stb r0,[r4]
 inc r4
 dec r6
 jnz .zero
 ldi r0,SAVE_MAGIC
 sv r0,MAGIC
 ldi r0,6
 sv r0,HP
 sv r0,HPMAX
 call home_checkpoint
 ldi r0,0
 sv r0,RESPAREA
 ldi r0,TEST_GEAR
 test r0,r0
 jz .play
 ldi r0,TEST_START
 ; test builds: everything in hand, at the door of the chosen area
 sv r0,RESPAREA
 call test_kit
.play:
 call begin_play
 ldi r0,TEST_GEAR
 test r0,r0
 jnz .quiet
 ldi r0,t_intro
 jmp show_dialog
.quiet:
 ret

; Every item, a full purse and the area's first screen, for test builds.
test_kit:
 ldi r0,ITM_SWORD|ITM_BOMBS|ITM_BOW|ITM_LANTERN|ITM_SILVER
 sv r0,ITEMS
 ldi r0,12
 sv r0,BOMBS
 ldi r0,9
 sv r0,NKEYS
 ldi r0,500
 sv r0,GEMS
 ldi r0,16
 sv r0,HP
 sv r0,HPMAX
 ldi r0,1
 sv r0,BSEL
 lv r0,RESPAREA
 sv r0,AREA
 call start_room_idx
 ldi r1,TEST_ROOM
 ldi r2,0xFFFF
 cmp r1,r2
 jz .start
 mov r0,r1
.start:
 sv r0,RESPSCR
 ldi r0,152
 sv r0,RESPX
 ldi r0,140
 sv r0,RESPY
 ret

; The start screen is where you wake after a fall in the open.
home_checkpoint:
 ldi r0,START_SCREEN
 sv r0,RESPSCR
 ldi r0,START_TX*16
 sv r0,RESPX
 ldi r0,START_TY*16
 sv r0,RESPY
 ret

begin_play:
 call hud_clear_all
 ldi r0,0
 sv r0,FRAME
 ldi r0,GS_PLAY
 call set_state
 lv r0,RESPAREA
 lv r1,RESPSCR
 lv r2,RESPX
 lv r3,RESPY
 ldi r4,1
 jmp enter_area

; After arriving somewhere: back in the open, falls send you home.
autosave_point:
 lv r0,AREA
 test r0,r0
 jnz .done
 ldi r0,0
 sv r0,RESPAREA
 call home_checkpoint
.done:
 ret
