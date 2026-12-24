; Apex Circuit, an original pseudo-3D racer for FM-16.
;
; The road is tilemap 0 drawn with one inverse matrix per screen line, so
; Prism does the perspective. Each frame Core 0 integrates the track's
; curvature from the camera outward, writes 121 line matrices and up to 40
; scaled sprites into DRAM, and DMAs them into the bank Prism is not reading.
; The sky is a per-line palette gradient, the mountains are tilemap 1 and the
; HUD is drawn into the framebuffer by a Prism command list.
;
; Registers: r10:r11 = 0x100000 (variables), r12:r13 = F20000 (MODEL),
; r14:r15 = stack. Subroutines may change r0-r6 and preserve r7-r9.

.include "consts.inc"
.include "options.inc"
.equ DRAM,0x100000
.equ ART_LBA,200
.equ PLAYER_D,260
.equ NSCENE,40
.equ NSPR,44
; VRAM offsets
.equ DESC_A,0x0000
.equ DESC_B,0x0400
.equ TILEDESC,0x0800
.equ LISTV,0x0900
.equ SMAT_A,0x6000
.equ SMAT_B,0x6800
.equ MSGMAT,0x7000
.equ MSGBUF,0x7400
; DRAM staging, low words in bank 0x11
.equ STGH,0x11
.equ ROADSTG,0x0000
.equ DESCSTG,0x1000
.equ SMATSTG,0x1400
.equ TILESTG,0x1C00
.equ MISCSTG,0x1D00
.equ LISTBUF,0x2000
.equ ROADBYTES,DY_MAX*24+24
; states and modes
.equ ST_TITLE,0
.equ ST_COUNT,1
.equ ST_DRIVE,2
.equ ST_QRESULT,3
.equ ST_FINISH,4
.equ ST_TIMEUP,5
.equ ST_OVER,6
.equ MD_ATTRACT,0
.equ MD_QUAL,1
.equ MD_RACE,2
.equ RACE_LAPS,3
; input
.equ IN_GAS,1
.equ IN_BRAKE,2
.equ IN_LEFT,4
.equ IN_RIGHT,8
.equ ED_GEAR,1
.equ ED_START,2
.equ ED_PAUSE,4
.equ ED_QUIT,8
; sprite flags: enable, 64 wide, 32 or 64 tall, priority 1
.equ SF_CAR,0x0159
.equ SF_TALL,0x0179
.equ SF_MSG,0x03B9
; speeds in texels per frame, 8.8
.equ LO_TOP,1536
.equ HI_TOP,2816
.equ CRASH_FRAMES,120
.equ MASTER_VOL,200

.include "vars.inc"

.section PRAM
start:
 ldi r12,0
 ldi r13,MODEL>>16
 ldi r10,0
 ldi r11,16
 ldi r14,0xF000
 ldi r15,0x13
 ldi r0,0
 st r0,[r12],CURSOR-MODEL
 st r0,[r12],TILE_COUNT-MODEL
 st r0,[r12],SPRITE_COUNT-MODEL
 st r0,[r12],RASTER_SLOTS-MODEL
 call load_palette
 call clear_screen
 call load_art
 call init_video
 call wait_fanfare
 call init_sound
 call load_top
 call enter_title
main_loop:
 ldi r0,128
 st r0,[r12],ACK0-MODEL
 wait 128
 call present
 call read_input
 call update
 call build_road
 call build_sprites
 call upload
 call sound_frame
 call build_hud
 ld r0,[r10],BANK-DRAM
 ldi r1,1
 xor r0,r1
 st r0,[r10],BANK-DRAM
 ld r0,[r10],FRAME-DRAM
 inc r0
 st r0,[r10],FRAME-DRAM
 jmp main_loop

fatal:
 int 1

; ------------------------------------------------------------ startup
load_palette:
 ldi r0,0
 st r0,[r12],PAL-MODEL
 ldi r2,PALETTE&65535
 ldi r3,PALETTE>>16
 ldi r4,256
