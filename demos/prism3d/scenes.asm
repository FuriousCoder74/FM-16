worker:
ldi r10,0
ldi r11,16
job:
recv r0
push r0
call render_job
pop r1
send r1
send r0
jmp job
render_job:
ldi r8,P_LIST
ldi r9,16
ld r6,[r10],SCENE
test r6,r6
jz card
ldi r0,7
cmp r6,r0
jz card
; Two strips of the same star texture drift through the viewport.
ldi r0,dust_copy
call p3d_blit
ld r0,[r10],AGE
ldi r1,2
shr r0,r1
ldi r1,320
mod r0,r1
test r0,r0
jz dust_done
st r0,[r8],-6
sub r1,r0
st r1,[r8],-12
push r0
push r1
ldi r0,dust_copy
call p3d_blit
pop r1
pop r0
st r1,[r8],-16
st r0,[r8],-12
dust_done:
ldi r0,4
cmp r6,r0
jz flight
ldi r0,5
cmp r6,r0
jz laboratory
ldi r0,6
cmp r6,r0
jz plasma
ldi r0,160
st r0,[r10],P_CX
ldi r0,100
st r0,[r10],P_CY
ld r0,[r10],AGE
ldi r1,112
mul r0,r1
call p3d_sin
ldi r1,9
sar r0,r1
ldi r1,151
add r0,r1
st r0,[r10],P_DEPTH
ld r0,[r10],AGE
ldi r1,201
mul r0,r1
ld r1,[r10],AGE
ldi r2,67
mul r1,r2
call p3d_euler
ldi r0,0
st r0,[r10],P_WIRE
ldi r0,3
cmp r6,r0
jz orbital
ldi r0,1
cmp r6,r0
jnz solid
st r0,[r10],P_WIRE
ldi r0,box
jmp sculpture
solid:
ldi r0,diamond
sculpture:
ld r1,[r10],AGE
ldi r2,310
cmp r1,r2
jl shape
ldi r0,spire
ld r2,[r10],P_WIRE
test r2,r2
jz pointed
ldi r0,halo
pointed:
ldi r2,620
cmp r1,r2
jl shape
ldi r0,delta
shape:
call p3d_mesh
test r0,r0
jnz rejected
jmp caption
orbital:
ldi r0,halo
call p3d_mesh
test r0,r0
jnz rejected
ld r0,[r10],AGE
ldi r1,236
mul r0,r1
push r0
call p3d_sin
ldi r1,128
div.s r0,r1
ldi r1,160
add r0,r1
st r0,[r10],P_CX
pop r0
call p3d_cos
ldi r1,288
div.s r0,r1
ldi r1,100
add r0,r1
st r0,[r10],P_CY
ldi r0,satellite
call p3d_mesh
test r0,r0
jnz rejected
jmp caption
flight:
ld r0,[r10],AGE
ldi r1,89
mul r0,r1
call p3d_sin
mov r1,r0
ldi r2,1
sar r1,r2
ldi r2,10
sar r0,r2
ldi r2,88
add r0,r2
ld r2,[r10],AGE
neg r2
ld r3,[r10],TABLE
call p3d_floor
jmp caption

