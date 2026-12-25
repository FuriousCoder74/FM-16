; Sunstone, an original top-down action adventure for FM-16.
;
; The world is tilemap 0, 16x16 tiles, one map per area (the overworld, a
; dungeon or a cave) expanded into VRAM when you enter it. The camera shows
; one 20x11 screen at a time and scrolls to the next. Tilemap 1 is a 40x25
; grid of 8x8 interface tiles over everything: the HUD on its top three rows,
; and dialog, the inventory and the title screens below. Sprites sit between.
;
; Registers: r10:r11 = 0x100000 (variables), r12:r13 = F20000 (MODEL),
; r14:r15 = stack, r8:r9 = the current entity. Subroutines may change r0-r6
; and preserve r7-r9.

.include "consts.inc"
.include "options.inc"
.equ DRAM,0x100000
.equ ART_LBA,200
.equ WORLD_LO,0x8000          ; the world map lives at DRAM 0x108000
; VRAM
.equ FB,0x00000
.equ DESC_A,0x0000            ; high word 1
.equ DESC_B,0x0400
.equ TILEDESC,0x0800
.equ LISTV,0x0900
.equ HUDMAP,0x1000
.equ AREAMAP,0x2000           ; up to 0x1C500, high word 1
.equ VHI,0x21                 ; bus high word of VRAM 0x10000
; DRAM staging in bank 0x11
.equ STGH,0x11
.equ DESCSTG,0x0000
.equ HUDSTG,0x0400
.equ TILESTG,0x1400
.equ MISCSTG,0x1500
.equ LISTBUF,0x1600
.equ EXPBUF,0x4000
; screen
.equ PFY,24                   ; playfield top line
.equ NSPR,64
; states
.equ GS_TITLE,0
.equ GS_PLAY,1
.equ GS_SCROLL,2
.equ GS_MENU,3
.equ GS_DIALOG,4
.equ GS_FADE,5
.equ GS_DEAD,6
.equ GS_OVER,7
.equ GS_HOLD,8
.equ GS_END,9
.equ GS_PAUSE,10
; input: held
.equ IN_UP,1
.equ IN_DOWN,2
.equ IN_LEFT,4
.equ IN_RIGHT,8
.equ IN_A,16
.equ IN_B,32
; input: pressed this frame
.equ ED_A,1
.equ ED_B,2
.equ ED_OK,4
.equ ED_MENU,8
.equ ED_PAUSE,16
.equ ED_UP,32
.equ ED_DOWN,64
.equ ED_LEFT,128
.equ ED_RIGHT,256
.equ ED_QUIT,512
; items
.equ ITM_SWORD,1
.equ ITM_BOMBS,2
.equ ITM_BOW,4
.equ ITM_LANTERN,8
.equ ITM_SILVER,16
.equ SAVE_MAGIC,0x5355
.equ MASTER_VOL,190

.include "vars.inc"

.section PRAM
start:
 ldi r12,0
 ldi r13,MODEL>>16
 ldi r10,0
 ldi r11,16
 ldi r9,16
 ldi r14,0xF000
 ldi r15,0x13
 ldi r0,0
 sr r0,CURSOR
 sr r0,TILE_COUNT
 sr r0,SPRITE_COUNT
 sr r0,RASTER_SLOTS
 call load_palette
 call clear_screen
 call load_art
 call load_world
 call init_video
 call wait_fanfare
 call init_sound
 call probe_save
.if_test:
 ldi r0,TEST
 test r0,r0
 jz .title
 call new_game
 jmp main_loop
.title:
 call enter_title
main_loop:
 ldi r0,128
 sr r0,ACK0
 wait 128
 call present
 call read_input
 call update
 call build_sprites
 call upload_sprites
 call sound_frame
 lv r0,BANK
 ldi r1,1
 xor r0,r1
 sv r0,BANK
 lv r0,FRAME
 inc r0
 sv r0,FRAME
 jmp main_loop

fatal:
 int 1

quit_game:
 ldi r0,0
 sr r0,MASTER
 ldi r0,6
 ldi r2,255
 int 4
 int 1

; ------------------------------------------------------------ startup
load_palette:
 ldi r0,0
 sr r0,PAL
 ldi r2,PALETTE&65535
 ldi r3,PALETTE>>16
 ldi r4,256
.loop:
 lpm r0,[r2]
 sr r0,COLOR
 inc r2
 inc r2
 dec r4
 jnz .loop
 ret

clear_screen:
 ldi r0,1
 sr r0,MODE
 ldi r0,0
 sr r0,STRIDE
 call list_begin
 ldi r0,FB
 ldi r1,0
 ldi r2,320
 ldi r3,200
 ldi r6,1
 call list_fill
 call list_submit_wait
 ldi r0,FB
 sr r0,FRONT
 ldi r0,0
 sr r0,FRONT_H
 ret

