; Two independent records on the system disk. No window contents,
; filesystem pointers or live input state cross a program reload.
.equ pref_theme,0x5342
.equ prior_theme,0x5344
.equ pref_status,0x5346
.equ pref_source,0x5348
.equ pref_created,0x534a
.equ cfg_a,0x5400
.equ cfg_b,0x5800
.equ cfg_swap,0x0c00     ; cfg_a XOR cfg_b
.equ cfg_size,1024
.equ cfg_count,11
.equ cfg_length,12+cfg_count*8
.section DRAM
.org 0x101000
.org 0x106000
cfg_windows:
.word drive_win,about_win,terminals,terminals+term_stride
.word terminals+2*term_stride,terminals+3*term_stride
.word folders,folders+view_size,folders+2*view_size,folders+3*view_size,folders+4*view_size
cfg_path: .string "BOOT:/DESK.CFG\0"
pref_coast: .string "1  Coast\0"
pref_aurora: .string "2  Aurora\0"
pref_ember: .string "3  Ember\0"
pref_info: .string "Use for this session or save theme and layout.\0"
pref_ro: .string "Read-only system disk. Use for this session.\0"
pref_missing: .string "System disk unavailable. Use for this session.\0"
pref_old: .string "Older ROM. Use for this session.\0"
pref_saving: .string "Saving to BOOT:/DESK.CFG ...\0"
pref_bad: .string "Unrecognized DESK.CFG. File left untouched.\0"
pref_fail: .string "Save failed. Check system disk and free space.\0"
pref_ok: .string "Theme and layout saved to BOOT:/DESK.CFG\0"
pref_keys: .string "Esc / Return / S\0"
.section PRAM

init_prefs:
ldi r0,0
st r0,[r10],modal
st r0,[r10],pref_theme
st r0,[r10],pref_source
call watch_media
ld r4,[r10],launch_host
test r4,r4
jz read_config
dec r4
ldi r1,6
shl r4,r1
ldi r1,volumes
add r4,r1
st r4,[r10],pref_source
; Start on the system volume even with a data floppy mounted.
st r4,[r10],active
read_config:
call cfg_open
test r0,r0
jnz cfg_return
call cfg_read
push r0
call cfg_close
pop r0
test r0,r0
jnz cfg_return
call cfg_select
test r6,r6
jz cfg_return
ld r0,[r6],8
st r0,[r10],pref_theme
ldi r0,12
add r6,r0
ldi r2,cfg_windows&65535
ldi r3,16
ldi r5,16
restore_windows:
ld r4,[r2]
call copy_bounds
ldi r0,8
add r6,r0
inc r2
inc r2
ldi r0,cfg_path&65535
cmp r2,r0
jnz restore_windows
cfg_return:
ret

cfg_open:
ldi r0,9
cfg_service:
ldi r2,cfg_path&65535
ldi r3,16
int 3
ret
cfg_close:
ldi r0,4
int 3
ret
cfg_read:
; Distinguish a foreign file from a failed read.
test r2,r2
jnz cfg_foreign
ldi r0,2*cfg_size
cmp r1,r0
jnz cfg_foreign
ldi r2,cfg_a
ldi r3,16
ldi r4,2*cfg_size
ldi r0,1
int 3
ret
cfg_foreign:
ldi r0,3
ret

; R6:R7 points to a record. Rotate the accumulator before adding
; each little-endian word, including padding but excluding the checksum.
cfg_checksum:
mov r4,r6
ldi r5,16
ldi r0,0
ldi r1,511
checksum_word:
add r0,r0
jnc checksum_add
inc r0
checksum_add:
ld r2,[r4]
add r0,r2
inc r4
inc r4
dec r1
jnz checksum_word
ret

; R6 = newest valid record, zero if neither. Sequence wraps at 65536.
cfg_select:
ldi r7,16
ldi r6,cfg_a
call cfg_validate
push r6
ldi r6,cfg_b
call cfg_validate
pop r4
test r4,r4
jz cfg_return
test r6,r6
jz cfg_first
ldi r5,16
ld r0,[r6],4
ld r1,[r4],4
sub r0,r1
test r0,r0
jg cfg_return
cfg_first:
mov r6,r4
ret

