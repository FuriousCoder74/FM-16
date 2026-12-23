; Beyond the Horizon. Core zero owns all ports and the presentation clock.
.equ SCENE,48
.equ AGE,50
.equ SERIAL,52
.equ PAUSED,54
.equ PREV,56
.equ RESIDUE,58
.equ TABLE,60
.equ LASTJOY,62
.equ HUD,64
.equ ELAPSED,66
.equ BUTTONS_HELD,68
.equ BILLBOARD,48000
ldi r12,0
ldi r13,242
ldi r10,0
ldi r11,16
ldi r0,0
st r0,[r12],CURSOR-MODEL
st r0,[r12],TARGET-MODEL
st r0,[r12],SECTORS_H-MODEL
st r0,[r12],FRONT-MODEL
st r0,[r10],SCENE
st r0,[r10],SERIAL
st r0,[r10],LASTJOY
st r0,[r10],HUD
st r0,[r10],BUTTONS_HELD
st r0,[r10],ELAPSED
ldi r0,ATLAS_LBA
ldi r1,ATLAS_SIZE
ldi r2,ATLAS_BANK
call stream
ldi r0,DUST_LBA
ldi r1,DUST_SIZE
ldi r2,DUST_BANK
call stream
ldi r0,RELIEF_LBA
ldi r1,RELIEF_SIZE
ldi r2,RELIEF_BANK
call stream
ldi r0,WAVES_LBA
ldi r1,WAVES_SIZE
ldi r2,WAVES_BANK
call stream
fanfare:
ld r0,[r12],SAMPLES_H-MODEL
test r0,r0
jnz start_score
ld r0,[r12],SAMPLES-MODEL
ldi r1,51000
cmp r0,r1
jnc fanfare
start_score:
ldi r0,TUNE_LBA
ldi r1,TUNE_SIZE
ldi r2,TUNE_BANK
call stream
ldi r0,0
st r0,[r12],SEQ-MODEL
st r0,[r12],SEQ_H-MODEL
st r0,[r12],V0_MIX-MODEL
st r0,[r12],V1_MIX-MODEL
st r0,[r12],V2_MIX-MODEL
st r0,[r12],V3_MIX-MODEL
st r0,[r12],V0_FILTER-MODEL
st r0,[r12],V1_FILTER-MODEL
st r0,[r12],V2_FILTER-MODEL
st r0,[r12],V3_FILTER-MODEL
st r0,[r12],V0_WAVES-MODEL
ldi r0,1
st r0,[r12],V1_WAVES-MODEL
st r0,[r12],V2_WAVES-MODEL
ldi r0,4
st r0,[r12],V3_WAVES-MODEL
ldi r0,128
st r0,[r12],V0_PAN-MODEL
st r0,[r12],V3_PAN-MODEL
ldi r0,65
st r0,[r12],V1_PAN-MODEL
ldi r0,182
st r0,[r12],V2_PAN-MODEL
ldi r0,100
st r0,[r12],V0_ATTACK-MODEL
st r0,[r12],V1_ATTACK-MODEL
ldi r0,1100
st r0,[r12],V2_ATTACK-MODEL
ldi r0,450
st r0,[r12],V3_ATTACK-MODEL
ldi r0,850
st r0,[r12],V0_RELEASE-MODEL
st r0,[r12],V1_RELEASE-MODEL
ldi r0,2300
st r0,[r12],V2_RELEASE-MODEL
ldi r0,170
st r0,[r12],V3_RELEASE-MODEL
ldi r0,1500
st r0,[r12],V0_SUSTAIN-MODEL
ldi r0,800
st r0,[r12],V1_SUSTAIN-MODEL
st r0,[r12],V2_SUSTAIN-MODEL
ldi r0,420
st r0,[r12],V3_SUSTAIN-MODEL
ldi r0,96
st r0,[r12],MASTER-MODEL
ldi r0,256
st r0,[r12],SEQ_TEMPO-MODEL
ldi r0,1
st r0,[r12],PLAY-MODEL
ldi r0,SOLO
test r0,r0
jnz change_scene
ldi r0,worker
st r0,[r12],BOOT_PC-MODEL
ldi r0,0
st r0,[r12],PC_H-MODEL
st r0,[r12],BOOT_SP-MODEL
ldi r0,19
st r0,[r12],SP_H-MODEL
ldi r0,1
st r0,[r12],CORE_CTL-MODEL