lpal_loop:
 lpm r0,[r2]
 st r0,[r12],COLOR-MODEL
 inc r2
 inc r2
 dec r4
 jnz lpal_loop
 ret

clear_screen:
 ldi r0,1
 st r0,[r12],MODE-MODEL
 ldi r0,0
 st r0,[r12],STRIDE-MODEL
 call list_begin
 ldi r0,0
 ldi r1,1
 ldi r2,320
 ldi r3,HORIZON+1
 ldi r6,1
 call list_fill
 ldi r0,(HORIZON+1)*320
 ldi r1,1
 ldi r2,320
 ldi r3,199-HORIZON
 ldi r6,2
 call list_fill
 ldi r0,MSGBUF
 ldi r1,0
 ldi r2,64
 ldi r3,32
 ldi r6,0
 call list_fill
 call list_submit_wait
 ldi r0,0
 st r0,[r12],FRONT-MODEL
 ldi r0,1
 st r0,[r12],FRONT_H-MODEL
 ret

; Stream ART.BIN, the first resource after BOOT.EXE, into VRAM at 0x20000.
load_art:
 ld r0,[r12],MEDIA-MODEL
 ldi r1,1
 test r0,r1
 jz fatal
 ldi r0,1
 st r0,[r12],CHANNEL-MODEL
 ldi r0,ART_LBA
 st r0,[r12],LBA-MODEL
 ldi r0,ART_SECTORS
 st r0,[r12],SECTORS-MODEL
 ldi r0,0
 st r0,[r12],SECTORS_H-MODEL
 st r0,[r12],TARGET-MODEL
 ldi r0,0x20+(ART_BASE>>16)
 st r0,[r12],TARGET_H-MODEL
 ldi r0,512
 st r0,[r12],ACK0-MODEL
 ldi r0,0x1001
 st r0,[r12],DISK-MODEL
la_wait:
 wait 512
 ldi r0,512
 st r0,[r12],ACK0-MODEL
 ld r0,[r12],DISK_STATUS-MODEL
 ldi r1,1
 cmp r0,r1
 jz la_wait
 ldi r1,2
 cmp r0,r1
 jnz fatal
 ret

init_video:
 ; tilemap descriptors: road (map 0) and mountains (map 1)
 ldi r4,TILESTG
 ldi r5,STGH
 ldi r0,0x0005
 st r0,[r4],0
 st r0,[r4],16
 ldi r0,0
 st r0,[r4],2
 st r0,[r4],4
 st r0,[r4],18
 ldi r0,-40
 st r0,[r4],20
 ldi r0,ROAD_MAP&65535
 st r0,[r4],6
 ldi r0,ROAD_MAP>>16
 st r0,[r4],8
 ldi r0,ROAD_TILES&65535
 st r0,[r4],10
 ldi r0,ROAD_TILES>>16
 st r0,[r4],12
 ldi r0,ROAD_MAP_W+256*ROAD_MAP_H
 st r0,[r4],14
 ldi r0,MOUNT_MAP&65535
 st r0,[r4],22
 ldi r0,MOUNT_MAP>>16
 st r0,[r4],24
 ldi r0,MOUNT_TILES&65535
 st r0,[r4],26
 ldi r0,MOUNT_TILES>>16
 st r0,[r4],28
 ldi r0,MOUNT_MAP_W+256*MOUNT_MAP_H
 st r0,[r4],30
 call upload_tiles
 ldi r0,TILEDESC
 st r0,[r12],TILES-MODEL
 ldi r0,0
 st r0,[r12],TILES_H-MODEL
 st r0,[r12],TILE0_KEY-MODEL
 st r0,[r12],TILE1_KEY-MODEL
 st r0,[r12],TILE0_STRIDE-MODEL
 st r0,[r12],TILE1_STRIDE-MODEL
 ; road line matrices: constant horizontal scale, the rest per frame
 ldi r0,ROADSTG
 ldi r1,ROADBYTES
 call zero_stg
 ldi r4,ROADSTG
 ldi r5,STGH
 ldi r2,DY_MAX*2
 ldi r3,16
