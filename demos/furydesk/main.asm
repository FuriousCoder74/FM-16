; FuryDesk 0.9. R10:R11 = state in low DRAM, R12:R13 = system registers.
; The loader sets SP to 13F000, clear of the ROM session and IRQ vectors.
.equ modal,0x5340      ; 0 desktop, 1 preferences, 2 saving, 3 calculator, 4 help
.equ calc_modal,3
.equ help_modal,4
.equ open_count,0      ; stacking order is independent of the window records
.equ active,2          ; physical descriptor address, independent of icon order
.equ icon_count,4
.equ held,6
.equ page_bank,8       ; next drawing surface (VRAM bank 4 or 0)
.equ unpainted,10
.equ rescan,12
.equ dirty,14
.equ page_record,16    ; previous scene on the current drawing page
.equ menu_open,18
.equ capture,20        ; 0 none, 1 move, 2 size
.equ start_x,22
.equ start_y,24
.equ tracking,26       ; crossed the drag threshold
.equ content_x,28
.equ content_y,30
.equ icons,32          ; up to five pointers into the descriptor array
.equ order,48          ; front first, up to eight pointers
.equ drive_win,64      ; each record holds x, y, width and height
.equ about_win,72
.equ preview,128       ; proposed geometry during capture
.equ escape_down,136
.equ volumes,256       ; five 64-byte records
.equ end_volumes,volumes+5*64
.equ shelf_top,37
.equ shelf_gap,66

.equ page_a,0x300
.equ page_b,0x380
.equ drive_x,24
.equ drive_y,43
.equ drive_w,374
.equ drive_h,136
.equ about_x,169
.equ about_y,156
.equ about_w,354
.equ about_h,148

.section DRAM
.word 1,volumes,0,0,4,2,1,1
.org 0x100000+order
.word drive_win
.org 0x100000+drive_win
.word drive_x,drive_y,drive_w,drive_h
.word about_x,about_y,about_w,about_h
.equ last_click,150
.equ prior_click,152
.equ click_low,154
.equ click_high,156

.section PRAM
ldi r10,0
ldi r11,16
ldi r12,0
ldi r13,242
ldi r0,4
st r0,[r12],MODE-MODEL
ldi r0,640
st r0,[r12],STRIDE-MODEL
ldi r0,0
st r0,[r12],BACK-MODEL
st r0,[r12],HOT-MODEL
; Use the ROM arrow with automatic tracking. Put hardware activity in the menu.
ldi r0,1
st r0,[r12],CURSOR-MODEL
ldi r0,620
st r0,[r12],ICON_X-MODEL
ldi r0,2
st r0,[r12],ICON_Y-MODEL
ld r0,[r12],BUTTONS-MODEL
st r0,[r10],held

call init_files
call probe_launch
call init_terms
call init_views
call init_prefs
update:
call watch_media
ld r0,[r10],rescan
test r0,r0
jz compose
call read_volumes
compose:
ld r0,[r10],dirty
test r0,r0
jz idle
call paint
ld r0,[r10],rescan
test r0,r0
jnz update
idle:
ld r0,[r10],modal
ldi r1,2
cmp r0,r1
jz save_prefs
test r0,r0
jnz wait_input
ld r0,[r10],action_state
ldi r1,checking
cmp r0,r1
jz check_request
ldi r1,writing
cmp r0,r1
jz commit_request
ld r0,[r10],term_job
test r0,r0
jz browser_idle
call shell_step
jmp input
browser_idle:
ld r0,[r10],job
test r0,r0
jz wait_input
call directory_step
jmp input
wait_input:
ld r0,[r10],action_state
ldi r1,waiting_drop
cmp r0,r1
jz finish_drop
ldi r0,1152
st r0,[r12],ACK0-MODEL
ld r0,[r12],KEYS-MODEL
test r0,r0
jnz input
; A flip can span several frames. Do not sleep through a button release
; that happened during a redraw.
ld r0,[r12],BUTTONS-MODEL
ldi r1,1
and r0,r1
ld r1,[r10],held
cmp r0,r1
jnz input
wait 1152
input:
ld r0,[r12],KEY_OVERFLOW-MODEL
test r0,r0
jz keys_loop
st r0,[r12],KEY_OVERFLOW-MODEL
ldi r0,0
st r0,[r10],escape_down
st r0,[r10],repeat_key
st r0,[r10],last_click
st r0,[r10],menu_open
st r0,[r10],action_state
call cancel_capture
discard:
ld r0,[r12],KEY-MODEL
test r0,r0
jnz discard
ld r0,[r12],BUTTONS-MODEL
st r0,[r10],held
jmp update