; Stream ART.BIN, the first resource after BOOT.EXE, into VRAM at ART_BASE.
load_art:
 lr r0,MEDIA
 ldi r1,1
 test r0,r1
 jz fatal
 ldi r0,1
 sr r0,CHANNEL
 ldi r0,ART_LBA
 sr r0,LBA
 ldi r0,ART_SECTORS
 sr r0,SECTORS
 ldi r0,0
 sr r0,SECTORS_H
 sr r0,TARGET
 ldi r0,0x20+(ART_BASE>>16)
 sr r0,TARGET_H
 ldi r0,512
 sr r0,ACK0
 ldi r0,0x1001
 sr r0,DISK
.wait:
 wait 512
 ldi r0,512
 sr r0,ACK0
 lr r0,DISK_STATUS
 ldi r1,1
 cmp r0,r1
 jz .wait
 ldi r1,2
 cmp r0,r1
 jnz fatal
 ret

; Read WORLD.BIN, every area's tile map, into DRAM 0x108000.
load_world:
 ldi r2,s_worldfile&65535
 ldi r3,s_worldfile>>16
 ldi r4,WORLD_LO
 ldi r5,WORLD_BYTES
 jmp read_file

; Read a whole file. r2:r3 = name, r4 = destination offset in bank 0x10,
; r5 = bytes. Returns r0 = 0 on success.
read_file:
 push r4
 push r5
 ldi r0,0
 int 3
 pop r5
 pop r4
 ldi r1,255
 and r0,r1
 jnz .fail
 ldi r0,1
 mov r2,r4
 ldi r3,16
 mov r4,r5
 int 3
 push r0
 ldi r0,4
 int 3
 pop r0
 ldi r1,255
 and r0,r1
 ret
.fail:
 ldi r0,1
 ret

init_video:
 ; tilemap 0: the area, 16x16 tiles; tilemap 1: the interface, 8x8 tiles
 ldi r4,TILESTG
 ldi r5,STGH
 ldi r0,0x0005
 st r0,[r4],0
 ldi r0,0
 st r0,[r4],2
 st r0,[r4],4
 ldi r0,AREAMAP
 st r0,[r4],6
 ldi r0,1
 st r0,[r4],8
 ldi r0,OW_TILESET&65535
 st r0,[r4],10
 ldi r0,OW_TILESET>>16
 st r0,[r4],12
 ldi r0,20+256*11
 st r0,[r4],14
 ldi r0,0x0201
 st r0,[r4],16
 ldi r0,0
 st r0,[r4],18
 st r0,[r4],20
 ldi r0,HUDMAP
 st r0,[r4],22
 ldi r0,1
 st r0,[r4],24
 ldi r0,UI_LO
 st r0,[r4],26
 ldi r0,UI_HI
 st r0,[r4],28
 ldi r0,40+256*25
 st r0,[r4],30
 call upload_tiles
 ldi r0,TILEDESC
 sr r0,TILES
 ldi r0,1
 sr r0,TILES_H
 ldi r0,0
 sr r0,TILE0_KEY
 sr r0,TILE1_KEY
 sr r0,TILE0_STRIDE
 sr r0,TILE1_STRIDE
 ; empty sprite tables in both banks
 ldi r0,DESCSTG
 ldi r1,NSPR*16
 call zero_stg
 ldi r0,DESCSTG
 ldi r1,STGH
 ldi r2,DESC_A
 ldi r3,VHI
 ldi r4,NSPR*16
 call dma2
 ldi r0,DESCSTG
 ldi r1,STGH
 ldi r2,DESC_B
 ldi r3,VHI
 ldi r4,NSPR*16
 call dma2
 ldi r0,DESC_A
 sr r0,SPRITES
 ldi r0,1
 sr r0,SPRITES_H
 ldi r0,0
 sr r0,SPRITE_COUNT
 ; a blank interface
 call hud_clear_all
 call hud_upload
 ldi r0,2
 sr r0,TILE_COUNT
 ret

; Leave the ROM startup chime alone until it has finished.
wait_fanfare:
 lr r1,SAMPLES_H
 test r1,r1
 jnz .done
 lr r1,SAMPLES
 ldi r0,50715
 cmp r1,r0
 jnc wait_fanfare
.done:
 ret

; ------------------------------------------------------------ helpers
; DMA 2: r0:r1 source bus address, r2:r3 destination, r4 bytes. Changes r0.
dma2:
 sr r0,D2_SRC
 sr r1,D2_SRC_H
 sr r2,D2_DST
 sr r3,D2_DST_H
 sr r4,D2_LEN
 ldi r0,0
 sr r0,D2_LEN_H
 ldi r0,6
 sr r0,D2_STATUS
 ldi r0,32
 sr r0,ACK0
 ldi r0,5
 sr r0,D2_CTRL
 wait 32
 ret

