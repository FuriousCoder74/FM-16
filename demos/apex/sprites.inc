; Sprites: rivals, roadside objects and the player, sorted far to near.
;
; An object d texels ahead lands on line dy = 32768/d, offset sideways by
; (lateral + road offset at that line - player) * dy / 128 pixels. Art is
; drawn at full size at d = 256, so the inverse matrix scale is d/256.
.section PRAM

build_sprites:
 push r7
 push r8
 push r9
 ldi r0,0
 st r0,[r10],NCAND-DRAM
 call cand_player
 call cand_rivals
 call cand_objects
 call sort_cands
 call emit_sprites
 pop r9
 pop r8
 pop r7
 ret

; r0 = d, r1 = lateral, r2 = 0 for 32 rows of art or 1 for 64.
; Returns r0 = 0 and PJX, PJY when visible, otherwise r0 = 1.
project:
 st r0,[r10],PJD-DRAM
 st r1,[r10],PJL-DRAM
 st r2,[r10],PJT-DRAM
 ldi r1,32768
 div r1,r0
 ldi r2,DY_MIN
 cmp r1,r2
 jnc pj_fail
 st r1,[r10],PJDY-DRAM
 mov r2,r1
 ldi r3,DY_MAX
 cmp r2,r3
 jnc pj_line
 mov r2,r3
pj_line:
 add r2,r2
 ldi r3,16
 ld r0,[r2],XT-DRAM
 ld r2,[r10],PJL-DRAM
 add r0,r2
 ld r2,[r10],LPXI-DRAM
 sub r0,r2
 call smul
 ldi r2,7
 shr r0,r2
 ldi r2,9
 shl r1,r2
 or r0,r1
 ; half width = 8192/d
 ld r1,[r10],PJD-DRAM
 ldi r2,8192
 div r2,r1
 ldi r3,160
 add r0,r3
 sub r0,r2
 ldi r3,320
 cmp r0,r3
 jge pj_fail
 mov r3,r2
 add r3,r3
 add r3,r0
 test r3,r3
 jle pj_fail
 st r0,[r10],PJX-DRAM
 ld r1,[r10],PJDY-DRAM
 ldi r3,HORIZON
 add r1,r3
 sub r1,r2
 ld r3,[r10],PJT-DRAM
 test r3,r3
 jz pj_short
 sub r1,r2
pj_short:
 st r1,[r10],PJY-DRAM
 ldi r0,0
 ret
pj_fail:
 ldi r0,1
 ret

; r0 = flags, r1:r2 = art offset, r3 = matrix distance or 0 for none.
; Key, x and y come from PJD, PJX and PJY.
add_cand:
 ld r4,[r10],NCAND-DRAM
 ldi r5,NSCENE
 cmp r4,r5
 jc ac_full
 push r8
 push r9
 mov r8,r4
 add r8,r8
 ldi r9,16
 st r0,[r8],CFLAGS-DRAM
 st r1,[r8],CALO-DRAM
 st r2,[r8],CAHI-DRAM
 st r3,[r8],CMATD-DRAM
 ld r0,[r10],PJD-DRAM
 st r0,[r8],CK-DRAM
 ld r0,[r10],PJX-DRAM
 st r0,[r8],CANDX-DRAM
 ld r0,[r10],PJY-DRAM
 st r0,[r8],CANDY-DRAM
 inc r4
 st r4,[r10],NCAND-DRAM
 pop r9
 pop r8
ac_full:
 ret

; r0 = livery, r1 = view (0 straight, 1 left, 2 right). Returns r1:r2.
car_art:
 ldi r2,LIVERY_BYTES
 mul r0,r2
 ldi r2,11
 shl r1,r2
 add r0,r1
 ldi r1,CARS&65535
 ldi r2,CARS>>16
 add r1,r0
 jnc ca_nc
 inc r2
ca_nc:
 ret