iv_road:
 ld r0,[r2],ALO-DRAM
 st r0,[r4],0
 ld r0,[r2],AHI-DRAM
 st r0,[r4],2
 ldi r0,24
 add r4,r0
 dec r2
 dec r2
 ldi r0,DY_MIN*2
 cmp r2,r0
 jge iv_road
 ; the blank matrix samples far outside the road texture
 ldi r4,ROADSTG+DY_MAX*24
 ldi r0,-30000
 st r0,[r4],10
 ldi r0,ROADSTG
 ldi r1,STGH
 ldi r2,ROADMAT_A
 ldi r3,0x20
 ldi r4,ROADBYTES
 call dma2
 ldi r0,ROADSTG
 ldi r1,STGH
 ldi r2,ROADMAT_B
 ldi r3,0x20
 ldi r4,ROADBYTES
 call dma2
 ; message sprites show their art at double size
 ldi r4,MISCSTG
 ldi r5,STGH
 ldi r0,0x8000
 st r0,[r4],0
 st r0,[r4],16
 ldi r0,0
 st r0,[r4],2
 st r0,[r4],4
 st r0,[r4],6
 st r0,[r4],12
 st r0,[r4],14
 st r0,[r4],18
 ldi r0,0xC000
 st r0,[r4],8
 st r0,[r4],20
 ldi r0,0xFFFF
 st r0,[r4],10
 st r0,[r4],22
 ldi r0,MISCSTG
 ldi r1,STGH
 ldi r2,MSGMAT
 ldi r3,0x20
 ldi r4,24
 call dma2
 ; empty sprite tables in both banks
 ldi r0,DESCSTG
 ldi r1,NSPR*16
 call zero_stg
 ldi r0,DESCSTG
 ldi r1,STGH
 ldi r2,DESC_A
 ldi r3,0x20
 ldi r4,NSPR*16
 call dma2
 ldi r0,DESCSTG
 ldi r1,STGH
 ldi r2,DESC_B
 ldi r3,0x20
 ldi r4,NSPR*16
 call dma2
 ldi r0,DESC_A
 st r0,[r12],SPRITES-MODEL
 ldi r0,0
 st r0,[r12],SPRITES_H-MODEL
 ldi r0,4
 st r0,[r12],SPRITE_COUNT-MODEL
 ldi r0,RASTER_A&65535
 st r0,[r12],RASTER-MODEL
 ldi r0,RASTER_A>>16
 st r0,[r12],RASTER_H-MODEL
 ldi r0,2
 st r0,[r12],RASTER_SLOTS-MODEL
 st r0,[r12],TILE_COUNT-MODEL
 ret

; Leave the ROM startup chime alone until it has finished.
wait_fanfare:
 ld r1,[r12],SAMPLES_H-MODEL
 test r1,r1
 jnz wf_done
 ld r1,[r12],SAMPLES-MODEL
 ldi r0,50715
 cmp r1,r0
 jnc wait_fanfare
wf_done:
 ret

; ------------------------------------------------------------ helpers
; r0:r1 = r0 * r1, unsigned. Changes r2-r5.
umul:
 ldi r5,255
 mov r2,r0
 and r2,r5
 mov r3,r1
 and r3,r5
 ldi r5,8
 shr r0,r5
 shr r1,r5
 mov r4,r2
 mul r4,r3
 mul r2,r1
 mul r1,r0
 mul r0,r3
 add r2,r0
 jnc um_nc
 ldi r0,256
 add r1,r0
um_nc:
 mov r0,r2
 shl r0,r5
 shr r2,r5
 add r1,r2
 add r4,r0
 jnc um_nc2
 inc r1
um_nc2:
 mov r0,r4
 ret

; r0:r1 = r0 * r1, signed. Changes r2-r6.
smul:
 ldi r6,0
 test r0,r0
 jge sm_a
 neg r0
 not r6
sm_a:
 test r1,r1
 jge sm_b
 neg r1
 not r6
