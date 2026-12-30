; Embed the same client that runs under the SDK standalone adapter.
open_calculator:
ld r0,[r10],job
test r0,r0
jnz update
call app_init
ldi r0,calc_modal
st r0,[r10],modal
jmp repaint
calculator_key:
call app_key
jmp calculator_result
calculator_click:
call app_click
calculator_result:
test r0,r0
jz keys_loop
dec r0
jz repaint
ldi r0,0
st r0,[r10],modal
ldi r0,2
st r0,[r10],unpainted
jmp repaint

draw_calculator:
call client_done
call app_draw
jmp present