; Zero r1 bytes (even, nonzero) of staging memory at bank 0x11 offset r0.
zero_stg:
 ldi r5,STGH
 mov r4,r0
 ldi r2,0
.loop:
 st r2,[r4]
 inc r4
 inc r4
 dec r1
 dec r1
 jnz .loop
 ret

upload_tiles:
 ldi r0,TILESTG
 ldi r1,STGH
 ldi r2,TILEDESC
 ldi r3,VHI
 ldi r4,32
 jmp dma2

; r0 = next pseudo-random word (15 bits)
rand:
 lv r0,RNG
 ldi r1,25173
 mul r0,r1
 ldi r1,13849
 add r0,r1
 sv r0,RNG
 ldi r1,1
 shr r0,r1
 ret

; r0 = random number below r0 (r0 nonzero). Changes r1, r2.
rand_below:
 push r0
 call rand
 pop r1
 ldi r2,4
 shr r0,r2
 mod r0,r1
 ret

keydown:
 sr r0,KEY_INDEX
 lr r0,KEY_DOWN
 ret

; r0 = |r0|
abs:
 test r0,r0
 jge .done
 neg r0
.done:
 ret

; ------------------------------------------------------------ prism command lists
list_begin:
 ldi r0,LISTBUF
 sv r0,LISTP
 ret

; FILL: r0:r1 = VRAM offset, r2 = width (also pitch), r3 = height, r6 = byte.
list_fill:
 lv r4,LISTP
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
 sv r4,LISTP
 ret

list_submit_wait:
 lv r4,LISTP
 ldi r5,STGH
 ldi r0,0
 st r0,[r4],0
 ldi r0,2
 st r0,[r4],2
 ldi r0,4
 add r4,r0
 sv r4,LISTP
.busy:
 lr r0,GPU
 ldi r1,1
 cmp r0,r1
 jz .busy
 ldi r0,LISTBUF
 ldi r1,STGH
 ldi r2,LISTV
 ldi r3,VHI
 lv r4,LISTP
 ldi r5,LISTBUF
 sub r4,r5
 push r4
 call dma2
 pop r4
 ldi r0,LISTV
 sr r0,LIST
 ldi r0,1
 sr r0,LIST_H
 ldi r0,1
 shr r4,r0
 sr r4,WORDS
 ldi r0,1
 sr r0,SUBMIT
.wait:
 lr r0,GPU
 ldi r1,1
 cmp r0,r1
 jz .wait
 ret

; ------------------------------------------------------------ per frame
; Show the sprite bank prepared last frame, the scroll position and, if it
; changed, the interface map.
present:
 lv r0,BANK
 ldi r1,DESC_A
 test r0,r0
 jz .a
 ldi r1,DESC_B
.a:
 sr r1,SPRITES
 lv r0,SPRCNT
 sr r0,SPRITE_COUNT
 ldi r4,TILESTG
 ldi r5,STGH
 lv r0,BGX
 lv r1,SHAKE
 test r1,r1
 jz .noshake
 dec r1
 sv r1,SHAKE
 ldi r2,2
 and r1,r2
 dec r1
 add r0,r1
.noshake:
 st r0,[r4],2
 lv r0,BGY
 ldi r1,PFY
 sub r0,r1
 st r0,[r4],4
 call upload_tiles
 lv r0,HUDDIRTY
 test r0,r0
 jz .done
 ldi r0,0
 sv r0,HUDDIRTY
 call hud_upload
.done:
 ret

; DMA this frame's sprite records into the bank not on screen.
upload_sprites:
 lv r0,BANK
 ldi r2,DESC_B
 test r0,r0
 jz .go
 ldi r2,DESC_A
.go:
 lv r4,SPRCNT
 test r4,r4
 jz .done
 ldi r0,4
 shl r4,r0
 ldi r0,DESCSTG
 ldi r1,STGH
 ldi r3,VHI
 jmp dma2
.done:
 ret

; Keyboard and joysticks. HELD has the directions and buttons held now;
; EDGES the presses that began this frame.
read_input:
 ldi r6,0
.drain:
 lr r0,KEY
 test r0,r0
 jz .held
 ldi r1,0x8000
 test r0,r1
 jnz .drain
 ldi r2,0
 ldi r1,13
 cmp r0,r1
 jnz .k1
 ldi r2,ED_OK|ED_MENU
.k1:
 ldi r1,9
 cmp r0,r1
 jnz .k2
 ldi r2,ED_MENU
.k2:
 ldi r1,27
 cmp r0,r1
 jnz .k3
 ldi r2,ED_PAUSE
.k3:
 ldi r1,80
 cmp r0,r1
 jnz .k4
 ldi r2,ED_PAUSE
