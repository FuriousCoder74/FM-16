// Read emulated state without touching side-effecting MMIO ports.
- (void)updateInspector {
    auto &m=*screen->machine;
    NSMutableString *s=[NSMutableString stringWithFormat:@"%@    TICK %llu    FRAME %llu\n",
        paused ? @"PAUSED" : @"RUNNING", (unsigned long long)m.ticks,(unsigned long long)m.ticks/400000];
    for (int i=0;i<2;++i) {
        auto &c=m.cpu[i];
        const char *stage[]={"HALT","FETCH","EXTENSION","EXECUTE","BUS","VECTOR LO","VECTOR HI"};
        unsigned opcode=m.executable(c.pc) ? read(&m.mem[c.pc])>>10 : 63;
        [s appendFormat:@"\nCORE %d   PC %06X   %-8s  %s   FAULT %u\n",i,c.pc,
            opcode<std::size(mnemonics) ? mnemonics[opcode] : "?", c.blocked ? "WAITING" : stage[c.stage], c.fault];
        for (int j=0;j<16;++j)
            [s appendFormat:@"R%02d %04X  %s",j,c.r[j],j%4==3 ? "\n" : ""];
        [s appendFormat:@"FLAGS %02X  MASK %04X  PENDING %04X  OUT %zu/32\n",
            c.flags,c.mask,m.pending(i),m.pipe[i].size()];
    }
    for (int i=0;i<4;++i) {
        auto &d=m.dma[i];
        [s appendFormat:@"\nDMA %d   %06X > %06X   LEFT %u  ERR %u",i,d.src,d.dst,d.left,d.error];
    }
    [s appendFormat:@"\n\nPRISM  MODE %u   LINE %u   GPU %u   ERR %u\nCLOVER  %llu SAMPLES   DISK LBA %u",
        m.video.mode,m.reg(LINE),m.reg(GPU),m.reg(VIDEO_ERR),(unsigned long long)m.samples,m.reg(LBA)];
    registers.stringValue=s;
}
- (void)inspect:(id)sender {
    if (!inspector) {
        inspector=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,510,445)
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskUtilityWindow
            backing:NSBackingStoreBuffered defer:NO];
        inspector.title=@"FM-16 Machine Inspector";
        inspector.releasedWhenClosed=NO;
        registers=[NSTextField labelWithString:@""];
        registers.font=[NSFont monospacedSystemFontOfSize:13 weight:NSFontWeightRegular];
        registers.frame=NSInsetRect(inspector.contentView.bounds,16,16);
        registers.maximumNumberOfLines=0;
        [inspector.contentView addSubview:registers];
        [inspector center];
    }
    [self updateInspector];
    [inspector orderFront:nil];
}
- (void)pauseMachine:(id)sender {
    paused=!paused;
    browsePC.reset();
    if (paused) {
        runTarget.reset();
        if (session->stop.reason=="limit") session->stop={};
        [self stopSampler]; [player stop];
    }
    [self refreshDebug:nil];
    [self updateInspector];
}
- (void)stepCore:(NSMenuItem *)item {
    if (!paused) [self pauseMachine:nil];
    auto &m=*screen->machine;
    browsePC.reset();
    session->advance(debug::Action::Step,400000,int(item.tag));
    [self refreshDebug:nil];
    m.audio.clear();
    screen.needsDisplay=YES;
    [self inspect:nil];
}
