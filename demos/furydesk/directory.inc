; One 512-byte view per physical slot. A view starts with the ordinary
; window rectangle, followed by its identity, path and eight copied rows.
.equ folders,0x4000
.equ view_size,512
.equ device_ptr,8
.equ details,10
.equ notice,12
.equ page_num,14
.equ rows,16
.equ more,18
.equ chosen,20
.equ path_len,22
.equ root_len,24
.equ too_long,26
.equ restore_row,28
.equ pathname,32
.equ entries,160

; A single v1 request and ROM continuation shared by all views.
.equ job,138
.equ owner,140
.equ remaining,142
.equ source_row,144
.equ skip_pages,146
.equ skip_rows,148
.equ request,0x400
.equ roots,0x240
.section DRAM
.org 0x100000+roots
.string "DISK:/\0\0LINK1:/\0LINK2:/\0LINK3:/\0LINK4:/\0"
.org 0x100400
.section PRAM

; R6 volume descriptor -> R4 window, R5 = 16. No label resolution.
volume_view:
mov r4,r6
ldi r5,volumes
sub r4,r5
ldi r5,3
shl r4,r5
ldi r5,folders
add r4,r5
ldi r5,16
ret

init_views:
ldi r6,volumes
ldi r7,16
init_view:
call volume_view
st r6,[r4],device_ptr
ldi r0,0
st r0,[r4],details
st r0,[r4],rows
st r0,[r4],more
ldi r0,msg_changed
st r0,[r4],notice
call device_offset
mov r2,r0
ldi r3,16
ldi r0,7
test r2,r2
jnz root_size
dec r0
root_size:
st r0,[r4],root_len
st r0,[r4],path_len
ldi r0,4
copy_root:
ld r1,[r2],roots
st r1,[r4],pathname
inc r2
inc r2
inc r4
inc r4
dec r0
jnz copy_root
ldi r0,64
add r6,r0
ldi r0,end_volumes
cmp r6,r0
jnz init_view

layout_views:
ldi r4,folders
ldi r5,16
ldi r2,38
ldi r3,62
layout_view:
st r2,[r4]
st r3,[r4],2
ldi r0,420
st r0,[r4],4
ldi r0,218
st r0,[r4],6
ldi r0,18
add r2,r0
ldi r0,22
add r3,r0
ldi r0,view_size
add r4,r0
ldi r0,folders+5*view_size
cmp r4,r0
jl layout_view
ret

; Called on a hardware identity change even if the view is covered.
; Discard the selection, path and continuation together.
invalidate_view:
call volume_view
ldi r0,msg_changed
st r0,[r4],notice
ldi r0,0
st r0,[r10],last_click
st r0,[r4],rows
st r0,[r4],more
st r0,[r4],chosen
st r0,[r4],restore_row
st r0,[r10],search_view
st r0,[r4],too_long
st r0,[r4],details
ld r1,[r10],owner
cmp r4,r1
jnz forget_path
st r0,[r10],owner
st r0,[r10],job
forget_path:
ld r1,[r4],root_len
st r1,[r4],path_len
add r4,r1
stb r0,[r4],pathname
ret

; Opening a shelf icon always starts at the physical root.
browse_drive:
ld r6,[r10],active
ldi r7,16
ld r0,[r6],presence
test r0,r0
jz drives
ld r0,[r6],probe_error
test r0,r0
jnz drives
call volume_view
mov r6,r4
call raise_window
ld r0,[r10],warning
test r0,r0
jnz update
ld r0,[r6],root_len
jmp set_length

parent_path:
ld r0,[r6],path_len
ld r1,[r6],root_len
cmp r0,r1
jle update
mov r2,r6
ldi r3,16
add r2,r0
last_slash:
dec r2
dec r0
cmp r0,r1
jle restore_parent
ldb r4,[r2],pathname
ldi r5,47
cmp r4,r5
jnz last_slash
restore_parent:
call history_address
ld r1,[r4]
ldi r2,7
and r2,r1
st r2,[r6],restore_row
ldi r2,3
shr r1,r2
inc r1
st r1,[r6],page_num
jmp write_length

; Store an absolute visible row at each ancestor's path length. Each
; view has 128 words at 4A00..4EFF. There are fewer than 32768 clusters
; on either medium, and each live file or folder occupies at least one.
history_address:
mov r4,r6
ldi r5,folders
sub r4,r5
ldi r5,1
shr r4,r5
ldi r5,folders+5*view_size
add r4,r5
add r4,r0
add r4,r0
ldi r5,16
ret

set_length:
ldi r1,1
st r1,[r6],page_num
write_length:
st r0,[r6],path_len
mov r2,r6
ldi r3,16
add r2,r0
ldi r0,0
stb r0,[r2],pathname
jmp restart_list

; R4 points at a selected directory entry. Validate the complete length
; before touching the current path. A 12-byte basename needs no NUL.
enter_child:
ld r0,[r6],path_len
ld r1,[r6],root_len
cmp r0,r1
jz count_child
inc r0
count_child:
push r4
ldi r1,12
child_byte:
ldb r2,[r4]
test r2,r2
jz child_length
inc r4
inc r0
dec r1
jnz child_byte
child_length:
pop r4
ldi r1,127
cmp r0,r1
jle append_child
ldi r0,1
st r0,[r6],too_long
jmp repaint_client
append_child:
push r0
push r4
ld r0,[r6],path_len
call history_address
ld r0,[r6],page_num
dec r0
ldi r1,3
shl r0,r1
ld r1,[r6],chosen
add r0,r1
st r0,[r4]
pop r4
pop r0
mov r2,r6
ldi r3,16
ld r1,[r6],path_len
add r2,r1
ld r5,[r6],root_len
cmp r1,r5
ldi r5,16
jz copy_child
ldi r5,47
stb r5,[r2],pathname
ldi r5,16
inc r2
inc r1
copy_child:
cmp r0,r1
jz set_length
push r0
ldb r0,[r4]
stb r0,[r2],pathname
pop r0
inc r1
inc r2
inc r4
jmp copy_child