.k4:
 ldi r1,81
 cmp r0,r1
 jnz .k5
 ldi r2,ED_QUIT
.k5:
 ldi r1,32
 cmp r0,r1
 jnz .k6
 ldi r2,ED_OK
.k6:
 or r6,r2
 jmp .drain
.held:
 sv r6,TMP0
 ldi r6,0
 ldi r0,338
 call keydown
 mov r1,r0
 ldi r0,87
 call keydown
 or r0,r1
 jz .h1
 ldi r0,IN_UP
 or r6,r0
.h1:
 ldi r0,337
 call keydown
 mov r1,r0
 ldi r0,83
 call keydown
 or r0,r1
 jz .h2
 ldi r0,IN_DOWN
 or r6,r0
.h2:
 ldi r0,336
 call keydown
 mov r1,r0
 ldi r0,65
 call keydown
 or r0,r1
 jz .h3
 ldi r0,IN_LEFT
 or r6,r0
.h3:
 ldi r0,335
 call keydown
 mov r1,r0
 ldi r0,68
 call keydown
 or r0,r1
 jz .h4
 ldi r0,IN_RIGHT
 or r6,r0
.h4:
 ldi r0,32
 call keydown
 mov r1,r0
 ldi r0,90
 call keydown
 or r1,r0
 ldi r0,74
 call keydown
 or r0,r1
 jz .h5
 ldi r0,IN_A
 or r6,r0
.h5:
 ldi r0,88
 call keydown
 mov r1,r0
 ldi r0,75
 call keydown
 or r1,r0
 ldi r0,481
 call keydown
 or r0,r1
 jz .h6
 ldi r0,IN_B
 or r6,r0
.h6:
 ; joysticks: directions, A sword, B item, C the inventory, D pause
 lr r0,JOY
 lr r1,JOY2
 or r0,r1
 mov r1,r0
 ldi r2,63
 and r1,r2
 or r6,r1
 ldi r1,TEST_HOLD
 or r6,r1
 ; edges of held buttons and directions
 lv r1,PREVHELD
 sv r6,PREVHELD
 sv r6,HELD
 not r1
 and r1,r6
 lv r2,TMP0
 ldi r3,IN_A
 test r1,r3
 jz .e1
 ldi r3,ED_A
 or r2,r3
.e1:
 ldi r3,IN_B
 test r1,r3
 jz .e2
 ldi r3,ED_B
 or r2,r3
.e2:
 ldi r3,IN_UP
 test r1,r3
 jz .e3
 ldi r3,ED_UP
 or r2,r3
.e3:
 ldi r3,IN_DOWN
 test r1,r3
 jz .e4
 ldi r3,ED_DOWN
 or r2,r3
.e4:
 ldi r3,IN_LEFT
 test r1,r3
 jz .e5
 ldi r3,ED_LEFT
 or r2,r3
.e5:
 ldi r3,IN_RIGHT
 test r1,r3
 jz .e6
 ldi r3,ED_RIGHT
 or r2,r3
.e6:
 lv r1,PREVJOY
 sv r0,PREVJOY
 not r1
 and r1,r0
 ldi r3,64
 test r1,r3
 jz .e7
 ldi r3,ED_MENU
 or r2,r3
.e7:
 ldi r3,128
 test r1,r3
 jz .e8
 ldi r3,ED_PAUSE
 or r2,r3
.e8:
 ldi r3,16
 test r1,r3
 jz .e9
 ldi r3,ED_OK
 or r2,r3
.e9:
 sv r2,EDGES
 ret

; ------------------------------------------------------------ the state machine
update:
 lv r0,STATE_T
 inc r0
 sv r0,STATE_T
 lv r0,GSTATE
 add r0,r0
 ldi r1,0
 lpm r4,[r0],state_table
 ldi r5,0
 jmpr [r4]
state_table:
.word do_title,do_play,do_scroll,do_menu,do_dialog,do_fade,do_dead,do_over,do_hold,do_end,do_pause

; r0 = new state
set_state:
 sv r0,GSTATE
 ldi r0,0
 sv r0,STATE_T
 ret

do_pause:
 lv r0,EDGES
 ldi r1,ED_QUIT
 test r0,r1
 jz .noquit
 call save_game
 jmp quit_game
.noquit:
 ldi r1,ED_PAUSE|ED_OK
 test r0,r1
 jz .done
 ldi r0,MASTER_VOL
 sr r0,MASTER
 call hud_clear_overlay
 ldi r0,GS_PLAY
 jmp set_state
.done:
 ret

.include "area.inc"
.include "hero.inc"
.include "ents.inc"
.include "ai.inc"
.include "hud.inc"
.include "sound.inc"
.include "save.inc"
.include "tables.inc"
.include "text.inc"