laboratory:
ldi r0,material
call p3d_blit
ldi r0,lamp
call p3d_blit
ld r0,[r10],AGE
ldi r1,3
shr r0,r1
ldi r1,31
and r0,r1
st r0,[r8],-6
ldi r0,normals
call p3d_blit
ldi r0,shade
call p3d_blit
ldi r0,mist
call p3d_blit
ldi r0,glow
call p3d_blit
ld r0,[r10],AGE
ldi r1,190
mul r0,r1
call p3d_sin
ldi r1,9
sar r0,r1
ld r1,[r8],-16
add r0,r1
st r0,[r8],-16
; Water: mirror groups of four rows into the lake with sinusoidal shear.
ldi r6,0
reflection:
ldi r0,water
call p3d_blit
ld r0,[r10],P_PAGE
st r0,[r8],-4
mov r0,r6
ldi r1,1280
mul r0,r1
ld r1,[r8],-6
sub r1,r0
st r1,[r8],-6
ld r1,[r8],-16
add r1,r0
push r1
mov r0,r6
ldi r1,6100
mul r0,r1
ld r1,[r10],AGE
ldi r2,472
mul r1,r2
add r0,r1
call p3d_sin
ldi r1,12
sar r0,r1
pop r1
add r0,r1
st r0,[r8],-16
inc r6
ldi r0,12
cmp r6,r0
jl reflection
ldi r0,tint
call p3d_blit
ldi r0,submerge
call p3d_blit
jmp caption
plasma:
ldi r0,wave_a
call p3d_blit
ld r0,[r10],AGE
ldi r1,147
mul r0,r1
push r0
call p3d_sin
ldi r1,9
sar r0,r1
ldi r1,32+60*256
add r0,r1
st r0,[r8],-6
pop r0
call p3d_cos
ldi r1,300
div.s r0,r1
ldi r1,60
add r0,r1
ldi r1,8
shl r0,r1
; Ripple seventeen eight-line strips independently through the second wave.
mov r6,r0
ldi r7,0
wave_strip:
ldi r0,wave_b
call p3d_blit
mov r0,r7
ldi r1,2867
mul r0,r1
ld r1,[r10],AGE
ldi r2,288
mul r1,r2
add r0,r1
call p3d_sin
ldi r1,9
sar r0,r1
ldi r1,32
add r0,r1
add r0,r6
st r0,[r8],-6
ldi r0,2048
add r6,r0
mov r0,r7
ldi r1,2560
mul r0,r1
ld r1,[r8],-16
add r0,r1
st r0,[r8],-16
inc r7
ldi r0,17
cmp r7,r0
jl wave_strip
jmp caption

card:
ldi r0,card_clear
call p3d_blit
; High-resolution wordmarks with animated scanline ink.
ldi r0,logo
call p3d_blit
ldi r0,640
st r0,[r8],-8
ldi r0,134+108*640-65536
st r0,[r8],-16
ld r0,[r10],P_PAGE
inc r0
st r0,[r8],-14
ldi r0,subtitle
call p3d_blit
ldi r0,640
st r0,[r8],-8
ldi r0,159+217*640-131072
st r0,[r8],-16
ld r0,[r10],P_PAGE
inc r0
inc r0
st r0,[r8],-14
ldi r0,credit
call p3d_blit
ldi r0,640
st r0,[r8],-8
ldi r0,183+54*640
st r0,[r8],-16
test r6,r6
jnz acknowledgments
; Vanishing point rays and advancing phosphor bars below the title.
ldi r6,-960
rays:
ldi r0,ray
call p3d_blit
ld r0,[r10],P_PAGE
inc r0
inc r0
st r0,[r8],-14
st r6,[r8]
ldi r0,140
st r0,[r8],2
ldi r0,4
add r8,r0
ldi r0,128
add r6,r0
ldi r0,1664
cmp r6,r0
jl rays
ldi r6,0
rungs:
ldi r0,ray
call p3d_blit
ld r0,[r10],P_PAGE
inc r0
inc r0
st r0,[r8],-14
ldi r0,0
st r0,[r8],-4
ldi r0,639
st r0,[r8]
ld r0,[r10],AGE
add r0,r6
ldi r1,127
and r0,r1
mul r0,r0
ldi r1,7
shr r0,r1
st r0,[r8],-2
st r0,[r8],2
ldi r0,4
add r8,r0
ldi r0,16
add r6,r0
ldi r0,128
cmp r6,r0
jl rungs
jmp bands
acknowledgments:
ldi r0,sign
call p3d_blit
ldi r0,640
st r0,[r8],-8
ldi r0,141+274*640-131072
st r0,[r8],-16
ld r0,[r10],P_PAGE
inc r0
inc r0
st r0,[r8],-14
ldi r0,again
call p3d_blit
ldi r0,640
st r0,[r8],-8
ldi r0,195+336*640-196608
ld r1,[r10],AGE
ldi r2,5
shr r1,r2
ldi r2,640
mul r1,r2
sub r0,r1
st r0,[r8],-16
ld r0,[r10],P_PAGE
ldi r1,3
add r0,r1
st r0,[r8],-14
bands:
ld r4,[r10],TABLE
ldi r5,16
ldi r6,0
ld r7,[r10],AGE
band_row:
ldi r0,511
st r0,[r4]
mov r0,r6
add r0,r7
ldi r1,255
and r0,r1
add r0,r0
ldi r2,rainbow
ldi r3,0
add r2,r0
lpm r0,[r2]
st r0,[r4],2
ldi r0,256
st r0,[r4],4
mov r0,r6
ldi r1,148
mul r0,r1
mov r1,r7
ldi r2,196
mul r1,r2
sub r0,r1
call p3d_sin
ldi r1,11
sar r0,r1
ldi r1,9
add r0,r1
ldi r1,0x0821
mul r0,r1
ldi r1,0x0009
add r0,r1
st r0,[r4],6
ldi r0,8
add r4,r0
inc r6
ldi r0,400
cmp r6,r0
jl band_row
jmp ready

