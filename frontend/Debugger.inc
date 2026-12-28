// All access is on the AppKit thread, between scheduler calls.
- (void)resetDebug:(BOOL)restart {
    auto fresh = std::make_unique<debug::Session>(*screen->machine);
    if (restart && session)
        fresh->inherit(*session);
    session = std::move(fresh);
    runTarget.reset();
    browsePC.reset();
    [self refreshDebugItems];
    [self refreshDebug:nil];
}
- (void)refreshDebugItems {
    if (!debugItems)
        return;
    [debugItems removeAllItems];
    for (auto &b : session->breaks) {
        [debugItems addItemWithTitle:[NSString stringWithFormat:@"#%u  %@  %s  %s", b.id,
                                                                b.core == 2 ? @"Both"
                                                                : b.core    ? @"C1"
                                                                            : @"C0",
                                                                b.target.c_str(),
                                                                b.test.expression.c_str()]];
        debugItems.lastItem.tag = b.id;
    }
    for (auto &w : session->watches) {
        [debugItems addItemWithTitle:[NSString stringWithFormat:@"#%u  %s  %s  %06X +%u", w.id,
                                                                w.actor.c_str(), w.mode.c_str(),
                                                                w.start, w.end - w.start]];
        debugItems.lastItem.tag = w.id;
    }
    if (!debugItems.numberOfItems)
        [debugItems addItemWithTitle:@"No breakpoints or watches"];
}
- (void)refreshDebug:(id)sender {
    if (!debugWindow || !session)
        return;
    if (sender == debugCore)
        browsePC.reset();
    auto &m = session->m;
    auto &last = session->stop;
    int k = int(debugCore.selectedSegment);
    NSString *status = paused ? @"Paused" : @"Running";
    if (paused && !last.reason.empty())
        status = @(last.reason.c_str());
    debugStatus.stringValue = [NSString
        stringWithFormat:@"%@    Tick %llu   Frame %llu   %@    %@", status,
                         (unsigned long long)m.ticks, (unsigned long long)m.ticks / 400000,
                         session->map.boot.empty() ? @"No source map"
                                                   : @(session->map.boot.c_str()),
                         m.disk.writable ? @"Writable disk" : @"Read-only"];
    if (paused && last.transaction) {
        auto t = *last.transaction;
        debugStatus.stringValue = [debugStatus.stringValue
            stringByAppendingFormat:@"   #%u  %s  %s %06X  %@ → %04X", last.id,
                                    debug::actorName(t.actor), t.store ? "write" : "read",
                                    t.address, t.old < 0 ? @"—" : @(debug::hex(t.old, 4).c_str()),
                                    t.value];
    }
    auto *listing = [NSMutableString string];
    Addr p = m.cpu[k].pc;
    if (paused && browsePC)
        p = *browsePC;
    for (unsigned i = 0; i < 48 && debug::code(p); ++i) {
        try {
            auto ins = session->instruction(p);
            bool hit = false;
            for (auto &b : session->breaks)
                hit |= std::binary_search(b.addresses.begin(), b.addresses.end(), p);
            NSString *marker = p == m.cpu[0].pc   ? (p == m.cpu[1].pc ? @"01" : @"0›")
                               : p == m.cpu[1].pc ? @"1›"
                                                  : @"  ";
            if (!ins.symbol.empty())
                [listing appendFormat:@"     %s:\n", ins.symbol.c_str()];
            [listing appendFormat:@"%@ %@ %06X   %04X %@  %-23s", marker, hit ? @"●" : @" ", p,
                                  ins.word,
                                  ins.size == 4 ? @(debug::hex(ins.extension, 4).c_str()) : @"    ",
                                  ins.text.c_str()];
            if (auto src = ins.source)
                [listing
                    appendFormat:@" %s:%u  %s", src->path.c_str(), src->line, src->text.c_str()];
            [listing appendString:@"\n"];
            p += ins.size;
        } catch (const std::exception &e) {
            if (!i)
                [listing appendFormat:@"%06X  %s", p, e.what()];
            break;
        }
    }
    debugCode.string = listing;
    NSColor *accent = NSColor.controlAccentColor;
    for (NSUInteger start = 0; start < listing.length;) {
        NSRange line = [listing lineRangeForRange:NSMakeRange(start, 0)];
        if ([listing characterAtIndex:start] != ' ')
            [debugCode.textStorage addAttribute:NSBackgroundColorAttributeName
                                          value:[accent colorWithAlphaComponent:0.16]
                                          range:line];
        start = NSMaxRange(line);
    }
    if (paused)
        [debugCode scrollRangeToVisible:NSMakeRange(0, 0)];
    auto *registerText = [NSMutableString string];
    for (int i = 0; i < 2; ++i) {
        auto &c = m.cpu[i];
        const char *stages[] = {"Stopped", "Fetch",      "Extension",  "Execute",
                                "Bus",     "Vector low", "Vector high"};
        [registerText appendFormat:@"%@ CORE %d   PC %06X   SP %06X   %s\n", i == k ? @"▶" : @" ",
                                   i, c.pc, c.pointer(14),
                                   c.blocked && (c.ir >> 10) < std::size(mnemonics)
                                       ? mnemonics[c.ir >> 10]
                                       : stages[c.stage]];
        [registerText appendFormat:@"  Z%d N%d C%d V%d IE%d  mask %04X  IRQ %04X\n",
                                   !!(c.flags & Z), !!(c.flags & N), !!(c.flags & C),
                                   !!(c.flags & V), !!(c.flags & IE), c.mask, m.pending(i)];
        for (int j = 0; j < 16; ++j)
            [registerText appendFormat:@"  R%02d %04X%s", j, c.r[j], j % 4 == 3 ? "\n" : ""];
        [registerText appendFormat:@"  Retired %llu   Fault %u   Pipe %zu/32\n\n",
                                   (unsigned long long)c.retired, c.fault, m.pipe[i].size()];
    }
    debugRegisters.string = registerText;
    for (NSString *flag in @[ @"Z1", @"N1", @"C1", @"V1", @"IE1" ]) {
        NSRange search = NSMakeRange(0, registerText.length);
        while (search.length) {
            NSRange found = [registerText rangeOfString:flag options:0 range:search];
            if (found.location == NSNotFound)
                break;
            [debugRegisters.textStorage addAttribute:NSForegroundColorAttributeName
                                               value:accent
                                               range:found];
            search = NSMakeRange(NSMaxRange(found), registerText.length - NSMaxRange(found));
        }
    }
    auto *detail = [NSMutableString string];
    NSString *page = debugPage.titleOfSelectedItem;
    try {
        if ([page isEqual:@"Memory"] || [page isEqual:@"Stack"]) {
            Addr base = [page isEqual:@"Stack"]
                            ? m.cpu[k].pointer(14)
                            : session->address(debugMemory.stringValue.UTF8String);
            int bank = debug::region(base);
            if (bank < 0)
                throw std::runtime_error("Address outside memory. Use a device view for I/O.");
            if (debugWords.state && base % 2)
                throw std::runtime_error("Unaligned word address");
            auto [start, end] = memoryRegions[bank];
            for (Addr a = base; a < std::min(base + 512, end); a += 16) {
                [detail appendFormat:@"%06X    %s +%06X   ", a, regionNames[bank], a - start];
                for (Addr j = a; j < std::min(a + 16, end); j += debugWords.state ? 2 : 1)
                    [detail appendFormat:debugWords.state ? @" %04X" : @" %02X",
                                         debugWords.state ? read(&m.mem[j]) : m.mem[j]];
                [detail appendString:@"     "];
                for (Addr j = a; j < std::min(a + 16, end); ++j)
                    [detail appendFormat:@"%c", m.mem[j] >= 32 && m.mem[j] < 127 ? m.mem[j] : '.'];
                [detail appendString:@"\n"];
            }
        } else if ([page isEqual:@"Symbols"]) {
            for (auto &[name, loc] : session->map.symbols)
                [detail appendFormat:@"%06X  %-10s %-28s %s:%u\n", loc.address, loc.kind.c_str(),
                                     name.c_str(), loc.path.c_str(), loc.line];
        } else {
            auto json = session->devices(page.lowercaseString.UTF8String);
            NSData *data = [NSData dataWithBytes:json.data() length:json.size()];
            id state = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
            NSArray *rows = [state isKindOfClass:NSArray.class] ? state : @[ state ];
            int index = 0;
            for (NSDictionary *item in rows) {
                if (rows.count > 1)
                    [detail appendFormat:@"%@ %d\n", page, index++];
                for (NSString *key in [item.allKeys sortedArrayUsingSelector:@selector(compare:)]) {
                    id v = item[key];
                    if ([v isKindOfClass:NSArray.class])
                        v = [v componentsJoinedByString:@"  "];
                    [detail appendFormat:@"  %-14s %@\n", key.UTF8String, v];
                }
            }
        }
    } catch (const std::exception &e) {
        [detail appendFormat:@"%s", e.what()];
    }
    debugDetail.string = detail;
}
- (void)debugAction:(NSButton *)button {
    using namespace fm::debug;
    int k = int(debugCore.selectedSegment);
    try {
        browsePC.reset();
        if (button.tag == 1) {
            [self pauseMachine:nil];
            return;
        }
        if (button.tag == 2) {
            [self restart:nil];
            [self pauseMachine:nil];
            return;
        }
        if (button.tag == 3) {
            if (!paused)
                [self pauseMachine:nil];
            NSOpenPanel *panel = [NSOpenPanel openPanel];
            panel.allowedContentTypes = @[ UTTypeJSON ];
            if ([panel runModal] != NSModalResponseOK)
                return;
            session->loadMap(panel.URL.fileSystemRepresentation);
        } else if (button.tag >= 4 && button.tag <= 7) {
            if (!paused)
                [self pauseMachine:nil];
            Action actions[] = {Action::Step, Action::Next, Action::Out, Action::TickOnce};
            session->advance(actions[button.tag - 4], 400000, k);
            screen->machine->audio.clear();
            screen.needsDisplay = YES;
            [self updateInspector];
        } else if (button.tag == 8) {
            auto idToRemove = debugItems.selectedItem.tag;
            std::erase_if(session->breaks, [&](auto &b) { return b.id == idToRemove; });
            std::erase_if(session->watches, [&](auto &w) { return w.id == idToRemove; });
        } else if (button.tag == 9) {
            session->addBreak(debugBoth.state ? 2 : k, debugTarget.stringValue.UTF8String,
                              debugCondition.stringValue.UTF8String);
        } else if (button.tag == 10 || button.tag == 11) {
            auto pcs = session->resolve(debugTarget.stringValue.UTF8String);
            if (pcs.size() != 1)
                throw std::runtime_error("Select one address for navigation");
            if (button.tag == 10) {
                runTarget = std::pair{k, pcs.front()};
                if (paused)
                    [self pauseMachine:nil];
            } else {
                if (!paused)
                    [self pauseMachine:nil];
                browsePC = pcs.front();
            }
        } else if (button.tag == 12) {
            session->addWatch(debugMode.titleOfSelectedItem.UTF8String,
                              session->address(debugMemory.stringValue.UTF8String),
                              number(debugLength.stringValue.UTF8String),
                              debugActor.titleOfSelectedItem.UTF8String);
        }
        [self refreshDebugItems];
        [self refreshDebug:nil];
    } catch (const std::exception &e) {
        [self warning:@(e.what())];
    }
}
- (void)assemblyDebugger:(id)sender {
    if (!debugWindow) {
        debugWindow = [[NSPanel alloc]
            initWithContentRect:NSMakeRect(0, 0, 1100, 680)
                      styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                                NSWindowStyleMaskResizable
                        backing:NSBackingStoreBuffered
                          defer:NO];
        debugWindow.title = @"FM-16   •   Assembly Debugger";
        debugWindow.releasedWhenClosed = NO;
        debugWindow.contentMinSize = NSMakeSize(1060, 580);
        auto button = [&](NSString *title, int tag) {
            auto *b = [NSButton buttonWithTitle:title target:self action:@selector(debugAction:)];
            b.tag = tag;
            return b;
        };
        auto field = [&](NSString *placeholder, int width) {
            auto *f = [NSTextField textFieldWithString:@""];
            f.placeholderString = placeholder;
            f.target = self;
            f.action = @selector(refreshDebug:);
            [f.widthAnchor constraintEqualToConstant:width].active = YES;
            return f;
        };
        auto menu = [&](NSArray *titles) {
            auto *p = [[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
            [p addItemsWithTitles:titles];
            p.target = self;
            p.action = @selector(refreshDebug:);
            return p;
        };
        auto pane = [](NSTextView *__strong &text) {
            auto *view = [NSTextView scrollableTextView];
            text = (NSTextView *)view.documentView;
            text.editable = NO;
            text.font = [NSFont monospacedSystemFontOfSize:12 weight:NSFontWeightRegular];
            text.textContainerInset = NSMakeSize(8, 8);
            text.automaticLinkDetectionEnabled = NO;
            view.hasHorizontalScroller = YES;
            text.horizontallyResizable = YES;
            text.textContainer.widthTracksTextView = NO;
            text.textContainer.containerSize = NSMakeSize(CGFLOAT_MAX, CGFLOAT_MAX);
            return view;
        };
        debugCore = [NSSegmentedControl segmentedControlWithLabels:@[ @"Core 0", @"Core 1" ]
                                                      trackingMode:NSSegmentSwitchTrackingSelectOne
                                                            target:self
                                                            action:@selector(refreshDebug:)];
        debugCore.selectedSegment = 0;
        debugBoth = [NSButton checkboxWithTitle:@"Both" target:nil action:nil];
        debugStatus = [NSTextField labelWithString:@""];
        debugTarget = field(@"Label, 0xPC or file:line", 185);
        debugCondition = field(@"If  R0==12", 106);
        debugItems = menu(@[]);
        [debugItems.widthAnchor constraintEqualToConstant:222].active = YES;
        debugPage = menu(@[
            @"Memory", @"Stack", @"Symbols", @"System", @"Pipes", @"DMA", @"Prism", @"Clover",
            @"Disk", @"Input", @"Link"
        ]);
        debugMemory = field(@"Address", 140);
        debugMemory.stringValue = @"0x100000";
        debugWords = [NSButton checkboxWithTitle:@"Words"
                                          target:self
                                          action:@selector(refreshDebug:)];
        debugMode = menu(@[ @"write", @"read", @"access" ]);
        debugLength = field(@"Bytes", 56);
        debugLength.stringValue = @"2";
        debugActor = menu(@[
            @"all", @"cpu0", @"cpu1", @"dma", @"dma0", @"dma1", @"dma2", @"dma3", @"prism",
            @"clover"
        ]);
        auto *controls = [NSStackView stackViewWithViews:@[
            button(@"Run / Pause", 1), button(@"Reset", 2), debugCore, button(@"Step", 4),
            button(@"Over", 5), button(@"Out", 6), button(@"Tick", 7), button(@"Load Map…", 3)
        ]];
        auto *breaks = [NSStackView stackViewWithViews:@[
            debugTarget, button(@"Show", 11), button(@"Run To", 10), debugCondition, debugBoth,
            button(@"Break", 9), debugItems, button(@"Remove", 8)
        ]];
        auto *code = pane(debugCode), *regs = pane(debugRegisters), *detail = pane(debugDetail);
        auto *top = [NSStackView stackViewWithViews:@[ code, regs ]];
        [regs.widthAnchor constraintEqualToConstant:357].active = YES;
        auto *memory = [NSStackView stackViewWithViews:@[
            debugPage, debugMemory, debugWords, [NSTextField labelWithString:@"     Watch"],
            debugMode, debugActor, debugLength, [NSTextField labelWithString:@"bytes"],
            button(@"Add Watch", 12)
        ]];
        auto *stack = [NSStackView
            stackViewWithViews:@[ controls, breaks, top, memory, detail, debugStatus ]];
        stack.orientation = NSUserInterfaceLayoutOrientationVertical;
        stack.alignment = NSLayoutAttributeLeading;
        stack.spacing = 8;
        NSView *content = debugWindow.contentView;
        stack.translatesAutoresizingMaskIntoConstraints = NO;
        [content addSubview:stack];
        [NSLayoutConstraint activateConstraints:@[
            [stack.leadingAnchor constraintEqualToAnchor:content.leadingAnchor constant:12],
            [stack.trailingAnchor constraintEqualToAnchor:content.trailingAnchor constant:-12],
            [stack.topAnchor constraintEqualToAnchor:content.topAnchor constant:12],
            [stack.bottomAnchor constraintEqualToAnchor:content.bottomAnchor constant:-12]
        ]];
        for (NSView *v in @[ top, detail ])
            [v.widthAnchor constraintEqualToAnchor:stack.widthAnchor].active = YES;
        [detail.heightAnchor constraintEqualToAnchor:stack.heightAnchor multiplier:0.29].active =
            YES;
        for (NSView *v in @[ code, regs ])
            [v.heightAnchor constraintEqualToAnchor:top.heightAnchor].active = YES;
        [debugWindow center];
    }
    [self refreshDebugItems];
    [self refreshDebug:nil];
    [debugWindow makeKeyAndOrderFront:nil];
}
