\clearpage

# CPU and memory

Choose **Tools → CPU & Memory** (Command-7). The debugger starts
a separate headless FM-16 with the current disk. It leaves any running
Mac emulator and its mounted media alone.

![](debug.png){width=82%}

1. With the bundled Tidepool disk, choose **Reset**. Select Core 0,
   set **Ticks** to 60000000, enter `FRAME` in **PC or symbol**, and
   choose **Run until**. Check the status line. A successful stop reports
   `until` and Core 0 PC 0001B0 for this build. A `limit` result means
   the tick allowance expired first.
2. **Step** advances the entire machine until the selected core retires
   an instruction or reaches the tick limit. A waiting instruction may
   need a reply or device event. **Run** advances exactly the entered
   ticks. Each action starts at the previous stop.
3. Set **Memory** to `100000` and choose **Inspect**. The eight rows
   show 128 bytes of DRAM. Addresses use hex. Stay within one memory
   region and outside I/O. Scroll down to see the hardware status.
4. For your own disk choose **Open disk** and **Load .map**. Load a
   symbol map from the same build. Names are case-sensitive. Enter an
   even hexadecimal PC to stop without a map.

**PC** is the program counter. **IR** is the latched instruction and can
still show the previous instruction at a fetch boundary. Check the fault
code, pending IRQ bits, mask and outgoing FIFO counts on both cores.