cfg_validate:
ld r0,[r6]
ldi r1,0x4446
cmp r0,r1
jnz cfg_invalid
ld r0,[r6],2
ldi r1,1
cmp r0,r1
jnz cfg_invalid
ld r0,[r6],6
ldi r1,cfg_length
cmp r0,r1
jnz cfg_invalid
ld r0,[r6],8
ldi r1,3
cmp r0,r1
jc cfg_invalid
ld r0,[r6],10
ldi r1,cfg_count
cmp r0,r1
jnz cfg_invalid
call cfg_checksum
ld r1,[r6],1022
cmp r0,r1
jnz cfg_invalid
; Apply the same limits as drag/resize, even on checksummed input.
mov r4,r6
ldi r2,0
cfg_rect:
ldi r1,360
ldi r0,1
cmp r2,r0
jnz cfg_width
ldi r1,288
cfg_width:
ld r0,[r4],16
cmp r0,r1
jnc cfg_invalid
ldi r1,636
cmp r1,r0
jnc cfg_invalid
sub r1,r0
ld r0,[r4],12
cmp r1,r0
jnc cfg_invalid
ldi r1,124
ldi r0,6
cmp r2,r0
jnc cfg_height
ldi r1,202
cfg_height:
ld r0,[r4],18
cmp r0,r1
jnc cfg_invalid
ldi r1,396
cmp r1,r0
jnc cfg_invalid
sub r1,r0
ld r0,[r4],14
cmp r1,r0
jnc cfg_invalid
ldi r1,21
cmp r0,r1
jnc cfg_invalid
ldi r0,8
add r4,r0
inc r2
ldi r0,cfg_count
cmp r2,r0
jnz cfg_rect
ret
cfg_invalid:
ldi r6,0
ret

; Query the physical host only for status. All file I/O goes through
; the ROM's insertion-bound BOOT:/ alias, including create and readback.
pref_access:
ld r4,[r10],launch_host
test r4,r4
ldi r0,pref_old&65535
jz cfg_return
ld r4,[r10],pref_source
test r4,r4
ldi r0,pref_missing&65535
jz cfg_return
ldi r5,16
ld r1,[r4],probe_error
test r1,r1
jnz cfg_return
ld r1,[r4],presence
ldi r2,3
cmp r1,r2
ldi r0,pref_ro&65535
jnz cfg_return
ldi r0,0
ret

