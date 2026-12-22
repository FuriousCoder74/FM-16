\clearpage

# Disk

Choose **Tools → Disk** (Command-6). The example lists Tidepool's
executable, lookup table and sunset. The same image feeds the debugger
and profiler. All three views use a read-only source.

![](disk.png){width=82%}

1. **Open disk** loads a 32 MiB FuryDisk and checks its FuryFS tree.
   Unmount personal disks in FM-16 first so guest writes are flushed.
   Changing disks resets the debugger and clears its symbols.
2. Select a file. **Selection** reports its cluster chain and timestamp.
   A path with a slash belongs to a subdirectory. **Extract** writes
   the file's exact byte length, following links across fragments.
3. **Verify** checks whether the source has changed and validates
   directory entries, ownership, chain lengths and a root BOOT.EXE
   when present. Reopen a changed image before continuing.
4. On a flat SDK image, type a new name such as `BOAT.ART` and choose
   **Add file**. Choose the resource, then a new `.f32` filename. Names
   are uppercase and limited to 12 characters including the extension.
5. **Replace BOOT.EXE** takes a packed FM16 executable. It validates
   the new program and keeps resource allocations in place. Check any
   hard-coded sector numbers used by the replacement program.

Open the new copy to inspect it or make a second change. Boot it in
FM-16 to check the result. Nested or fragmented volumes support browsing,
verification and extraction. Use FuryOS for edits on those volumes.

