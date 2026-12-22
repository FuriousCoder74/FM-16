\clearpage

# Budget and profiler

Choose **Tools → Budget & Profiler** (Command-8). The budget describes
the executable on disk. The measurements describe the live debugger.

![](profile.png){width=82%}

1. Select a disk. For each memory region, compare resident BOOT.EXE
   bytes with capacity. This includes zero-filled ranges. It excludes
   stacks, subsequent disk transfers and runtime allocations. Tidepool
   streams its lookup table after boot, so its initial LUT bar reads zero.
2. In **CPU & memory**, stop at `FRAME` as described in the debugger
   chapter. Enter 400000 ticks and click **Profile**. The profiler
   advances the same session by one 60 Hz frame. Click **Profile**
   again for the next interval, or reset and repeat to compare builds.
3. Compare instructions retired, blocked ticks, bus-stage ticks and time
   with a full outgoing pipe. A core waiting for VBLANK can spend most
   of a frame blocked while the display and audio continue.
4. Read the disk, GPU and four DMA busy times. Scroll down to see bus
   requests, grants and reserved ticks with requests pending. A stalled
   request can be counted on successive ticks. Several controllers
   operate simultaneously, so busy times can overlap.

The last measurement stays visible until reset, another profile or a disk
change. Check its ending tick before comparing it with a later CPU state.
Use the same disk, boot point and duration when comparing performance.