change_scene:
ldi r0,0
st r0,[r12],RASTER_SLOTS-MODEL
st r0,[r12],SPRITE_COUNT-MODEL
st r0,[r12],TILE_COUNT-MODEL
st r0,[r12],PAL-MODEL
st r0,[r10],PAUSED
st r0,[r10],AGE
st r0,[r10],RESIDUE
ldi r1,256
black:
st r0,[r12],COLOR-MODEL
dec r1
jnz black
ld r6,[r10],SCENE
ldi r0,5
cmp r6,r0
jnz check_mean
ldi r0,LIGHT_LBA
ldi r1,LIGHT_SIZE
ldi r2,LIGHT_BANK
call stream
check_mean:
ldi r0,6
cmp r6,r0
jnz loaded
ldi r0,MEAN_LBA
ldi r1,MEAN_SIZE
ldi r2,MEAN_BANK
call stream
loaded:
ldi r0,4
cmp r6,r0
jl bright
ldi r0,1
jmp set_tone
bright:
ldi r0,2
set_tone:
st r0,[r12],V1_WAVES-MODEL
ldi r0,1
st r0,[r12],MODE-MODEL
ldi r0,2
st r0,[r10],P_PAGE
test r6,r6
jz hires
ldi r0,7
cmp r6,r0
jnz lowres
hires:
ldi r0,4
st r0,[r12],MODE-MODEL
ldi r0,12
st r0,[r10],P_PAGE
lowres:
ld r0,[r12],SAMPLES-MODEL
st r0,[r10],PREV
frame_start:
ld r0,[r10],P_PAGE
ldi r1,3
ldi r2,8
cmp r0,r2
jl swap_page
ldi r1,4
swap_page:
xor r0,r1
st r0,[r10],P_PAGE
ld r0,[r10],SERIAL
inc r0
st r0,[r10],SERIAL
ldi r1,1
and r1,r0
ldi r2,12288
mul r1,r2
ldi r2,16384
add r1,r2
st r1,[r10],TABLE
ldi r1,SOLO
test r1,r1
jz dispatch
call planet
call render_job
mov r2,r0
jmp have_list
dispatch:
send r0
call planet
recv r0
ld r1,[r10],SERIAL
cmp r0,r1
jnz failed
recv r2
have_list:
test r2,r2
jz failed
call p3d_submit
test r0,r0
jnz failed
ld r6,[r10],SCENE
ldi r0,4
cmp r6,r0
jz floor_upload
test r6,r6
jz logo_upload
ldi r0,7
cmp r6,r0
jnz reveal
logo_upload:
ldi r2,3200
jmp upload_table
floor_upload:
ldi r2,8000
upload_table:
ld r0,[r10],TABLE
mov r1,r0
call p3d_upload
test r0,r0
jnz failed
reveal:
call p3d_present
ld r0,[r10],TABLE
st r0,[r12],RASTER-MODEL
ldi r1,8000
add r0,r1
st r0,[r12],SPRITES-MODEL
ldi r0,4
cmp r6,r0
jnz no_floor
ldi r0,60600
st r0,[r12],TILES-MODEL
ldi r0,3
st r0,[r12],TILES_H-MODEL
ldi r0,1
st r0,[r12],TILE_COUNT-MODEL
no_floor:
ldi r0,3
cmp r6,r0
jz show_planet
ldi r0,4
cmp r6,r0
jnz no_planet
show_planet:
ldi r0,1
st r0,[r12],SPRITE_COUNT-MODEL
no_planet:
test r6,r6
jz enable_raster
ldi r0,4
cmp r6,r0
jz enable_raster
ldi r0,7
cmp r6,r0
jnz palette_check
enable_raster:
ldi r0,2
st r0,[r12],RASTER_SLOTS-MODEL
palette_check:
ld r0,[r10],AGE
test r0,r0
jnz cycle_check
ldi r2,inks
ldi r3,0
ldi r4,256
st r3,[r12],PAL-MODEL
color_loop:
lpm r0,[r2]
st r0,[r12],COLOR-MODEL
inc r2
inc r2
dec r4
jnz color_loop
cycle_check:
; Cycle only the plasma range. The star and caption inks are separate.
ldi r0,6
cmp r6,r0
jnz inputs
ld r0,[r10],AGE
ldi r1,160
mod r0,r1
add r0,r0
ldi r2,aurora
add r2,r0
ldi r3,0
ldi r4,160
ldi r0,64
st r0,[r12],PAL-MODEL
cycle_ink:
lpm r0,[r2]
st r0,[r12],COLOR-MODEL
inc r2
inc r2
dec r4
jnz cycle_ink