sm_b:
 call umul
 test r6,r6
 jz sm_done
 not r1
 neg r0
 jnz sm_done
 inc r1
sm_done:
 ret

; DMA 2: r0:r1 source bus address, r2:r3 destination, r4 bytes. Changes r0.
dma2:
 st r0,[r12],D2_SRC-MODEL
 st r1,[r12],D2_SRC_H-MODEL
 st r2,[r12],D2_DST-MODEL
 st r3,[r12],D2_DST_H-MODEL
 st r4,[r12],D2_LEN-MODEL
 ldi r0,0
 st r0,[r12],D2_LEN_H-MODEL
 ldi r0,6
 st r0,[r12],D2_STATUS-MODEL
 ldi r0,32
 st r0,[r12],ACK0-MODEL
 ldi r0,5
 st r0,[r12],D2_CTRL-MODEL
 wait 32
 ret

; Zero r1 bytes (even, nonzero) of staging memory at bank 0x11 offset r0.
zero_stg:
 ldi r5,STGH
 mov r4,r0
 ldi r2,0
zs_loop:
 st r2,[r4]
 inc r4
 inc r4
 dec r1
 dec r1
 jnz zs_loop
 ret

upload_tiles:
 ldi r0,TILESTG
 ldi r1,STGH
 ldi r2,TILEDESC
 ldi r3,0x20
 ldi r4,32
 jmp dma2

; r0 = next pseudo-random word
rand:
 ld r0,[r10],RNG-DRAM
 ldi r1,25173
 mul r0,r1
 ldi r1,13849
 add r0,r1
 st r0,[r10],RNG-DRAM
 ldi r1,5
 shr r0,r1
 ret

; r0 = curvature at track position r0
curv_at:
 ldi r1,5
 shr r0,r1
 ldi r1,0x3FE
 and r0,r1
 mov r2,r0
 ldi r3,16
 ld r0,[r2],CURVTAB-DRAM
 ret

keydown:
 st r0,[r12],KEY_INDEX-MODEL
 ld r0,[r12],KEY_DOWN-MODEL
 ret

; ------------------------------------------------------------ per frame
; Show the bank prepared last frame. The road starts at physical line 158,
; so these writes land well before Prism reads the new tables.
present:
 ld r0,[r10],BANK-DRAM
 test r0,r0
 jnz pr_b
 ldi r1,RASTER_A&65535
 ldi r2,DESC_A
 jmp pr_set
pr_b:
 ldi r1,RASTER_B&65535
 ldi r2,DESC_B
pr_set:
 st r1,[r12],RASTER-MODEL
 ldi r1,RASTER_A>>16
 st r1,[r12],RASTER_H-MODEL
 st r2,[r12],SPRITES-MODEL
 ld r0,[r10],SPRCNT-DRAM
 st r0,[r12],SPRITE_COUNT-MODEL
 ld r0,[r10],BGX-DRAM
 ldi r1,4
 shr r0,r1
 ldi r4,TILESTG
 ldi r5,STGH
 st r0,[r4],18
 jmp upload_tiles

read_input:
 ldi r0,0
 st r0,[r10],EDGES-DRAM
ri_drain:
 ld r0,[r12],KEY-MODEL
 test r0,r0
 jz ri_held
 ldi r1,0x8000
 test r0,r1
 jnz ri_drain
 ldi r2,0
 ldi r1,32
 cmp r0,r1
 jnz ri_k1
 ldi r2,ED_GEAR|ED_START
ri_k1:
 ldi r1,13
 cmp r0,r1
 jnz ri_k2
 ldi r2,ED_START
ri_k2:
 ldi r1,27
 cmp r0,r1
 jnz ri_k3
 ldi r2,ED_PAUSE|ED_QUIT
ri_k3:
 ldi r1,80
 cmp r0,r1
 jnz ri_k4
 ldi r2,ED_PAUSE
ri_k4:
 ldi r1,81
 cmp r0,r1
 jnz ri_k5
 ldi r2,ED_QUIT
