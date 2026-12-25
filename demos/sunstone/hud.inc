; The interface layer: a 40x25 map of 8x8 tiles over the playfield. Rows
; 0-2 are the status bar; the rest is clear unless a box is open. The map is
; built in staging memory and copied to video memory when HUDDIRTY is set.
.section PRAM
.equ HUDBYTES,40*25*4
.equ BLANK,32                 ; an opaque black tile (the space glyph)

; Put tile r2 at r0, r1. Changes r3-r5.
hud_put:
 mov r4,r1
 ldi r3,40
 mul r4,r3
 add r4,r0
 ldi r3,2
 shl r4,r3
 ldi r3,HUDSTG
 add r4,r3
 ldi r5,STGH
 st r2,[r4]
 ldi r3,0
 st r3,[r4],2
 ret

; Fill the box r0, r1 (left, top), r2, r3 (width, height) with tile r6.
hud_fill:
 push r7
 push r8
 mov r7,r0
 mov r8,r2
.row:
 mov r0,r7
 mov r2,r8
.col:
 push r2
 push r3
 mov r2,r6
 call hud_put
 pop r3
 pop r2
 inc r0
 dec r2
 jnz .col
 inc r1
 dec r3
 jnz .row
 pop r8
 pop r7
 ldi r0,1
 sv r0,HUDDIRTY
 ret

hud_clear_all:
 ldi r0,0
 ldi r1,0
 ldi r2,40
 ldi r3,25
 ldi r6,0
 jmp hud_fill

; Clear everything below the status bar.
hud_clear_overlay:
 ldi r0,0
 ldi r1,3
 ldi r2,40
 ldi r3,22
 ldi r6,0
 jmp hud_fill

hud_blackout:
 ldi r0,0
 ldi r1,3
 ldi r2,40
 ldi r3,22
 ldi r6,BLANK
 jmp hud_fill

hud_upload:
 ldi r0,HUDSTG
 ldi r1,STGH
 ldi r2,HUDMAP
 ldi r3,VHI
 ldi r4,HUDBYTES
 jmp dma2

; Text from PRAM string r2 at r0, r1, with r3 added to each glyph (0, or
; HILITE-32 for the yellow letters). '|' starts a new line.
hud_text:
 push r7
 push r8
 push r9
 mov r6,r2
 ldi r7,0
 mov r8,r0
 mov r9,r3
.loop:
 lpmb r2,[r6]
 test r2,r2
 jz .done
 inc r6
 ldi r3,124
 cmp r2,r3
 jnz .char
 mov r0,r8
 inc r1
 jmp .loop
.char:
 ldi r3,32
 cmp r2,r3
 jz .put
 add r2,r9
.put:
 call hud_put
 inc r0
 jmp .loop
.done:
 pop r9
 pop r8
 pop r7
 ldi r0,1
 sv r0,HUDDIRTY
 ret

; Text centered on row r1.
hud_center:
 mov r6,r2
 ldi r7,0
 ldi r0,0
.len:
 lpmb r4,[r6]
 test r4,r4
 jz .go
 inc r6
 inc r0
 jmp .len
.go:
 ldi r4,40
 sub r4,r0
 ldi r0,1
 shr r4,r0
 mov r0,r4
 jmp hud_text

; The number r2 at r0, r1 in r3 places, left aligned.
hud_num:
 push r7
 mov r7,r3
 mov r6,r2
 ; digits into NAMEBUF, last first
 ldi r4,NAMEBUF&65535
 ldi r5,16
 ldi r3,0
.split:
 mov r2,r6
 push r1
 ldi r1,10
 mod r2,r1
 div r6,r1
 pop r1
 ldi r5,48
 add r2,r5
 ldi r5,16
 stb r2,[r4]
 inc r4
 inc r3
 test r6,r6
 jnz .split
.out:
 dec r4
 ldi r5,16
 ldb r2,[r4]
 push r3
 push r4
 call hud_put
 pop r4
 pop r3
 inc r0
 dec r7
 dec r3
 jnz .out
.pad:
 test r7,r7
 jle .done
 ldi r2,BLANK
 push r4
 call hud_put
 pop r4
 inc r0
 dec r7
 jmp .pad
.done:
 pop r7
 ret

; A 2x2 icon starting at tile r2, drawn at r0, r1.
hud_icon:
 push r0
 push r1
 call hud_put
 inc r0
 inc r2
 call hud_put
 dec r0
 inc r1
 inc r2
 call hud_put
 inc r0
 inc r2
 call hud_put
 pop r1
 pop r0
 ret

