; Space opens a 16 by 16 palette in low resolution. Build one row at a
; time above the row table so even a full-size image remains untouched.
swatches:
ld r0,[r10],grid_on
test r0,r0
jnz show
ldi r0,1
st r0,[r10],grid_on
ldi r2,1
ldi r0,5
int 4
ldi r8,0
ldi r4,0
ldi r5,32
swatch_row:
ldi r2,0xf240
ldi r3,19
ldi r6,16
cell:
ldi r7,20
pixel:
stb r8,[r2]
inc r2
dec r7
jnz pixel
inc r8
dec r6
jnz cell
ldi r9,12
call repeat_row
ldi r1,256
cmp r8,r1
jnz swatch_row
ld r0,[r10],ink
ldi r2,0xf240
ldi r1,320
strip:
stb r0,[r2]
inc r2
dec r1
jnz strip
ldi r9,8
call repeat_row
jmp loop
repeat_row:
ldi r2,0xf240
ldi r6,320
call copy
add r4,r6
dec r9
jnz repeat_row
ret
choose:
ldi r1,192
cmp r9,r1
jc show
ldi r1,20
div r8,r1
ldi r1,12
div r9,r1
ldi r1,16
mul r9,r1
add r8,r9
mov r4,r8
jmp set_ink
red:
ldi r8,2048
ldi r9,63488
jmp channel_edit
green:
ldi r8,32
ldi r9,2016
jmp channel_edit
blue:
ldi r8,1
ldi r9,31
channel_edit:
call snapshot
ld r2,[r10],ink
add r2,r2
ldi r3,16
ld r0,[r2],colors
mov r1,r0
add r1,r8
and r1,r9
not r9
and r0,r9
or r0,r1
st r0,[r2],colors
jmp show

; The two choice screens share three clickable, numbered rows. The
; console starts at y=24, advancing twelve scanlines per text line.
new_image:
ldi r0,0
st r0,[r10],option
ldi r10,new_text
jmp menu
presets:
ldi r0,1
st r0,[r10],option
ldi r10,preset_text
menu:
call screen
int 0
ldi r10,0
ldi r11,16
ldi r0,1
st r0,[r12],CURSOR-MODEL
call release_button
menu_wait:
ld r0,[r12],KEY-MODEL
ldi r1,27
cmp r0,r1
jz show
ldi r1,49
sub r0,r1
ldi r1,3
cmp r0,r1
jnc selected
ld r0,[r12],BUTTONS-MODEL
test r0,r0
jz menu_wait
ld r0,[r12],MY-MODEL
ldi r1,42
sub r0,r1
ldi r1,24
div r0,r1
ldi r1,3
cmp r0,r1
jc show
selected:
ld r1,[r10],option
test r1,r1
jnz palette_set
test r0,r0
jz low_res
dec r0
jnz custom
ldi r8,640
ldi r9,400
jmp blank
low_res:
ldi r8,320
ldi r9,200
blank:
call snapshot
st r8,[r10],width
st r9,[r10],height
call dimensions
ldi r0,0
call wipe
jmp reset_view
palette_set:
mov r8,r0
call snapshot
ldi r0,9
shl r8,r0
ldi r2,sets&65535
add r2,r8
apply_set:
ldi r3,48
ldi r4,colors
ldi r5,16
ldi r6,512
call copy
jmp reset_view

custom:
ldi r10,width_text
call screen
int 0
ldi r10,0
ldi r11,16
ldi r0,640
call read_size
test r0,r0
jz show
st r0,[r10],new_w
ldi r10,height_text
call screen
int 0
ldi r10,0
ldi r11,16
ldi r0,400
call read_size
test r0,r0
jz show
mov r9,r0
ld r8,[r10],new_w
jmp blank
read_size:
st r0,[r10],option
ldi r0,0
st r0,[r10],number
size_key:
ld r0,[r12],KEY-MODEL
ldi r1,27
cmp r0,r1
jz cancel_size
ldi r1,13
cmp r0,r1
jz accept_size
ldi r1,8
cmp r0,r1
jz delete_digit
ldi r1,48
sub r0,r1
ldi r1,10
cmp r0,r1
jc size_key
ld r2,[r10],number
mul r2,r1
add r2,r0
ld r1,[r10],option
cmp r2,r1
jg size_key
test r2,r2
jz size_key
st r2,[r10],number
add r0,r0
ldi r10,digits
add r10,r0
jmp echo
delete_digit:
ld r0,[r10],number
test r0,r0
jz size_key
ldi r1,10
div r0,r1
st r0,[r10],number
ldi r0,8
sub r8,r0
ldi r10,space_text
echo:
ldi r11,0
int 0
ldi r10,0
ldi r11,16
; Recompute the cursor from digit count after each edit.
ldi r8,15392+24*640
ldi r9,32
ld r0,[r10],number
ldi r1,10
digit_width:
test r0,r0
jz size_key
ldi r2,8
add r8,r2
div r0,r1
jmp digit_width
accept_size:
ld r0,[r10],number
test r0,r0
jz size_key
ret
cancel_size:
ldi r0,0
ret