cand_player:
 ld r0,[r10],CRASH_T-DRAM
 test r0,r0
 jz cp_car
 ; explosion: three frames, the last one lingers as smoke
 ldi r1,CRASH_FRAMES
 sub r1,r0
 ldi r2,4
 shr r1,r2
 ldi r2,2
 cmp r1,r2
 jnc cp_frame
 mov r1,r2
cp_frame:
 ldi r2,11
 shl r1,r2
 ldi r0,BOOM&65535
 add r1,r0
 ldi r2,BOOM>>16
 jnc cp_place
 inc r2
 jmp cp_place
cp_car:
 ld r3,[r10],INPUT-DRAM
 ld r4,[r10],SPEED-DRAM
 ldi r1,0
 test r4,r4
 jz cp_view
 ldi r2,IN_LEFT
 test r3,r2
 jz cp_right
 ldi r1,1
cp_right:
 ldi r2,IN_RIGHT
 test r3,r2
 jz cp_view
 ldi r1,2
cp_view:
 ldi r0,0
 call car_art
cp_place:
 ldi r0,PLAYER_D
 st r0,[r10],PJD-DRAM
 ldi r0,128
 st r0,[r10],PJX-DRAM
 ; bounce on the grass
 ldi r0,166
 ld r3,[r10],OFFROAD-DRAM
 test r3,r3
 jz cp_y
 ld r3,[r10],SPEED-DRAM
 test r3,r3
 jz cp_y
 ld r3,[r10],FRAME-DRAM
 ldi r4,1
 shr r3,r4
 and r3,r4
 sub r0,r3
cp_y:
 st r0,[r10],PJY-DRAM
 ldi r0,SF_CAR
 ldi r3,0
 jmp add_cand

cand_rivals:
 ld r7,[r10],NRIV-DRAM
 ldi r8,0
 ldi r9,16
cr_loop:
 test r7,r7
 jz cr_done
 ld r0,[r8],RZ-DRAM
 ld r1,[r10],CAMZ-DRAM
 sub r0,r1
 ldi r1,0x7FFF
 and r0,r1
 ldi r1,230
 cmp r0,r1
 jnc cr_next
 ldi r1,32768//DY_MIN+1
 cmp r0,r1
 jc cr_next
 ld r1,[r8],RLAT-DRAM
 ldi r2,0
 call project
 test r0,r0
 jnz cr_next
 ; seen from behind and to one side, the body leans toward the center
 ld r0,[r10],PJD-DRAM
 ldi r1,8192
 div r1,r0
 ld r0,[r10],PJX-DRAM
 add r0,r1
 ldi r1,0
 ldi r2,136
 cmp r0,r2
 jge cr_v1
 ldi r1,2
cr_v1:
 ldi r2,184
 cmp r0,r2
 jl cr_v2
 ldi r1,1
cr_v2:
 ld r0,[r8],RLIV-DRAM
 call car_art
 ldi r0,SF_CAR
 ld r3,[r10],PJD-DRAM
 call add_cand
cr_next:
 inc r8
 inc r8
 dec r7
 jmp cr_loop
cr_done:
 ret

cand_objects:
 ldi r7,NOBJ
 ldi r8,0
 ldi r9,16
co_loop:
 ld r0,[r8],OBJECTS-DRAM
 ld r1,[r10],CAMZ-DRAM
 sub r0,r1
 ldi r1,0x7FFF
 and r0,r1
 ldi r1,200
 cmp r0,r1
 jnc co_next
 ldi r1,32768//DY_MIN+1
 cmp r0,r1
 jc co_next
 st r0,[r10],OD-DRAM
 ld r0,[r8],OBJECTS+2-DRAM
 st r0,[r10],OLAT-DRAM
 ld r0,[r8],OBJECTS+4-DRAM
 add r0,r0
 add r0,r0
 mov r2,r0
 ldi r3,16
 ld r0,[r2],KINDTAB-DRAM
 ld r1,[r2],KINDTAB+2-DRAM
 st r1,[r10],PCNT-DRAM
 ldi r1,8
 mul r0,r1
 st r0,[r10],PIDX-DRAM
