; Two independent histories, one per page. A scene change marks both stale.
; During a drag, only toggle the four old and four new edges on a clean page.
.equ stale,0
.equ old_outline,2
.equ previous_count,10
.equ previous_bounds,12
.equ previous_menu,76
.equ previous_warning,78
.equ pending_client,80
paint:
ldi r8,commands
ldi r9,16
ldi r6,page_a
ldi r7,16
ld r0,[r10],page_bank
test r0,r0
jz have_page
ldi r6,page_b
have_page:
st r6,[r10],page_record
ld r0,[r10],dirty
ldi r1,prompt_change
cmp r0,r1
jge mark_local
ldi r1,scene_change
cmp r0,r1
jnz check_outline
st r1,[r10],page_a+stale
st r1,[r10],page_b+stale
check_outline:
ld r0,[r6],old_outline+4
test r0,r0
jz check_scene
ldi r0,old_outline
add r6,r0
call outline
ld r6,[r10],page_record
ldi r0,0
st r0,[r6],old_outline+4
check_scene:
ld r0,[r6],stale
test r0,r0
jz repair_client
ldi r0,0
st r0,[r6],pending_client
st r0,[r6],stale
ld r0,[r10],unpainted
st r0,[r10],reference_frame
test r0,r0
jz repair
dec r0
st r0,[r10],unpainted
ldi r2,0
ldi r3,0
ldi r4,640
ldi r5,400
call restore
jmp draw_icons

repair:
ld r0,[r10],open_count
add r0,r0
ldi r1,order
add r0,r1
st r0,[r10],cover_end
ld r0,[r6],previous_warning
test r0,r0
jz repair_menu
ldi r2,104
ldi r3,1
ldi r4,390
ldi r5,17
call restore
repair_menu:
ld r0,[r6],previous_menu
test r0,r0
jz repair_windows
ldi r2,232
ldi r3,1
ldi r4,184
mov r5,r0
call exposed_backdrop
repair_windows:
ld r1,[r6],previous_count
ldi r0,previous_bounds
add r6,r0
repair_one:
test r1,r1
jz repair_shelf
push r1
ld r2,[r6]
ld r3,[r6],2
ld r4,[r6],4
ld r5,[r6],6
ldi r0,4
add r4,r0
add r5,r0
call exposed_backdrop
ldi r0,8
add r6,r0
pop r1
dec r1
jmp repair_one
repair_shelf:
ldi r2,556
ldi r3,shelf_top-4
ldi r4,80
ldi r5,shelf_gap*4+45
call exposed_backdrop

draw_icons:
ldi r6,icons
ldi r7,16
ldi r3,shelf_top
ld r1,[r10],icon_count
draw_one:
push r1
push r6
ld r6,[r6]
ld r0,[r10],open_count
test r0,r0
jz draw_icon
ld r0,[r10],order
ldi r1,drive_win
cmp r0,r1
jnz draw_icon
ld r0,[r10],active
cmp r0,r6
jnz draw_icon
ldi r0,focus_tile
ldi r2,575
ldi r1,4
sub r3,r1
call stamp
ldi r1,4
add r3,r1
draw_icon:
ldi r2,580
call draw_device
ldi r1,28
add r3,r1
call caption
ldi r1,shelf_gap-28
add r3,r1
pop r6
inc r6
inc r6
pop r1
dec r1
jnz draw_one

jmp draw_stack

drive_info:
ldi r0,drive_labels
ldi r2,52
ldi r3,0
call stamp
ld r6,[r10],active
ldi r2,4
ldi r3,17
call draw_device
ldi r2,134
ldi r3,26
call draw_path
ld r0,[r6],presence
test r0,r0
jz volume_name
ldi r2,196
ld r0,[r6],kind
ldi r1,2
cmp r0,r1
ldi r0,msg_hd_type
jz have_type
ldi r0,msg_f32_type
have_type:
call stamp
volume_name:
ldi r2,134
ldi r3,3
ld r0,[r6],presence
test r0,r0
ldi r0,msg_empty
jz no_name
ld r1,[r6],probe_error
test r1,r1
jz label
ldi r0,msg_failed
ldi r4,3
cmp r1,r4
jnz no_name
ldi r0,msg_invalid
no_name:
call stamp
ldi r0,msg_absent
jmp access_info
label:
ldb r0,[r6],16
test r0,r0
jnz show_name
ldi r0,msg_untitled
call stamp
jmp access_flags
show_name:
ldi r1,glyph_32
call draw_name
ld r0,[r6],2
ldi r1,8
test r0,r1
jz access_flags
ldi r2,226
ldi r0,msg_duplicate
call stamp
access_flags:
ld r0,[r10],pref_source
cmp r0,r6
jnz access_mode
ldi r2,250
ldi r3,48
ldi r0,system_badge
call stamp
access_mode:
ld r0,[r6],2
ldi r1,2
test r0,r1
ldi r0,msg_protected
jz access_info
ldi r0,msg_writable
access_info:
ldi r2,134
ldi r3,49
jmp stamp