save_prefs:
call pref_access
test r0,r0
jnz pref_result
call cfg_open
test r0,r0
jz cfg_existing
; Create is exclusive. An open failure never authorizes truncation.
ldi r4,2*cfg_size
ldi r5,0
ldi r0,10
call cfg_service
test r0,r0
jnz pref_error
ldi r0,0
st r0,[r10],owner
inc r0
st r0,[r10],pref_created
cfg_existing:
call cfg_read
ldi r1,3
cmp r0,r1
jz cfg_reject
test r0,r0
jnz cfg_abort
call cfg_select
test r6,r6
jnz cfg_next
; Only an empty allocation may be initialized without a valid record.
ldi r4,cfg_a
ldi r5,16
ldi r1,cfg_size
cfg_empty:
ld r0,[r4]
test r0,r0
jnz cfg_reject
inc r4
inc r4
dec r1
jnz cfg_empty
ldi r6,cfg_a
ldi r1,1
jmp cfg_encode
cfg_next:
ld r1,[r6],4
inc r1
ldi r0,cfg_swap
xor r6,r0
cfg_encode:
mov r4,r6
ldi r5,16
ldi r2,512
ldi r0,0
cfg_clear:
st r0,[r4]
inc r4
inc r4
dec r2
jnz cfg_clear
ldi r0,0x4446
st r0,[r6]
ldi r0,1
st r0,[r6],2
st r1,[r6],4
ldi r0,cfg_length
st r0,[r6],6
ld r0,[r10],pref_theme
st r0,[r6],8
ldi r0,cfg_count
st r0,[r6],10
push r6
mov r4,r6
ldi r0,12
add r4,r0
ldi r2,cfg_windows&65535
ldi r3,16
cfg_capture:
ld r6,[r2]
call copy_bounds
ldi r0,8
add r4,r0
inc r2
inc r2
ldi r0,cfg_path&65535
cmp r2,r0
jnz cfg_capture
pop r6
call cfg_checksum
st r0,[r6],1022
call cfg_seek
jnz cfg_abort
mov r2,r6
ldi r3,16
ldi r4,cfg_size
ldi r0,2
int 3
test r0,r0
jnz cfg_abort
; Close syncs external backing. Verify by reopening and comparing
; every byte against the encoded block before acknowledging the save.
call cfg_close
test r0,r0
jnz pref_error
call cfg_open
test r0,r0
jnz pref_error
call cfg_seek
jnz cfg_abort
ldi r2,cfg_swap
xor r2,r6
ldi r3,16
ldi r4,cfg_size
ldi r0,1
int 3
test r0,r0
jnz cfg_abort
call cfg_close
test r0,r0
jnz pref_error
ldi r4,cfg_swap
xor r4,r6
ldi r5,16
ldi r2,512
cfg_compare:
ld r0,[r4]
ld r1,[r6]
cmp r0,r1
jnz pref_error
inc r4
inc r4
inc r6
inc r6
dec r2
jnz cfg_compare
ld r0,[r10],pref_theme
st r0,[r10],prior_theme
; The first allocation can span several frames. Honor an early Return
; or Esc only on verified success. Never replay buffered input into the
; underlying window or treat it as another settings change.
pref_drain:
ld r0,[r12],KEY-MODEL
test r0,r0
jz pref_saved
ldi r1,13
cmp r0,r1
jz pref_ack
ldi r1,27
cmp r0,r1
jnz pref_drain
pref_ack:
call sync_input
jmp use_prefs
pref_saved:
ldi r0,pref_ok&65535
jmp pref_result
cfg_seek:
mov r2,r6
ldi r0,cfg_a
sub r2,r0
ldi r3,0
ldi r0,3
int 3
test r0,r0
ret
cfg_reject:
call cfg_close
ldi r0,pref_bad&65535
jmp pref_result
cfg_abort:
call cfg_close
pref_error:
ldi r0,pref_fail&65535
pref_result:
st r0,[r10],pref_status
ldi r0,1
st r0,[r10],modal
call sync_input
jmp repaint

open_prefs:
ld r0,[r10],job
test r0,r0
jnz update
call ui_reset
ld r0,[r10],pref_theme
st r0,[r10],prior_theme
ldi r0,0
st r0,[r10],pref_created
ldi r0,1
st r0,[r10],modal
jmp prefs_changed

prefs_key:
ldi r1,49
cmp r0,r1
jnc pref_shortcut
ldi r1,52
cmp r0,r1
jc pref_shortcut
ldi r1,49
sub r0,r1
jmp select_theme
pref_shortcut:
ldi r1,115
cmp r0,r1
jnz pref_upper
ldi r0,83
pref_upper:
ldi r1,83
cmp r0,r1
jnz pref_dispatch
; A disabled accelerator explains why Save is unavailable.
call pref_access
test r0,r0
jnz pref_result
ldi r0,83
pref_dispatch:
ldi r6,prefs_buttons&65535
call ui_key
jmp pref_action