co_part:
 ld r2,[r10],PIDX-DRAM
 ldi r3,16
 ld r1,[r2],PARTTAB+4-DRAM
 ld r0,[r10],OLAT-DRAM
 add r1,r0
 ; mirror left-side art that is drawn for the right side
 ldi r4,0
 ld r5,[r2],PARTTAB+6-DRAM
 test r0,r0
 jge co_nomir
 ldi r6,1
 test r5,r6
 jz co_nomir
 ldi r4,2
co_nomir:
 st r4,[r10],PMIR-DRAM
 ; solid parts wreck the car on contact
 ldi r6,2
 test r5,r6
 jz co_proj
 push r1
 call hit_object
 pop r1
co_proj:
 ld r0,[r10],OD-DRAM
 ldi r2,1
 call project
 test r0,r0
 jnz co_skip
 ld r2,[r10],PIDX-DRAM
 ldi r3,16
 ld r1,[r2],PARTTAB-DRAM
 ld r0,[r2],PARTTAB+2-DRAM
 mov r2,r0
 ld r0,[r10],PMIR-DRAM
 ldi r3,SF_TALL
 or r0,r3
 ld r3,[r10],PJD-DRAM
 call add_cand
co_skip:
 ld r0,[r10],PIDX-DRAM
 ldi r1,8
 add r0,r1
 st r0,[r10],PIDX-DRAM
 ld r0,[r10],PCNT-DRAM
 dec r0
 st r0,[r10],PCNT-DRAM
 jnz co_part
co_next:
 ldi r0,6
 add r8,r0
 dec r7
 jnz co_loop
 ret

; r1 = lateral of a solid part at distance OD.
hit_object:
 ld r0,[r10],STATE-DRAM
 ldi r2,ST_DRIVE
 cmp r0,r2
 jnz ho_done
 ld r0,[r10],CRASH_T-DRAM
 test r0,r0
 jnz ho_done
 ld r0,[r10],OD-DRAM
 ldi r2,PLAYER_D
 sub r0,r2
 jge ho_d
 neg r0
ho_d:
 ldi r2,20
 cmp r0,r2
 jc ho_done
 ld r0,[r10],PX-DRAM
 ldi r2,4
 sar r0,r2
 sub r1,r0
 jge ho_l
 neg r1
ho_l:
 ldi r2,44
 cmp r1,r2
 jc ho_done
 jmp crash
ho_done:
 ret

; Insertion sort of ORDER by CK, largest (farthest) first.
sort_cands:
 ld r7,[r10],NCAND-DRAM
 ldi r9,16
 ldi r8,0
so_init:
 cmp r8,r7
 jc so_sorted_init
 mov r2,r8
 add r2,r2
 ldi r3,16
 st r8,[r2],ORDER-DRAM
 inc r8
 jmp so_init
so_sorted_init:
 ldi r8,1
so_outer:
 cmp r8,r7
 jc so_done
 mov r2,r8
 add r2,r2
 ldi r3,16
 ld r0,[r2],ORDER-DRAM
 st r0,[r10],SORTV-DRAM
 add r0,r0
 mov r4,r0
 ldi r5,16
 ld r0,[r4],CK-DRAM
 st r0,[r10],SORTK-DRAM
 mov r6,r8
so_inner:
 test r6,r6
 jz so_place
 mov r2,r6
 dec r2
 add r2,r2
 ldi r3,16
 ld r1,[r2],ORDER-DRAM
 mov r4,r1
 add r4,r4
 ldi r5,16
 ld r0,[r4],CK-DRAM
 ld r4,[r10],SORTK-DRAM
 cmp r0,r4
 jc so_place
 st r1,[r2],ORDER+2-DRAM
 dec r6
 jmp so_inner
so_place:
 mov r2,r6
 add r2,r2
 ldi r3,16
 ld r0,[r10],SORTV-DRAM
 st r0,[r2],ORDER-DRAM
 inc r8
 jmp so_outer