previous_page:
ld r0,[r6],page_num
dec r0
jz update
st r0,[r6],page_num
jmp restart_list
next_page:
ld r0,[r6],more
test r0,r0
jz update
ld r0,[r6],page_num
inc r0
st r0,[r6],page_num
ld r0,[r10],owner
cmp r0,r6
jz begin_page

; Backwards or another view took the cursor. Replay in disk order and
; count visible pages, not raw slots. A new job supersedes a pending one.
restart_list:
ld r4,[r10],job
test r4,r4
jz new_listing
ldi r5,16
ldi r0,msg_retry
st r0,[r4],notice
new_listing:
st r6,[r10],owner
ldi r0,1
st r0,[r10],request
dec r0
st r0,[r10],request+2
st r0,[r10],request+4
st r0,[r10],request+6
st r0,[r10],request+10
st r0,[r10],remaining
st r0,[r10],skip_rows
ld r0,[r6],page_num
dec r0
st r0,[r10],skip_pages
mov r4,r6
ldi r5,16
ldi r2,request+16
ldi r3,16
copy_path:
ldb r0,[r4],pathname
stb r0,[r2]
inc r4
inc r2
test r0,r0
jnz copy_path
begin_page:
st r6,[r10],job
ldi r0,msg_reading
st r0,[r6],notice
ldi r0,0
ld r1,[r6],restore_row
st r1,[r6],chosen
st r0,[r6],restore_row
st r0,[r6],rows
st r0,[r6],more
st r0,[r6],too_long
jmp repaint_client

; Advance at most one synchronous selector per trip through the event
; loop. The loading notice hides partial results until the page is ready.
directory_step:
ld r6,[r10],job
ldi r7,16
ld r0,[r10],remaining
test r0,r0
jnz scan_row
ldi r2,request
ldi r3,16
ldi r0,14
int 3
test r0,r0
jnz listing_failed
ld r4,[r6],device_ptr
ldi r5,16
ld r0,[r4],gen_lo
ld r1,[r10],request+12
cmp r0,r1
jnz listing_failed
ld r0,[r4],gen_hi
ld r1,[r10],request+14
cmp r0,r1
jnz listing_failed
ld r0,[r10],request+8
st r0,[r10],remaining
ldi r0,request+272
st r0,[r10],source_row
scan_row:
ld r0,[r10],remaining
test r0,r0
jz check_end
ld r4,[r10],source_row
ldi r5,16
mov r2,r4
ldi r3,16
call visible_entry
jz consume_row
ld r0,[r10],skip_pages
test r0,r0
jz cache_row
ld r1,[r10],skip_rows
inc r1
ldi r2,8
cmp r1,r2
jl skipping
dec r0
st r0,[r10],skip_pages
ldi r1,0
skipping:
st r1,[r10],skip_rows
jmp consume_row
cache_row:
ld r0,[r6],rows
ldi r1,8
cmp r0,r1
jnz check_search
ld r0,[r10],search_view
cmp r6,r0
jnz have_more
ld r0,[r6],page_num
inc r0
st r0,[r6],page_num
ldi r0,0
st r0,[r6],rows
check_search:
ld r1,[r10],search_view
cmp r1,r6
jnz cache_entry
push r4
mov r2,r4
ldi r4,find_name
ldi r5,16
ldi r1,12
match_search:
ldb r0,[r2]
ldb r3,[r4]
cmp r0,r3
jnz next_search
test r0,r0
jz found_search
ldi r3,16
inc r2
inc r4
dec r1
jnz match_search
found_search:
ldi r0,0
st r0,[r10],search_view
ld r0,[r6],rows
st r0,[r6],chosen
next_search:
pop r4
ld r0,[r6],rows
cache_entry:
mov r2,r0
ldi r3,16
inc r0
st r0,[r6],rows
ldi r1,5
shl r2,r1
add r2,r6
ldi r1,16
copy_entry:
ld r0,[r4]
st r0,[r2],entries
inc r2
inc r2
inc r4
inc r4
dec r1
jnz copy_entry
consume_row:
ld r0,[r10],source_row
ldi r1,32
add r0,r1
st r0,[r10],source_row
ld r0,[r10],remaining
dec r0
st r0,[r10],remaining
jmp scan_row
check_end:
ld r0,[r10],request+10
test r0,r0
jz step_done
jmp page_ready
have_more:
; Leave the first visible item of the next page unconsumed.
ldi r0,1
st r0,[r6],more
page_ready:
ld r0,[r6],chosen
ld r1,[r6],rows
cmp r0,r1
jl valid_selection
ldi r0,0
st r0,[r6],chosen
valid_selection:
ldi r0,0
st r0,[r6],notice
jmp finish_job
listing_failed:
ldi r0,msg_retry
st r0,[r6],notice
ldi r0,0
st r0,[r6],rows
st r0,[r10],owner
finish_job:
ldi r0,0
st r0,[r10],search_view
st r0,[r10],job
call invalidate_client
step_done:
ret

; R2:R3 points to a list record. Hide hidden entries and the parent
; navigation record consistently in DIR and both browser layouts.
visible_entry:
ld r0,[r2],12
ldi r1,4
test r0,r1
jnz hidden_entry
ld r0,[r2]
ldi r1,0x2e2e
cmp r0,r1
jnz entry_visible
ldb r0,[r2],2
test r0,r0
ret
hidden_entry:
ldi r0,0
test r0,r0
entry_visible:
ret