; Display a status message without waiting for input.
busy_screen:
call screen
int 0
ldi r10,0
ldi r11,16
ret
help:
ldi r10,instructions
jmp panel
empty_clip:
ldi r10,copy_text
jmp panel
print_size:
ldi r10,size_text
jmp panel
show_error:
ldi r10,error_text
jmp panel
saved:
ldi r10,success
panel:
call screen
int 0
call release_button
panel_wait:
ld r0,[r12],BUTTONS-MODEL
test r0,r0
jnz resume
ld r0,[r12],KEY-MODEL
test r0,r0
jle panel_wait
ldi r1,27
cmp r0,r1
jz quit
resume:
ldi r10,0
ldi r11,16
jmp show
release_button:
ld r0,[r12],BUTTONS-MODEL
test r0,r0
jnz release_button
ret
.include "screen.inc"
digits: .string "0\0001\0002\0003\0004\0005\0006\0007\0008\0009\0"
space_text: .string " \0"
new_text: .string "NEW IMAGE  /  KEEP CURRENT PALETTE\n\n   1   320 X 200    LOW RESOLUTION\n\n   2   640 X 400    HIGH RESOLUTION\n\n   3   CUSTOM SIZE  /  TYPE WIDTH AND HEIGHT\n\nCLICK A ROW OR PRESS 1 TO 3. ESC CANCELS.\0"
width_text: .string "WIDTH  /  1 TO 640    ENTER TO ACCEPT    ESC CANCELS\n\n\0"
height_text: .string "HEIGHT  /  1 TO 400    ENTER TO ACCEPT    ESC CANCELS\n\n\0"
preset_text: .string "PALETTE SETS  /  RECOLOR THE ENTIRE IMAGE\n\n   1   PRISM  /  STUDIO COLORS AND HUE RAMPS\n\n   2   GRAYSCALE  /  BLACK TO WHITE\n\n   3   RGB CUBE  /  8 RED X 8 GREEN X 4 BLUE\n\nCLICK A ROW OR PRESS 1 TO 3. ESC CANCELS.\0"
copy_text: .string "CHOOSE COPY AND DRAG A RECTANGLE FIRST. CLICK TO RESUME.\0"
size_text: .string "PRINT NEEDS A 320 X 200 IMAGE. CLICK TO RESUME.\0"
saving_text: .string "SAVING IMAGE AND PALETTE... KEEP THE DISK INSERTED.\0"
opening_text: .string "OPENING IMAGE AND PALETTE...\0"
error_text: .string "DISK ERROR. CHECK ORIGINAL MEDIA AND WRITE ACCESS. CLICK TO RESUME.\0"
success: .string "SAVED IMAGE AND PALETTE. CLICK OR PRESS A KEY.\0"
instructions: .string "PRISMPAINT    /    FURYSTUDIO\n\nN     NEW IMAGE    320 X 200 / 640 X 400 / CUSTOM\nD     SOLID PEN    6 STIPPLE   7 WOOD   8 WEAVE\nE     ERASE        PAINT WITH COLOR ZERO\n1 2 3 4 5 9        BRUSH WIDTH IN PIXELS\nF     FILL         CLICK INSIDE A REGION\nK     PICK         CLICK A PIXEL OR USE THE RIGHT BUTTON\nX     COPY         DRAG A RECTANGLE THEN CLICK TO PASTE\nV     PASTE        PLACE ANOTHER COPY AT ITS TOP LEFT\nZ     ZOOM         CLICK TO ENLARGE UP TO 8X\n0     1X           RETURN TO FULL VIEW\nSPACE INK          CLICK ONE OF 256 COLORS\nM     RGB          EDIT INK WITH RED GREEN AND BLUE SLIDERS\nA     SETS         CHOOSE A PALETTE\nR G B              STEP THE CURRENT RED GREEN OR BLUE VALUE\nC     ALL          COVER THE CANVAS WITH INK\nU     UNDO         RESTORE LAST SNAPSHOT\nT     SIDE         MOVE TOOLS LEFT OR RIGHT\nJ     HIDE         HIDE OR SHOW TOOLS\nS O   SAVE OPEN    WRITE OR RELOAD THIS DISK\nP I   PRINT SCAN   320 X 200 FURYLINK\nESC                EXIT TO FURYOS WITHOUT SAVING\n\nCLICK OR PRESS A KEY TO RESUME.\0"
printed_text: .string "PRINT COMPLETE. PREVIEW IN THE FURYLINK MENU. PRESS A KEY.\0"
link_problem: .string "CANCELLED OR DEVICE UNAVAILABLE. CHECK FURYLINK. PRESS A KEY.\0"