; A framed box at r0, r1, size r2 x r3, filled with black.
hud_box:
 sv r0,BOXL
 sv r1,BOXT
 sv r2,BOXR
 sv r3,BOXB
 ldi r6,BLANK
 call hud_fill
 ; corners
 lv r0,BOXL
 lv r1,BOXT
 ldi r2,T_BOX_TL
 call hud_put
 lv r0,BOXL
 lv r1,BOXR
 add r0,r1
 dec r0
 sv r0,TMP0
 lv r1,BOXT
 ldi r2,T_BOX_TR
 call hud_put
 lv r1,BOXT
 lv r0,BOXB
 add r1,r0
 dec r1
 sv r1,TMP1
 lv r0,BOXL
 ldi r2,T_BOX_BL
 call hud_put
 lv r0,TMP0
 lv r1,TMP1
 ldi r2,T_BOX_BR
 call hud_put
 ; edges
 lv r0,BOXL
 inc r0
.top:
 lv r1,TMP0
 cmp r0,r1
 jc .sides
 lv r1,BOXT
 ldi r2,T_BOX_T
 call hud_put
 lv r1,TMP1
 ldi r2,T_BOX_B
 call hud_put
 inc r0
 jmp .top
.sides:
 lv r1,BOXT
 inc r1
.side:
 lv r0,TMP1
 cmp r1,r0
 jc .done
 lv r0,BOXL
 ldi r2,T_BOX_L
 call hud_put
 lv r0,TMP0
 ldi r2,T_BOX_R
 call hud_put
 inc r1
 jmp .side
.done:
 ret

; ------------------------------------------------------------ status bar
hud_draw:
 ldi r0,0
 ldi r1,0
 ldi r2,40
 ldi r3,3
 ldi r6,BLANK
 call hud_fill
 ; gems, keys, bombs
 ldi r0,1
 ldi r1,0
 ldi r2,T_GEM
 call hud_put
 ldi r0,2
 ldi r2,120
 call hud_put
 ldi r0,3
 lv r2,GEMS
 ldi r3,3
 call hud_num
 ldi r0,1
 ldi r1,1
 ldi r2,T_KEY
 call hud_put
 ldi r0,2
 ldi r2,120
 call hud_put
 ldi r0,3
 lv r2,NKEYS
 ldi r3,2
 call hud_num
 ldi r0,1
 ldi r1,2
 ldi r2,T_BOMB
 call hud_put
 ldi r0,2
 ldi r2,120
 call hud_put
 ldi r0,3
 lv r2,BOMBS
 ldi r3,2
 call hud_num
 ; the B item
 ldi r0,8
 ldi r1,0
 ldi r2,66
 call hud_put
 lv r0,BSEL
 call bsel_icon
 test r2,r2
 jz .a
 ldi r0,8
 ldi r1,1
 call hud_icon
.a:
 ldi r0,12
 ldi r1,0
 ldi r2,65
 call hud_put
 lv r0,ITEMS
 ldi r2,IC_SILVER
 ldi r1,ITM_SILVER
 test r0,r1
 jnz .sword
 ldi r2,IC_WOOD
 ldi r1,ITM_SWORD
 test r0,r1
 jz .shards
.sword:
 ldi r0,12
 ldi r1,1
 call hud_icon
.shards:
 ; the four pieces of the Sunstone
 ldi r0,16
 ldi r1,1
 ldi r2,s_shards
 ldi r3,0
 call hud_text
 ldi r7,0
.shard:
 mov r0,r7
 ldi r1,16
 add r0,r1
 ldi r1,2
 ldi r2,T_SHARD1
 lv r3,SHARDS
 cmp r7,r3
 jnc .have
 ldi r2,T_SHARD0
.have:
 call hud_put
 inc r7
 ldi r0,4
 cmp r7,r0
 jnz .shard
 ; life
 ldi r0,26
 ldi r1,0
 ldi r2,s_life
 ldi r3,HILITE-32
 call hud_text
 lv r6,HPMAX
 ldi r0,1
 shr r6,r0
 ldi r7,0
.heart:
 mov r0,r7
 ldi r1,10
 mod r0,r1
 ldi r1,25
 add r0,r1
 mov r1,r7
 ldi r2,10
 div r1,r2
 inc r1
 mov r2,r7
 add r2,r2
 lv r3,HP
 ldi r4,T_EMPTY
 cmp r2,r3
 jc .put
 ldi r4,T_HALF
 inc r2
 cmp r2,r3
 jc .put
 ldi r4,T_HEART
