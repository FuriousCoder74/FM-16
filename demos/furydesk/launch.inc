; The standard ROM returns FFFF. Accept only the preview v1 signature and
; a real physical host ID. Never infer support from the FuryOS version.
.equ launch_op,19
.equ launch_host,0x4f1e
.section DRAM
launch_suffix: .string ".EXE\0"
launch_title: .string "Run program   /   Normal exit reloads FuryDesk\0"
launch_ready: .string "Quit to READY   /   Then enter this command\0"
launch_cmd: .string "RUN\0"
launch_loss: .string "Terminal drafts and history will be lost.\0"
launch_disk: .string "Keep the system disk mounted. Restart if needed.\0"
launch_manual: .string "To return, run FuryDesk's BOOT.EXE from READY.\0"
launch_leave: .string "Returning to READY...\0"
launch_start: .string "Starting program...\0"
launch_reject: .string "Launch refused. Check disks and active transfers.\0"
launch_self: .string "This copy of FuryDesk is already running.\0"
launch_run: .string "Run\0"
launch_quit: .string "Quit\0"
.section PRAM

probe_launch:
ldi r0,0xfde5
ldi r1,0
int 5
ldi r1,0xd610
sub r0,r1
ldi r1,5
cmp r0,r1
jc no_launch
inc r0
st r0,[r10],launch_host
ret
no_launch:
ldi r0,0
st r0,[r10],launch_host
ret

; Double-click and Return use the name copied from the bounded directory
; row. Non-program files retain the details shortcut.
launch_selection:
mov r2,r4
ldi r3,16
ldi r4,new_name
ldi r1,12
call copy_count
ldi r2,new_name
call executable_name
jz selected_program
ldi r1,1
st r1,[r6],details
jmp repaint_client
selected_program:
call get_selection
test r0,r0
jnz file_failed
jmp start_launch

; Terminal RUN accepts exactly one .EXE path, relative or physical.
launch_command:
mov r8,r2
call valid_tail
jnz run_usage
mov r2,r8
call executable_name
jnz run_usage
mov r2,r8
call normalize_path
test r0,r0
jz path_error
st r0,[r10],from_device
st r0,[r10],to_device
ldi r0,0
st r0,[r10],snapshot_valid
st r0,[r10],explicit_yes
ldi r2,path_buf
ldi r4,path_one
call copy_low
start_launch:
ldi r0,launch_op
st r0,[r10],file_op
jmp stage_paths
run_usage:
ldi r0,term_run&65535
jmp command_error
executable_name:
call last_part
mov r0,r2
sub r0,r4
ldi r1,5
cmp r0,r1
jl word_done
ldi r1,4
sub r2,r1
ldi r4,launch_suffix&65535
jmp same_text

validate_launch:
ld r0,[r10],launch_host
test r0,r0
jz launch_valid
dec r0
ld r1,[r10],file_binding
cmp r0,r1
jnz launch_valid
ld r2,[r10],file_leaf
ldi r3,16
ldb r0,[r2],-2
ldi r1,58
cmp r0,r1
jnz launch_valid
ldi r4,boot_name&65535
call same_text
ldi r0,launch_self&65535
jz word_done
launch_valid:
ldi r0,0
ret

; Called after a second stat and hardware check. Copy the immutable
; device binding, identity and reviewed physical path into a v1 request.
commit_launch:
call sync_input
ld r0,[r10],launch_host
test r0,r0
jz quit
ldi r0,1
st r0,[r10],request
ldi r2,file_binding
ldi r3,16
ldi r4,request+2
ldi r5,16
ldi r1,3
call copy_word
ldi r2,source_info
ldi r1,12
call copy_word
ldi r2,path_one
call copy_low
ldi r2,request
ldi r3,16
ldi r0,0xfde5
ldi r1,1
int 5
ldi r0,launch_reject&65535
jmp file_failed

draw_launch:
ld r0,[r10],launch_host
test r0,r0
ldi r0,launch_ready&65535
jz launch_heading
ldi r0,launch_title&65535
launch_heading:
call amber_label
ldi r2,12
ld r3,[r10],panel_top
ldi r0,20
add r3,r0
ldi r0,launch_cmd&65535
call mint_label
ldi r0,path_one
call wrapped_path
ldi r2,12
ld r3,[r10],panel_top
ldi r0,52
add r3,r0
ldi r0,launch_loss&65535
call amber_label
ldi r2,12
ldi r0,11
add r3,r0
ld r0,[r10],launch_host
test r0,r0
ldi r0,launch_manual&65535
jz launch_note
ldi r0,launch_disk&65535
launch_note:
call white_label
jmp choice_buttons
launch_button:
ldi r0,launch_tile
call stamp
push r2
push r3
ldi r0,28
add r2,r0
ldi r0,4
add r3,r0
ld r0,[r10],launch_host
test r0,r0
ldi r0,launch_quit&65535
jz launch_button_text
ldi r0,launch_run&65535
launch_button_text:
ldi r1,glyph_32
call panel_label
pop r3
pop r2
jmp mark_choice
