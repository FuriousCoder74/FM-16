.section PRAM
ldi r12,MODEL&65535
ldi r13,MODEL>>16
ldi r10,greeting&65535
ldi r11,greeting>>16
int 0
int 1
greeting: .string "HELLO FROM GEMINI-16\n\0"