.put:
 mov r2,r4
 push r6
 call hud_put
 pop r6
 inc r7
 cmp r7,r6
 jnz .heart
 ldi r7,16
 ldi r0,1
 sv r0,HUDDIRTY
 ret

; r0 = a B item number (1 bombs, 2 bow, 3 lantern, 4 potion). Returns r2 =
; its icon, or 0.
bsel_icon:
 add r0,r0
 mov r2,r0
 ldi r3,0
 lpm r2,[r2],bsel_icons
 ret
bsel_icons:
.word 0,IC_BOMBS,IC_BOW,IC_LANTERN,IC_POTION

; r0 = 1 if B item r0 is owned.
bsel_owned:
 ldi r1,1
 cmp r0,r1
 jnz .bow
 lv r0,ITEMS
 ldi r1,ITM_BOMBS
 and r0,r1
 ret
.bow:
 ldi r1,2
 cmp r0,r1
 jnz .lantern
 lv r0,ITEMS
 ldi r1,ITM_BOW
 and r0,r1
 ret
.lantern:
 ldi r1,3
 cmp r0,r1
 jnz .potion
 lv r0,ITEMS
 ldi r1,ITM_LANTERN
 and r0,r1
 ret
.potion:
 lv r0,POTIONS
 ret

; ------------------------------------------------------------ dialog
; Open a text box with PRAM string r0, typed out a letter at a time.
show_dialog:
 sv r0,DLGP
 ldi r0,0
 sv r0,DLGN
 ldi r0,4
 sv r0,DLGCOL
 ldi r0,17
 sv r0,DLGROW
 ldi r0,2
 ldi r1,15
 ldi r2,36
 ldi r3,9
 call hud_box
 ldi r0,GS_DIALOG
 jmp set_state

do_dialog:
 lv r0,DLGN
 test r0,r0
 jnz .wait
 lv r0,EDGES
 ldi r1,ED_A|ED_OK
 test r0,r1
 jz .type
 ; a press shows the rest at once
.all:
 call dialog_char
 lv r0,DLGN
 test r0,r0
 jz .all
 ret
.type:
 lv r0,FRAME
 ldi r1,1
 test r0,r1
 jnz .done
 call dialog_char
 lv r0,DLGN
 test r0,r0
 jnz .done
 jmp sfx_type
.wait:
 lv r0,EDGES
 ldi r1,ED_A|ED_OK|ED_B
 test r0,r1
 jz .done
 call hud_clear_overlay
 ldi r0,45
 sv r0,MSGT
 ldi r0,GS_PLAY
 jmp set_state
.done:
 ret

dialog_char:
 lv r6,DLGP
 ldi r7,0
 lpmb r2,[r6]
 ldi r7,16
 inc r6
 sv r6,DLGP
 test r2,r2
 jnz .c
 ldi r0,1
 sv r0,DLGN
 ret
.c:
 ldi r0,124
 cmp r2,r0
 jnz .put
 ldi r0,4
 sv r0,DLGCOL
 lv r0,DLGROW
 inc r0
 inc r0
 sv r0,DLGROW
 ret
.put:
 lv r0,DLGCOL
 lv r1,DLGROW
 call hud_put
 lv r0,DLGCOL
 inc r0
 sv r0,DLGCOL
 ldi r0,1
 sv r0,HUDDIRTY
 ret

; ------------------------------------------------------------ inventory
open_menu:
 ldi r0,GS_MENU
 call set_state
 call sfx_tick
 jmp menu_draw

menu_draw:
 ldi r0,1
 ldi r1,3
 ldi r2,38
 ldi r3,22
 call hud_box
 ldi r1,4
 ldi r2,s_inventory
 ldi r3,HILITE-32
 call hud_center
 ; the four B items
 ldi r7,1
.slot:
 mov r0,r7
 call bsel_owned
 mov r6,r7
 dec r6
 ldi r1,6
 mul r6,r1
 ldi r1,9
 add r6,r1
 test r0,r0
 jz .empty
 mov r0,r7
 call bsel_icon
 mov r0,r6
 ldi r1,6
 call hud_icon
 jmp .cursor
.empty:
 mov r0,r6
 ldi r1,7
 ldi r2,46
 call hud_put
 inc r0
 call hud_put
.cursor:
 lv r0,BSEL
 cmp r0,r7
 jnz .next
 mov r0,r6
 dec r0
 ldi r1,7
 ldi r2,T_CURSOR_L
 call hud_put
 inc r0
 inc r0
 inc r0
 ldi r2,T_CURSOR_R
 call hud_put
