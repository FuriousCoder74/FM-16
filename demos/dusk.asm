.section VRAM
; Two stars and a repeating 32x32 space backdrop.
.word 0x301,96,84,64,0,0,0,0
.word 0x303,534,308,64,0,0,0,0
.word 3,0,0,128,0,192,0,0x0404
.org 0x200040
.byte 0,0,0,1,0,0,0,0
.byte 0,0,0,1,0,0,0,0
.byte 0,0,1,2,1,0,0,0
.byte 1,1,2,2,2,1,1,0
.byte 0,0,1,2,1,0,0,0
.byte 0,0,0,1,0,0,0,0
.byte 0,0,0,1,0,0,0,0
.byte 0,0,0,0,0,0,0,0
.org 0x200080
.word 1,0
.org 0x200100
.byte 3,3,0,0,0,0,0,0,3
