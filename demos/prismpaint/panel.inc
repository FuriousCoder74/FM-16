help:
ldi r10,instructions
jmp panel
failed:
ld r0,[r10],io_op
ldi r1,1
cmp r0,r1
jnz show_error
test r8,r8
jnz quit
call restore_art
show_error:
ldi r10,error_text
jmp panel
saved:
ldi r10,success
panel:
call screen
int 0
panel_wait:
ld r0,[r12],KEY-MODEL
test r0,r0
jz panel_wait
jl panel_wait
ldi r1,27
cmp r0,r1
jz quit
ldi r10,0
ldi r11,16
jmp show
.include "screen.inc"
error_text: .string "DISK ERROR. CHECK ORIGINAL MEDIA AND WRITE ACCESS.\nPRESS A KEY.\0"
success: .string "SAVED CANVAS.IMG AND ART.PAL. PRESS A KEY.\0"
instructions: .string "PRISMPAINT    /    FURYSTUDIO\n\nDRAG TO DRAW. RIGHT BUTTON SAMPLES INK.\nSPACE   OPEN PALETTE THEN CLICK A COLOR\nR G B   CYCLE RED GREEN BLUE OF CURRENT INK\nF       FILL AT NEXT CLICK\nC       COVER CANVAS WITH INK\nU       UNDO LAST EDIT\nS       SAVE TO ORIGINAL DISK\nP       PRINT CANVAS    ESC CANCEL DURING PRINT\nI       IMPORT GRAYSCALE SCAN\nO       RELOAD\nESC     RETURN TO FURYOS WITHOUT SAVING\n\nPRESS A KEY TO RESUME.\0"
printed_text: .string "PRINT COMPLETE. PREVIEW IN THE FURYLINK MENU. PRESS A KEY.\0"
link_problem: .string "CANCELLED OR DEVICE UNAVAILABLE. CHECK FURYLINK. PRESS A KEY.\0"