.next:
 inc r7
 ldi r0,5
 cmp r7,r0
 jnz .slot
 ldi r7,16
 ldi r0,7
 ldi r1,9
 ldi r2,s_mbombs
 ldi r3,0
 call hud_text
 ldi r0,14
 ldi r1,9
 ldi r2,s_mbow
 ldi r3,0
 call hud_text
 ldi r0,18
 ldi r1,9
 ldi r2,s_mlantern
 ldi r3,0
 call hud_text
 ldi r0,25
 ldi r1,9
 ldi r2,s_mpotion
 ldi r3,0
 call hud_text
 ; potions held
 lv r2,POTIONS
 ldi r0,29
 ldi r1,8
 ldi r3,1
 call hud_num
 ; map of where you are
 ldi r1,11
 ldi r2,s_map
 ldi r3,HILITE-32
 call hud_center
 call menu_map
 ldi r1,22
 ldi r2,s_menuhelp
 ldi r3,0
 jmp hud_center

; The screens of this area, as a grid: visited, unvisited, and here.
menu_map:
 lv r0,AKIND
 ldi r1,2
 cmp r0,r1
 jz .done
 lv r0,AREASW
 ldi r1,40
 sub r1,r0
 ldi r0,1
 shr r1,r0
 sv r1,TMP2
 ldi r7,0
.loop:
 lv r0,AREASW
 lv r1,AREASH
 mul r0,r1
 cmp r7,r0
 jc .done
 mov r0,r7
 call screen_exists
 ldi r6,T_ROOM_NONE
 test r0,r0
 jz .put
 ; visited?
 lv r4,AREA
 ldi r0,6
 shl r4,r0
 add r4,r7
 ldi r0,ROOMST&65535
 add r4,r0
 ldi r5,16
 ldb r0,[r4]
 ldi r6,T_ROOM0
 ldi r1,8
 test r0,r1
 jz .put
 ldi r6,T_ROOM1
 lv r0,SCRIDX
 cmp r0,r7
 jnz .put
 ldi r6,T_ROOM_HERE
.put:
 mov r0,r7
 lv r1,AREASW
 mod r0,r1
 lv r1,TMP2
 add r0,r1
 mov r1,r7
 lv r2,AREASW
 div r1,r2
 ldi r2,13
 add r1,r2
 mov r2,r6
 call hud_put
 inc r7
 jmp .loop
.done:
 ldi r7,16
 ret

do_menu:
 lv r0,EDGES
 ldi r1,ED_MENU|ED_PAUSE|ED_A
 test r0,r1
 jz .move
 call hud_clear_overlay
 call hud_draw
 ldi r0,GS_PLAY
 jmp set_state
.move:
 ldi r1,ED_LEFT
 test r0,r1
 jz .right
 ldi r6,-1
 jmp .step
.right:
 ldi r1,ED_RIGHT
 test r0,r1
 jz .done
 ldi r6,1
.step:
 ; to the next owned item, if any
 lv r7,BSEL
 ldi r0,4
 sv r0,TMP3
.try:
 add r7,r6
 test r7,r7
 jg .lo
 ldi r7,4
.lo:
 ldi r0,4
 cmp r0,r7
 jc .hi
 ldi r7,1
.hi:
 mov r0,r7
 call bsel_owned
 test r0,r0
 jnz .found
 lv r0,TMP3
 dec r0
 sv r0,TMP3
 jnz .try
 ldi r7,16
 ret
.found:
 sv r7,BSEL
 ldi r7,16
 call sfx_tick
 call menu_draw
 jmp hud_draw
.done:
 ret

; ------------------------------------------------------------ boxes
hud_paused:
 ldi r0,9
 ldi r1,9
 ldi r2,22
 ldi r3,7
 call hud_box
 ldi r1,10
 ldi r2,s_paused
 ldi r3,HILITE-32
 call hud_center
 ldi r1,12
 ldi r2,s_resume
 ldi r3,0
 call hud_center
 ldi r1,13
 ldi r2,s_savequit
 ldi r3,0
 jmp hud_center

hud_gameover:
 ldi r0,9
 ldi r1,9
 ldi r2,22
 ldi r3,8
 call hud_box
 ldi r1,10
 ldi r2,s_gameover
 ldi r3,HILITE-32
 call hud_center
 lv r0,MENUSEL
 ldi r3,HILITE-32
 test r0,r0
 jz .a
 ldi r3,0
