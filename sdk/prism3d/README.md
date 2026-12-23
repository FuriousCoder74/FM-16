# Prism3D assembly library

Prism3D targets the stock Gemini-16 and the Prism mode 1 framebuffer. It uses FuryASM flat sections and Python 3.9+ with no external packages. The library has no dependency on the demo, its disk resources or its music.

## Building a guest

Call `generate.generate(folder)` from [generate.py](generate.py) with an existing pathlib.Path directory. This produces sine.bin and kernels.inc, including the unrolled vector and tight triangle routines. In a flat PRAM source, include layout.asm before your entry, then include math.asm, geometry.asm, raster.asm, floor.asm and the generated kernels.inc after your code. Use paths relative to the including file. See [the disk builder](../../demos/prism3d/build.py) and [the native tests](../../tests/prism3d_library.cpp).

This is a private register convention. Save R6–R9 when calling from code that expects the usual FuryOS preservation rules. R0–R9 and flags are volatile unless specified. R10:R11 must point to 100000 hex and R12:R13 to MODEL. Reserve the first 16 KiB of shared DRAM, VRAM bank zero for uploads and separate descending stacks. Initialize each participating core. Use a single geometry producer per workspace.

~~~asm
ldi r10,0
ldi r11,16
ldi r12,0
ldi r13,242
ldi r8,P_LIST
ldi r9,16
ldi r0,1
st r0,[r10],P_PAGE
ldi r0,160
st r0,[r10],P_CX
ldi r0,100
st r0,[r10],P_CY
ldi r0,152
st r0,[r10],P_DEPTH
ldi r0,0
st r0,[r10],P_WIRE
ldi r1,8192
call p3d_euler
ldi r0,my_mesh
call p3d_mesh
test r0,r0
jnz failed
call p3d_finish
mov r2,r0
call p3d_submit
test r0,r0
jnz failed
call p3d_present
~~~

Select mode 1, zero STRIDE, initialize the palette and choose an inactive page before this example. Clear it with a FILL template through p3d_blit if needed. Define my_mesh and failed in the caller. P_PAGE is the VRAM bank number, with offset zero in the bank. Keep list, art and visible pages disjoint.

## Numbers and calls

* p3d_sin and p3d_cos take a wrapping binary turn in R0 and return signed Q2.14 in R0. The top ten bits select a sample rounded to nearest with ties to even. No interpolation. p3d_wide multiplies signed R0 and R1 exactly into low R0, high R1, using four byte products and explicit carry.
* p3d_add, p3d_sub, p3d_cross, p3d_dot, p3d_compose and p3d_transform use R0:R1 and R2:R3 as input addresses and R4:R5 as a distinct output address. XYZ triples and row-major 3×3 matrices use signed words. Dot writes one word. Compose and transform shift the sum down by seven bits, rounding toward negative infinity. Keep integer products and sums in signed word range. For rotations use Q7 coefficients and vectors of length at most 100. Dot and cross leave products unscaled.
* p3d_distance2 returns the squared distance in R0 for component differences up to 100. p3d_unit normalizes a nonzero vector of length at most 100 in place at R0:R1, using scaled integer square root and truncation to Q7. It returns one for zero, zero for success.
* p3d_euler takes yaw and pitch in R0 and R1. p3d_rotate takes and returns XYZ in R0–R2. Positive yaw moves +Z toward +X, positive pitch moves +Z toward +Y. p3d_camera subtracts eye from world and applies the current world-to-camera rotation using the vector pointer ABI. Use p3d_compose and p3d_transform for other axis orders. All model units are integral. p3d_project takes camera XYZ and returns screen XY, preserving visible Z or returning zero in R2 below Z=32. Projection uses center plus 128X/Z, center minus 128Y/Z, truncating toward zero. Keep |X| and |Y| at most 240.

## Mesh v1 and commands

Use aligned little-endian PRAM in the first 64 KiB. The two count words are 1–64 vertices and 1–128 triangles. Follow with XYZ triples centered on the object, then seven words per face. The first three words are vertex references encoded as P_VERT + 6 times the zero-based index. The next three are outward unit normal times 48, rounded. The last word is a material ramp base including ambient. Leave room for 27 brighter entries. See [mesh generation](../../demos/prism3d/assets.py).

p3d_mesh takes the PRAM offset in R0, returns zero on success and one for invalid counts, ranges, alignment or list exhaustion. Discard a failed list. It checks references, but callers must supply complete trusted records, normals and bounded coordinates. Use vertex length <=100, edge length <=170, depth 0–300, and the viewport center or a nearby screen offset. These bounds protect the signed interpolation and culling products. The mesh path expects a combined camera-relative orientation and Z translation. P_CX and P_CY set the projected origin. P_WIRE selects all face edges, including shared diagonals.

The filled path uses stable descending sums of Z, outward-normal culling, ambient plus a fixed directional dot product and one-plane clipping. A quad becomes two triangles. The painter order applies within a mesh. Submit separate objects far to near. Intersecting polygons can show ordering errors. There is no depth buffer.

R8:R9 is the list cursor in DRAM. p3d_triangle and p3d_line take an offset to contiguous XY pairs in R6 and ink in R7. Each advances R8, with maximum lengths 28 and 24 bytes. Triangles intersect the bounding box with 320×200 and rebase coordinates. Lines use signed hardware clipping. p3d_blit appends a trusted 10-word PRAM template at R0, replacing destination bank 65535 with P_PAGE. Validate source and destination extents in the calling asset builder. For direct low-level calls reserve space before writing, keep the cursor below P_LIMIT and leave four bytes for END. Split large batches at mesh boundaries, waiting for completion before reusing the list.

p3d_finish appends END and returns bytes in R0. p3d_submit takes that count in R2, transfers P_LIST to VRAM offset zero via DMA0, converts bytes to WORDS, submits and waits. p3d_wait returns zero on GPU success. p3d_upload takes near source, bank-zero destination and even byte count in R0–R2 and returns DMA error in R0. Only the display owner submits, uploads and calls p3d_present, which waits for the page latch.

p3d_floor takes horizon 1–180, yaw, signed travel and a four-byte aligned bank-zero staging offset in R0–R3. Reserve 8,000 bytes at the same offset in DRAM and VRAM. It writes 400 paired palette/matrix rows and 200 signed 16.16 inverse matrices. The sky samples texel (0,0), which must key out. Enable a wrapping tilemap, point RASTER to the uploaded base and set two slots. Swap tables at line zero. See [the demo](../../demos/prism3d/main.asm) for the double-buffer protocol.