ri_k5:
 ldi r1,71
 cmp r0,r1
 jnz ri_k6
 ldi r2,ED_GEAR
ri_k6:
 ldi r1,481
 cmp r0,r1
 jnz ri_k7
 ldi r2,ED_GEAR
ri_k7:
 ld r0,[r10],EDGES-DRAM
 or r0,r2
 st r0,[r10],EDGES-DRAM
 jmp ri_drain
ri_held:
 ldi r6,0
 ldi r0,338
 call keydown
 mov r1,r0
 ldi r0,87
 call keydown
 or r1,r0
 jz ri_h1
 ldi r0,IN_GAS
 or r6,r0
ri_h1:
 ldi r0,337
 call keydown
 mov r1,r0
 ldi r0,83
 call keydown
 or r1,r0
 jz ri_h2
 ldi r0,IN_BRAKE
 or r6,r0
ri_h2:
 ldi r0,336
 call keydown
 mov r1,r0
 ldi r0,65
 call keydown
 or r1,r0
 jz ri_h3
 ldi r0,IN_LEFT
 or r6,r0
ri_h3:
 ldi r0,335
 call keydown
 mov r1,r0
 ldi r0,68
 call keydown
 or r1,r0
 jz ri_h4
 ldi r0,IN_RIGHT
 or r6,r0
ri_h4:
 ; joysticks: up or A accelerates, down or B brakes, C shifts, D pauses
 ld r0,[r12],JOY-MODEL
 ld r1,[r12],JOY2-MODEL
 or r0,r1
 ldi r2,17
 test r0,r2
 jz ri_j1
 ldi r2,IN_GAS
 or r6,r2
ri_j1:
 ldi r2,34
 test r0,r2
 jz ri_j2
 ldi r2,IN_BRAKE
 or r6,r2
ri_j2:
 ldi r2,4
 test r0,r2
 jz ri_j3
 ldi r2,IN_LEFT
 or r6,r2
ri_j3:
 ldi r2,8
 test r0,r2
 jz ri_j4
 ldi r2,IN_RIGHT
 or r6,r2
ri_j4:
 st r6,[r10],INPUT-DRAM
 ld r1,[r10],PREVJOY-DRAM
 st r0,[r10],PREVJOY-DRAM
 not r1
 and r1,r0
 ld r2,[r10],EDGES-DRAM
 ldi r3,16
 test r1,r3
 jz ri_j5
 ldi r3,ED_START
 or r2,r3
ri_j5:
 ldi r3,64
 test r1,r3
 jz ri_j6
 ldi r3,ED_GEAR
 or r2,r3
ri_j6:
 ldi r3,128
 test r1,r3
 jz ri_j7
 ldi r3,ED_PAUSE
 or r2,r3
ri_j7:
 st r2,[r10],EDGES-DRAM
 ret

; DMA this frame's road matrices and sprites into the bank not on screen.
upload:
 ld r0,[r10],BANK-DRAM
 test r0,r0
 jnz up_a
 ldi r2,ROADMAT_B
 ldi r6,DESC_B
 jmp up_go
up_a:
 ldi r2,ROADMAT_A
 ldi r6,DESC_A
up_go:
 ldi r0,ROADSTG
 ldi r1,STGH
 ldi r3,0x20
 ldi r4,ROADBYTES
 call dma2
 mov r2,r6
 ldi r0,DESCSTG
 ldi r1,STGH
 ldi r3,0x20
 ldi r4,NSPR*16
 call dma2
 ld r4,[r10],NMAT-DRAM
 test r4,r4
 jz up_done
 ldi r0,24
 mul r4,r0
 ld r0,[r10],BANK-DRAM
 ldi r2,SMAT_B
 test r0,r0
 jz up_m
 ldi r2,SMAT_A
up_m:
 ldi r0,SMATSTG
 ldi r1,STGH
 ldi r3,0x20
 call dma2
up_done:
 ret

.include "game.inc"
.include "road.inc"
.include "sprites.inc"
.include "hud.inc"
.include "sound.inc"
.include "tables.inc"
.include "strings.inc"
