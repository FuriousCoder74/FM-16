; A read-only status panel. The system shortcut follows the original
; insertion only. A disk with the same name in that slot cannot inherit it.
.section DRAM
.org 0x106280
help_lines:
.word help_keys&65535,help_files&65535,help_run&65535,help_recover&65535
help_title: .string "FuryDesk 0.9   /   Quick help\0"
help_system: .string "System\0"
help_direct: .string "Normal exit reloads FuryDesk.\0"
help_legacy: .string "Older ROM   /   Launch from READY\0"
help_changed: .string "System disk changed. Restart.\0"
help_keys: .string "F2 Terminal     F4 Prefs     F5 Calc     F6 Help\0"
help_files: .string "Space   File actions       Tab   Switch focus\0"
help_run: .string "RUN path.EXE   Review a launch. Drafts are lost.\0"
help_recover: .string "Quit to READY or hold Shift during restart.\0"
.section PRAM

open_help:
ld r0,[r10],job
test r0,r0
jnz update
call ui_reset
ldi r0,help_modal
st r0,[r10],modal
jmp repaint
help_key:
ldi r6,help_buttons&65535
call ui_key
jmp help_result
help_click:
ldi r6,help_buttons&65535
call ui_hit
help_result:
test r0,r0
jz keys_loop
ldi r1,9
cmp r0,r1
jz repaint
ldi r1,0
st r1,[r10],modal
ldi r1,2
st r1,[r10],unpainted
ldi r1,13
cmp r0,r1
jnz repaint
ld r6,[r10],pref_source
test r6,r6
jz repaint
st r6,[r10],active
ldi r0,scene_change
st r0,[r10],dirty
jmp browse_drive

draw_help:
call client_done
ldi r2,128
ldi r3,92
ldi r4,392
ldi r5,222
ldi r0,ink_color
call fill_area
ldi r2,124
ldi r3,88
ldi r4,392
ldi r5,222
ldi r0,ink_color
call fill_area
ldi r2,126
ldi r3,90
ldi r4,388
ldi r5,218
ldi r0,paper_color
call fill_area
ldi r2,130
ldi r3,94
ldi r4,380
ldi r5,60
ldi r0,teal_color
call fill_area
ldi r2,136
ldi r3,100
ld r0,[r10],pref_theme
ldi r1,3
shl r0,r1
ldi r1,swatch_Coast
add r0,r1
call stamp
ldi r2,260
ldi r3,107
ldi r0,help_title&65535
call amber_label
ldi r2,260
ldi r3,132
ld r6,[r10],pref_source
test r6,r6
jz help_unavailable
ldi r0,0
st r0,[r10],ui_disabled
ldi r0,help_direct&65535
call white_label
ldi r2,146
ldi r3,171
ldi r0,help_system&65535
ldi r1,glyph_32
call panel_label
ldi r2,196
ldi r7,16
call draw_path
ldi r2,260
ld r0,[r6],presence
ldi r1,2
test r0,r1
ldi r0,msg_protected
jz help_mode
ldi r0,msg_writable
help_mode:
call stamp
jmp help_body
help_unavailable:
ldi r0,13
st r0,[r10],ui_disabled
ld r0,[r10],launch_host
test r0,r0
ldi r0,help_legacy&65535
jz help_note
ldi r0,help_changed&65535
help_note:
call white_label
help_body:
ldi r2,142
ldi r3,188
ldi r4,356
ldi r5,76
ldi r0,ink_color
call fill_area
ldi r6,help_lines&65535
ldi r7,16
ldi r3,198
help_line:
ldi r2,154
ld r0,[r6]
call mint_label
ldi r0,16
add r3,r0
inc r6
inc r6
ldi r0,help_title&65535
cmp r6,r0
jnz help_line
ldi r6,help_buttons&65535
call ui_draw
jmp present