.a:
 ldi r1,12
 ldi r2,s_continue
 call hud_center
 lv r0,MENUSEL
 ldi r3,0
 test r0,r0
 jz .b
 ldi r3,HILITE-32
.b:
 ldi r1,14
 ldi r2,s_saveandquit
 jmp hud_center

; ------------------------------------------------------------ title
enter_title:
 ldi r0,GS_TITLE
 call set_state
 ldi r0,0
 sv r0,TITLESEL
 lv r0,HASSAVE
 test r0,r0
 jz .new
 ldi r0,1
 sv r0,TITLESEL
.new:
 call ents_clear
 ldi r0,MU_TITLE
 call play_music
 jmp title_draw

title_draw:
 ldi r0,0
 ldi r1,0
 ldi r2,40
 ldi r3,25
 ldi r6,BLANK
 call hud_fill
 ; the logo
 ldi r6,0
.ly:
 ldi r7,0
.lx:
 mov r4,r6
 ldi r0,TITLE_LW
 mul r4,r0
 add r4,r7
 add r4,r4
 ldi r0,TITLE_LOGO&65535
 add r4,r0
 ldi r5,16
 ld r2,[r4]
 ldi r0,(40-TITLE_LW)>>1
 add r0,r7
 mov r1,r6
 ldi r3,3
 add r1,r3
 push r6
 call hud_put
 pop r6
 inc r7
 ldi r0,TITLE_LW
 cmp r7,r0
 jnz .lx
 inc r6
 ldi r0,TITLE_LH
 cmp r6,r0
 jnz .ly
 ; the sun beneath it
 ldi r6,0
.sy:
 ldi r7,0
.sx:
 mov r4,r6
 add r4,r4
 add r4,r4
 add r4,r7
 add r4,r4
 ldi r0,TITLE_SUN&65535
 add r4,r0
 ldi r5,16
 ld r2,[r4]
 mov r0,r7
 ldi r1,18
 add r0,r1
 mov r1,r6
 ldi r3,9
 add r1,r3
 push r6
 call hud_put
 pop r6
 inc r7
 ldi r0,4
 cmp r7,r0
 jnz .sx
 inc r6
 ldi r0,4
 cmp r6,r0
 jnz .sy
 ldi r7,16
 ; choices
 lv r0,TITLESEL
 ldi r3,HILITE-32
 test r0,r0
 jz .a
 ldi r3,0
.a:
 ldi r1,15
 ldi r2,s_newquest
 call hud_center
 lv r0,HASSAVE
 test r0,r0
 jz .foot
 lv r0,TITLESEL
 ldi r3,0
 test r0,r0
 jz .b
 ldi r3,HILITE-32
.b:
 ldi r1,17
 ldi r2,s_continue
 call hud_center
.foot:
 ldi r1,21
 ldi r2,s_titlehelp
 ldi r3,0
 call hud_center
 ldi r1,23
 ldi r2,s_byline
 ldi r3,0
 jmp hud_center

do_title:
 lv r0,EDGES
 ldi r1,ED_PAUSE
 test r0,r1
 jz .keys
 jmp quit_game
.keys:
 ldi r1,ED_UP|ED_DOWN
 test r0,r1
 jz .ok
 lv r1,HASSAVE
 test r1,r1
 jz .ok
 lv r1,TITLESEL
 ldi r2,1
 xor r1,r2
 sv r1,TITLESEL
 call sfx_tick
 jmp title_draw
.ok:
 ldi r1,ED_OK|ED_A
 test r0,r1
 jz .done
 call hud_clear_all
 lv r0,TITLESEL
 test r0,r0
 jz new_game
 jmp load_game
.done:
 ret

; ------------------------------------------------------------ the end
hud_ending:
 ldi r0,0
 ldi r1,3
 ldi r2,40
 ldi r3,22
 ldi r6,BLANK
 call hud_fill
 ldi r1,6
 ldi r2,s_end1
 ldi r3,HILITE-32
 call hud_center
 ldi r0,5
 ldi r1,9
 ldi r2,s_end2
 ldi r3,0
 call hud_text
 ldi r1,19
 ldi r2,s_theend
 ldi r3,HILITE-32
 call hud_center
 ldi r0,MU_ENDING
 jmp play_music

do_end:
 lv r0,STATE_T
 ldi r1,120
 cmp r0,r1
 jnc .done
 lv r0,EDGES
 ldi r1,ED_OK|ED_A|ED_PAUSE
 test r0,r1
 jz .done
 call hud_clear_all
 ldi r0,1
 sv r0,HASSAVE
 jmp enter_title
.done:
 ret