keys_loop:
ld r0,[r12],KEY-MODEL
test r0,r0
jz pointer
jmp key_event
key_press:
test r0,r0
jl keys_loop
ldi r1,0
st r1,[r10],last_click
ld r1,[r10],modal
ldi r2,calc_modal
cmp r1,r2
jz calculator_key
ldi r2,help_modal
cmp r1,r2
jz help_key
test r1,r1
jnz prefs_key
ld r1,[r10],action_state
test r1,r1
jnz action_key
ldi r1,27
cmp r0,r1
jz escape
ld r1,[r10],capture
test r1,r1
jnz keys_loop
ld r1,[r10],menu_open
test r1,r1
jz dispatch_key
; Only the four menu accelerators and Escape are active in the menu.
ldi r1,32
not r1
and r0,r1
ldi r1,65
cmp r0,r1
jz menu_key
ldi r1,68
cmp r0,r1
jz menu_key
ldi r1,76
cmp r0,r1
jz menu_key
ldi r1,87
cmp r0,r1
jnz keys_loop
menu_key:
ldi r1,0
st r1,[r10],menu_open
inc r1
st r1,[r10],dirty
global_key:
ldi r1,9
cmp r0,r1
jz next_drive
ldi r1,32
not r1
and r0,r1
ldi r1,84
cmp r0,r1
jz new_terminal
ldi r1,70
cmp r0,r1
jz browse_drive
ldi r1,87
cmp r0,r1
jz cycle_focus
ldi r1,76
cmp r0,r1
jz reset_layout
ldi r1,81
cmp r0,r1
jz quit
ldi r1,82
cmp r0,r1
jz refresh
ldi r1,68
cmp r0,r1
jz drives
ldi r1,65
cmp r0,r1
jz about
jmp keys_loop

escape:
ld r0,[r10],escape_down
test r0,r0
jnz keys_loop
inc r0
st r0,[r10],escape_down
ld r0,[r10],capture
test r0,r0
jnz cancel_drag
ld r0,[r10],menu_open
test r0,r0
jnz dismiss_menu
ld r0,[r10],open_count
test r0,r0
jz quit
ld r6,[r10],order
ldi r7,16
ldi r0,terminals
cmp r6,r0
jl close_window
ldi r0,folders
cmp r6,r0
jl terminal_escape
jmp close_window

pointer:
ld r0,[r12],BUTTONS-MODEL
ldi r1,1
and r0,r1
ld r1,[r10],held
st r0,[r10],held
ld r2,[r12],MX-MODEL
ld r3,[r12],MY-MODEL
ld r4,[r10],capture
test r4,r4
jnz drag_pointer
cmp r0,r1
jle update
ld r0,[r10],term_job
test r0,r0
jnz update
call clear_warning_bar
ld r0,[r10],modal
ldi r1,calc_modal
cmp r0,r1
jz calculator_click
ldi r1,help_modal
cmp r0,r1
jz help_click
test r0,r0
jnz prefs_click
ld r0,[r10],action_state
test r0,r0
jnz action_click
ld r0,[r10],last_click
st r0,[r10],prior_click
ldi r0,0
st r0,[r10],last_click
ld r0,[r10],menu_open
test r0,r0
jnz menu_click
ldi r0,19
cmp r3,r0
jge hit_windows
ldi r0,104
cmp r2,r0
jl about
ldi r0,168
cmp r2,r0
jl drives
ldi r0,225
cmp r2,r0
jl about
ldi r0,300
cmp r2,r0
jl show_menu
ldi r0,345
cmp r2,r0
jl browse_drive
ldi r0,420
cmp r2,r0
jl new_terminal
ldi r0,494
cmp r2,r0
jl quit
ldi r0,555
cmp r2,r0
jl open_prefs
ldi r0,604
cmp r2,r0
jl open_calculator
ldi r0,620
cmp r2,r0
jl open_help
jmp update

desktop_click:
ldi r0,556
cmp r2,r0
jl update
ldi r0,636
cmp r2,r0
jge update
ldi r0,shelf_top-4
sub r3,r0
jl update
mov r0,r3
ldi r1,shelf_gap
mod r3,r1
ldi r2,45
cmp r3,r2
jge update
div r0,r1
ld r1,[r10],icon_count
cmp r0,r1
jge update
call icon_address
call click_item
jz browse_drive
jmp show_drive

next_drive:
ldi r0,0
ld r1,[r10],active
ldi r2,icons
ldi r3,16
ld r4,[r10],icon_count
find_active:
ld r5,[r2]
inc r0
cmp r0,r4
jge wrap
inc r2
inc r2
cmp r1,r5
jnz find_active
jmp select_icon
wrap:
ldi r0,0
select_icon:
call icon_address
jmp show_drive
icon_address:
add r0,r0
mov r2,r0
ldi r3,16
ld r4,[r2],icons
st r4,[r10],active
ret
show_drive:
ldi r0,1
st r0,[r10],dirty
drives:
ldi r6,drive_win
jmp focus_window
about:
ldi r6,about_win
jmp focus_window
repaint:
ldi r0,1
st r0,[r10],dirty
jmp update
refresh:
ldi r0,1
st r0,[r10],rescan
jmp update
quit:
; Force a fresh monitor console even when page A is active.
ldi r9,0
int 1

.include "drives.inc"
.include "directory.inc"
.include "browser.inc"
.include "terminal.inc"
.include "editor.inc"
.include "shell.inc"
.include "term_io.inc"
.include "file_paths.inc"
.include "launch.inc"
.include "prefs.inc"
.include "calculator.inc"
.include "../deskcalc/calculator.inc"
.include "help.inc"
.include "file_service.inc"
.include "file_input.inc"
.include "file_draw.inc"
.include "damage.inc"
.include "occlusion.inc"
.include "term_draw.inc"
.include "windows.inc"
.include "folder_draw.inc"
.include "frames.inc"
.include "render.inc"