caption:
ld r0,[r10],SCENE
add r0,r0
ldi r2,tags
ldi r3,0
add r2,r0
lpm r0,[r2]
call p3d_blit
ldi r0,3210
st r0,[r8],-16
ld r0,[r10],HUD
test r0,r0
jz ready
ldi r0,meter
call p3d_blit
ld r0,[r10],ELAPSED
test r0,r0
jnz have_time
inc r0
have_time:
ldi r1,8
mul r0,r1
st r0,[r8],-12
ready:
jmp p3d_finish
rejected:
ldi r0,0
ret

; Core 0 builds an independent affine sprite while the worker runs.
planet:
ld r0,[r10],SCENE
ldi r1,3
cmp r0,r1
jz planet_on
ldi r1,4
cmp r0,r1
jnz planet_off
planet_on:
ldi r4,BILLBOARD
ldi r5,16
ldi r0,0x04f9
st r0,[r4]
ld r0,[r10],AGE
ldi r1,64
mul r0,r1
push r0
call p3d_sin
ldi r1,9
sar r0,r1
ldi r1,222
add r0,r1
st r0,[r4],2
ldi r0,6
st r0,[r4],4
ldi r0,56000
st r0,[r4],6
ldi r0,3
st r0,[r4],8
ldi r0,0
st r0,[r4],10
st r0,[r4],14
st r0,[r4],24
st r0,[r4],36
ld r0,[r10],TABLE
ldi r1,8016
add r0,r1
st r0,[r4],12
pop r0
ldi r1,2
shr r0,r1
push r0
call p3d_sin
mov r6,r0
pop r0
call p3d_cos
mov r7,r0
; Q14 to Q16.16 and centered translation
mov r0,r7
call coeff
st r1,[r4],16
st r2,[r4],18
st r1,[r4],32
st r2,[r4],34
mov r0,r6
call coeff
st r1,[r4],20
st r2,[r4],22
mov r0,r6
neg r0
call coeff
st r1,[r4],28
st r2,[r4],30
ldi r1,9
sar r6,r1
sar r7,r1
ldi r0,32
sub r0,r7
mov r1,r0
sub r0,r6
add r1,r6
st r0,[r4],26
st r1,[r4],38
mov r0,r4
ld r1,[r10],TABLE
ldi r2,8000
add r1,r2
ldi r2,40
call p3d_upload
test r0,r0
jnz failed
planet_off:
ret
coeff:
mov r1,r0
mov r2,r0
ldi r3,2
shl r1,r3
ldi r3,14
sar r2,r3
ret

ray:
.word 10,12,260*640-131072,65535,640,140,640,149,320,0
tags:
.word tag0,tag1,tag2,tag3,tag4,tag5,tag6,tag7
dust_copy:
.word 2,10,0,65535,320,200,320,0,4,320
card_clear:
.word 1,10,0,65535,640,400,640,0,0,0
meter:
.word 1,10,3210+240,65535,8,5,320,58,0,0
material:
.word 2,10,32*320+80,65535,160,100,320,16000,5,160
lamp:
.word 1,10,0,7,160,100,160,0,0,0
normals:
.word 3,10,0,7,160,100,160,0,5,160
shade:
.word 3,10,32*320+80,65535,160,100,320,0,7,160
mist:
.word 3,10,32*320+80,65535,160,100,320,32000,5,160
glow:
.word 3,10,32*320+80,65535,160,100,320,48000,5,160
water:
.word 2,10,135*320+80,65535,160,4,320,128*320+80,0,320
tint:
.word 1,10,0,7,170,48,170,158,0,0
submerge:
.word 3,10,135*320+75,65535,170,48,320,0,7,170
wave_a:
.word 2,10,32*320+64,65535,192,136,320,0,6,256
wave_b:
.word 3,10,32*320+64,65535,192,8,320,0,6,256