prefs_click:
ldi r0,134
cmp r3,r0
jl update
ldi r0,208
cmp r3,r0
jge pref_buttons
ldi r0,140
sub r2,r0
ldi r0,0
pref_choice:
ldi r1,112
cmp r2,r1
jnc select_theme
ldi r1,124
sub r2,r1
inc r0
ldi r1,3
cmp r0,r1
jl pref_choice
jmp update
pref_buttons:
ldi r6,prefs_buttons&65535
call ui_hit
pref_action:
ldi r1,9
cmp r0,r1
jz repaint
ldi r1,27
cmp r0,r1
jz cancel_prefs
ldi r1,13
cmp r0,r1
jz use_prefs
ldi r1,83
cmp r0,r1
jnz keys_loop
request_prefs:
ldi r0,2
st r0,[r10],modal
ldi r0,pref_saving&65535
st r0,[r10],pref_status
jmp repaint
select_theme:
st r0,[r10],pref_theme
prefs_changed:
ldi r0,0
st r0,[r10],pref_status
jmp repaint
cancel_prefs:
ld r0,[r10],prior_theme
st r0,[r10],pref_theme
use_prefs:
ldi r0,0
st r0,[r10],modal
; Restore the entire covered area on each page.
ldi r0,2
st r0,[r10],unpainted
; A newly created file invalidates the system root listing. Refresh
; it on dismissal, preserving the stacking order and selected row.
ld r0,[r10],pref_created
test r0,r0
jz repaint
ld r6,[r10],pref_source
test r6,r6
jz repaint
ldi r7,16
call volume_view
mov r6,r4
ld r0,[r6],notice
test r0,r0
jnz repaint
ld r0,[r6],path_len
ld r1,[r6],root_len
cmp r0,r1
jnz repaint
ld r1,[r10],open_count
ldi r4,order
pref_find_root:
test r1,r1
jz repaint
ld r0,[r4]
inc r4
inc r4
dec r1
cmp r0,r6
jnz pref_find_root
ldi r0,scene_change
st r0,[r10],dirty
jmp keep_page

draw_prefs:
call client_done
ldi r2,128
ldi r3,94
ldi r4,392
ldi r5,200
ldi r0,ink_color
call fill_area
ldi r2,124
ldi r3,90
ldi r4,392
ldi r5,200
ldi r0,ink_color
call fill_area
ldi r2,126
ldi r3,92
ldi r4,388
ldi r5,196
ldi r0,paper_color
call fill_area
ldi r2,128
ldi r3,94
ldi r4,384
ldi r5,22
ldi r0,teal_color
call fill_area
ldi r2,136
ldi r3,98
ldi r0,prefs_title
call stamp
ldi r2,140
ldi r6,0
draw_card:
ldi r3,134
ld r1,[r10],pref_theme
cmp r1,r6
ldi r0,ink_color
jnz card_fill
ldi r0,teal_color
card_fill:
ldi r4,112
ldi r5,74
call fill_area
inc r2
inc r2
inc r3
inc r3
mov r0,r6
ldi r1,3
shl r0,r1
ldi r1,swatch_Coast
add r0,r1
call stamp
push r2
ldi r0,19
add r2,r0
ldi r3,192
test r6,r6
ldi r0,pref_coast&65535
jz card_title
ldi r1,1
cmp r1,r6
ldi r0,pref_aurora&65535
jz card_title
ldi r0,pref_ember&65535
card_title:
ld r1,[r10],pref_theme
cmp r1,r6
ldi r1,white_32
jnz card_print
ldi r1,amber_32
card_print:
call panel_label
pop r2
ldi r0,122
add r2,r0
inc r6
ldi r1,3
cmp r6,r1
jl draw_card
ldi r2,140
ldi r3,222
ldi r4,360
ldi r5,22
ldi r0,ink_color
call fill_area
ld r0,[r10],pref_status
test r0,r0
jnz pref_text
call pref_access
test r0,r0
jnz pref_text
ldi r0,pref_info&65535
pref_text:
ldi r2,150
ldi r3,229
call mint_label
ldi r2,140
ldi r3,262
ldi r0,pref_keys&65535
ldi r1,glyph_32
call panel_label
call pref_access
test r0,r0
jz prefs_enabled
ldi r0,83
prefs_enabled:
st r0,[r10],ui_disabled
ldi r6,prefs_buttons&65535
call ui_draw
jmp present