draw_device:
ld r0,[r6],kind
ldi r1,2
cmp r0,r1
ldi r0,hard_icon
jz stamp
ldi r0,floppy_icon
jmp stamp

draw_path:
call device_offset
ldi r1,path_0
add r0,r1
jmp stamp
device_offset:
mov r0,r6
ldi r1,volumes
sub r0,r1
ldi r1,3
shr r0,r1
ret

; Only a unique, valid volume label can replace the physical name on the shelf.
caption:
ldi r2,575
ld r1,[r6],presence
test r1,r1
ldi r0,caption_5
jz stamp
ld r1,[r6],probe_error
test r1,r1
ldi r0,caption_6
jnz stamp
ld r0,[r6],2
ldi r1,8
test r0,r1
jnz physical_name
call name_length
test r0,r0
jz physical_name
; Half the label width is 3 * length plus four pixels of padding.
ldi r2,592
ldi r1,3
mov r4,r0
mul r4,r1
sub r2,r4
dec r0
shl r0,r1
ldi r1,name_1
add r0,r1
call stamp
ldi r1,4
add r2,r1
push r3
ldi r1,3
add r3,r1
ldi r1,white_32
call draw_name
pop r3
ret
name_length:
mov r4,r6
ldi r5,16
ldi r0,0
count_name:
ldb r1,[r4],16
test r1,r1
jz counted
inc r4
inc r0
ldi r1,12
cmp r0,r1
jl count_name
counted:
ret
physical_name:
call device_offset
ldi r1,caption_0
add r0,r1
jmp stamp

; R1 is the first 8-byte glyph descriptor, one per printable ASCII code.
draw_name:
push r6
ldi r0,16
add r6,r0
ldi r0,12
call draw_text
pop r6
ret
; 2-pixel edges exclude each other's corners. XOR twice restores even an
; obscured glyph exactly. The same mask supplies up to 1280 pixels per edge.
draw_preview:
ld r0,[r10],modal
ldi r1,calc_modal
cmp r0,r1
jz draw_calculator
ldi r1,help_modal
cmp r0,r1
jz draw_help
test r0,r0
jnz draw_prefs
call draw_actions
ld r0,[r10],tracking
test r0,r0
jz present
ldi r6,preview
ldi r7,16
ld r4,[r10],page_record
ldi r5,16
ldi r0,old_outline
add r4,r0
call copy_bounds
call outline
jmp present

copy_bounds:
ld r0,[r6]
st r0,[r4]
ld r0,[r6],2
st r0,[r4],2
ld r0,[r6],4
st r0,[r4],4
ld r0,[r6],6
st r0,[r4],6
ret

outline:
ld r2,[r6]
ld r3,[r6],2
ld r4,[r6],4
ldi r5,2
call toggle_edge
ld r4,[r6],4
ldi r5,2
ld r0,[r6],6
add r3,r0
sub r3,r5
call toggle_edge
ld r3,[r6],2
inc r3
inc r3
call vertical_edge
ld r0,[r6],4
add r2,r0
dec r2
dec r2
vertical_edge:
ldi r4,2
ld r5,[r6],6
ldi r0,4
sub r5,r0
toggle_edge:
st r4,[r8],8
st r5,[r8],10
st r4,[r8],18
ldi r4,outline_mask
ldi r5,16
ld r0,[r4]
st r0,[r8],14
ld r0,[r4],2
st r0,[r8],16
call destination
ldi r0,6
jmp emit

present:
call submit_list
call wait_gpu
; Do not flip in a scene built for a medium that changed during redraw.
call watch_media
ld r0,[r10],rescan
test r0,r0
jz commit_scene
ld r1,[r10],unpainted
inc r1
st r1,[r10],unpainted
ret
commit_scene:
ldi r2,1
ld r4,[r10],page_bank
st r4,[r12],BACK_H-MODEL
ld r3,[r10],unpainted
cmp r3,r2
jz upload_palette
ld r3,[r10],modal
cmp r3,r2
jnz flip_frame
upload_palette:
ldi r6,65
st r6,[r12],PAL-MODEL
ld r3,[r10],pref_theme
test r3,r3
ldi r6,palette_data+65*2
jz palette_ready
dec r3
ldi r6,0x5c00+65*2
jz palette_ready
ldi r6,0x5e00+65*2
palette_ready:
ldi r7,16
ldi r3,256-65
load_color:
ld r5,[r6]
st r5,[r12],COLOR-MODEL
inc r6
inc r6
dec r3
jnz load_color
flip_frame:
st r2,[r12],FLIP-MODEL
latch:
ldi r1,128
st r1,[r12],ACK0-MODEL
ld r3,[r12],FLIP-MODEL
test r3,r3
jz latched
wait 128
jmp latch
latched:
ldi r1,4
xor r4,r1
st r4,[r10],page_bank
st r0,[r10],dirty
ret