so_done:
 ret

; Write descriptors and scale matrices for the bank being prepared.
emit_sprites:
 ldi r0,0
 st r0,[r10],NMAT-DRAM
 ldi r7,0
es_loop:
 ld r0,[r10],NCAND-DRAM
 cmp r7,r0
 jc es_blank
 mov r2,r7
 add r2,r2
 ldi r3,16
 ld r8,[r2],ORDER-DRAM
 add r8,r8
 ldi r9,16
 ; descriptor address, after the four message sprites
 mov r4,r7
 ldi r0,16
 mul r4,r0
 ldi r0,DESCSTG+64
 add r4,r0
 ldi r5,STGH
 ld r0,[r8],CANDX-DRAM
 st r0,[r4],2
 ld r0,[r8],CANDY-DRAM
 st r0,[r4],4
 ld r0,[r8],CALO-DRAM
 st r0,[r4],6
 ld r0,[r8],CAHI-DRAM
 st r0,[r4],8
 ldi r0,0
 st r0,[r4],10
 st r0,[r4],12
 st r0,[r4],14
 ld r1,[r8],CFLAGS-DRAM
 ld r6,[r8],CMATD-DRAM
 test r6,r6
 jz es_flat
 ldi r0,0x80
 or r1,r0
 ; matrix n lives at SMAT + 24n in the target bank
 ld r2,[r10],NMAT-DRAM
 mov r3,r2
 inc r3
 st r3,[r10],NMAT-DRAM
 ldi r0,24
 mul r2,r0
 ld r0,[r10],BANK-DRAM
 ldi r3,SMAT_B
 test r0,r0
 jz es_mb
 ldi r3,SMAT_A
es_mb:
 add r3,r2
 st r3,[r4],12
 ; a = e = d/256 in 16.16
 ldi r0,SMATSTG
 add r2,r0
 ldi r3,STGH
 mov r0,r6
 push r1
 ldi r1,8
 shl r0,r1
 shr r6,r1
 pop r1
 st r0,[r2],0
 st r6,[r2],2
 st r0,[r2],16
 st r6,[r2],18
 ldi r0,0
 st r0,[r2],4
 st r0,[r2],6
 st r0,[r2],8
 st r0,[r2],10
 st r0,[r2],12
 st r0,[r2],14
 st r0,[r2],20
 st r0,[r2],22
es_flat:
 st r1,[r4],0
 inc r7
 jmp es_loop
es_blank:
 ; Prism examines every counted record on every line, so count only these
 ld r0,[r10],NCAND-DRAM
 ldi r1,4
 add r0,r1
 st r0,[r10],SPRCNT-DRAM
 ; four double-size sprites show the message strip
 ldi r6,0
 ld r0,[r10],MSG-DRAM
 test r0,r0
 jz es_msgset
 ld r0,[r10],MSGBLINK-DRAM
 test r0,r0
 jz es_msgon
 ld r0,[r10],FRAME-DRAM
 ldi r1,32
 test r0,r1
 jz es_msgset
es_msgon:
 ldi r6,SF_MSG
es_msgset:
 ldi r4,DESCSTG
 ldi r5,STGH
 ldi r7,0
es_mloop:
 st r6,[r4],0
 mov r0,r7
 ldi r1,64
 mul r0,r1
 ldi r1,32
 add r0,r1
 st r0,[r4],2
 ldi r0,92
 st r0,[r4],4
 mov r0,r7
 ldi r1,512
 mul r0,r1
 ldi r1,MSGBUF
 add r0,r1
 st r0,[r4],6
 ldi r0,0
 st r0,[r4],8
 st r0,[r4],10
 st r0,[r4],14
 ldi r0,MSGMAT
 st r0,[r4],12
 ldi r0,16
 add r4,r0
 inc r7
 ldi r0,4
 cmp r7,r0
 jnz es_mloop
 ret
