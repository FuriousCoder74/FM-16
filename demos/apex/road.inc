; Road: one inverse matrix per screen line below the horizon.
;
; Line dy (rows below the horizon) sees the ground at z = 32768/dy texels
; ahead and spans 128/dy texels per pixel. Starting at the camera with no
; slope, the loop integrates curvature over z to find how far the road's
; center has swung sideways at each line:
;   slope += curv * dz        (texels per texel, 2^-12)
;   x     += slope * dz       (texels, 2^-12)
; Each matrix maps screen x to u = step*x + c with
;   c = U_CENTER - 160*step + player_x - x
; and to v = VBASE + (z + camera) mod 64. VBASE picks a copy of the
; stripes at lower contrast for distant lines, where they would otherwise
; alias into flicker. Lane dashes keep full contrast at every level.
.section PRAM

build_road:
 push r7
 push r8
 push r9
 ld r0,[r10],PX-DRAM
 mov r1,r0
 ldi r2,4
 sar r1,r2
 st r1,[r10],LPXI-DRAM
 ldi r2,15
 and r0,r2
 ldi r2,12
 shl r0,r2
 st r0,[r10],LPXF-DRAM
 ld r0,[r10],CAMF-DRAM
 ldi r2,8
 shl r0,r2
 st r0,[r10],LFLO-DRAM
 ldi r0,0
 st r0,[r10],LSLOPE-DRAM
 st r0,[r10],LXLO-DRAM
 st r0,[r10],LXHI-DRAM
 ldi r7,ROADSTG
 ldi r8,DY_MAX*2
 ldi r9,16
br_line:
 ; v: the stripe row under this line
 ld r0,[r8],ZTAB-DRAM
 ld r1,[r10],CAMZ-DRAM
 add r0,r1
 mov r1,r0
 ldi r2,63
 and r1,r2
 ; the stripes fade toward the horizon: offset to this line's level
 ld r2,[r8],VBASE-DRAM
 add r1,r2
 mov r2,r7
 ldi r3,STGH
 st r1,[r2],22
 ld r1,[r10],LFLO-DRAM
 st r1,[r2],20
 ; curvature at this distance
 call curv_at
 ld r1,[r8],DZTAB-DRAM
 call smul
 ldi r2,4
 shr r0,r2
 ldi r2,12
 shl r1,r2
 or r0,r1
 ld r1,[r10],LSLOPE-DRAM
 add r0,r1
 st r0,[r10],LSLOPE-DRAM
 ld r1,[r8],DZTAB-DRAM
 call smul
 ld r2,[r10],LXLO-DRAM
 add r2,r0
 ld r3,[r10],LXHI-DRAM
 jnc br_nc
 inc r3
br_nc:
 add r3,r1
 st r2,[r10],LXLO-DRAM
 st r3,[r10],LXHI-DRAM
 ldi r0,12
 shr r2,r0
 ldi r0,4
 shl r3,r0
 or r2,r3
 st r2,[r8],XT-DRAM
 ; c = C0 + player fraction, high word + player - offset
 ld r0,[r8],C0LO-DRAM
 ld r1,[r10],LPXF-DRAM
 add r0,r1
 ld r1,[r8],C0HI-DRAM
 jnc br_nc2
 inc r1
br_nc2:
 ld r3,[r10],LPXI-DRAM
 add r1,r3
 sub r1,r2
 mov r2,r7
 ldi r3,STGH
 st r0,[r2],8
 st r1,[r2],10
 ldi r0,24
 add r7,r0
 dec r8
 dec r8
 ldi r0,DY_MIN*2
 cmp r8,r0
 jge br_line
 pop r9
 pop r8
 pop r7
 ret