inputs:
ld r0,[r12],VIDEO_ERR-MODEL
ld r1,[r12],SOUND_ERR-MODEL
or r0,r1
jnz failed
ld r0,[r12],KEY-MODEL
test r0,r0
jz joystick
; Suppress key repeats until a break event.
ldi r1,32767
mov r2,r0
and r2,r1
ld r3,[r10],BUTTONS_HELD
cmp r0,r2
jz pressed
cmp r3,r2
jnz inputs
ldi r0,0
st r0,[r10],BUTTONS_HELD
jmp inputs
pressed:
cmp r0,r3
jz inputs
st r0,[r10],BUTTONS_HELD
ldi r1,335
cmp r0,r1
jz forward
ldi r1,336
cmp r0,r1
jz backward
ldi r1,27
cmp r0,r1
jz restart
ldi r1,72
cmp r0,r1
jz toggle_hud
ldi r1,32
cmp r0,r1
jz toggle_pause
ldi r1,13
cmp r0,r1
jnz inputs
toggle_pause:
ld r0,[r10],PAUSED
ldi r1,1
xor r0,r1
st r0,[r10],PAUSED
jmp inputs
toggle_hud:
ld r0,[r10],HUD
ldi r1,1
xor r0,r1
st r0,[r10],HUD
jmp inputs
joystick:
ld r0,[r12],JOY-MODEL
ld r1,[r10],LASTJOY
st r0,[r10],LASTJOY
not r1
and r0,r1
ldi r1,8
test r0,r1
jnz forward
ldi r1,4
test r0,r1
jnz backward
ld r0,[r12],SAMPLES-MODEL
ld r1,[r10],PREV
st r0,[r10],PREV
sub r0,r1
ld r1,[r10],PAUSED
test r1,r1
jz running
ldi r0,128
st r0,[r12],ACK0-MODEL
wait 128
jmp inputs
running:
; Two sample units per audio frame. One refresh is exactly 735 units.
add r0,r0
ld r1,[r10],RESIDUE
add r0,r1
mov r1,r0
ldi r2,735
mod r1,r2
st r1,[r10],RESIDUE
div r0,r2
st r0,[r10],ELAPSED
ld r1,[r10],AGE
add r1,r0
st r1,[r10],AGE
ld r0,[r10],SCENE
add r0,r0
ldi r2,durations
ldi r3,0
add r2,r0
lpm r0,[r2]
cmp r1,r0
jl frame_start
forward:
ld r0,[r10],SCENE
inc r0
jmp select_scene
backward:
ld r0,[r10],SCENE
dec r0
jmp select_scene
restart:
ldi r0,0
select_scene:
ldi r1,7
and r0,r1
st r0,[r10],SCENE
jmp change_scene
durations:
.word 480,900,1080,1080,1200,1200,900,600

stream:
st r0,[r12],LBA-MODEL
st r1,[r12],SECTORS-MODEL
st r2,[r12],TARGET_H-MODEL
ldi r0,1
st r0,[r12],CHANNEL-MODEL
ldi r1,512
st r1,[r12],ACK0-MODEL
st r0,[r12],DISK-MODEL
wait 512
ld r0,[r12],DISK_STATUS-MODEL
ldi r1,2
cmp r0,r1
jnz failed
ret
failed:
ldi r7,0xdead
int 1
