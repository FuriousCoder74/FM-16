// Runs only in a test invocation inside the application bundle.
- (int)smoke {
    screen = [[DisplayView alloc] initWithFrame:NSMakeRect(0, 0, 640, 400)];
    [self restart:nil];
    [self menus];
    [self assemblyDebugger:nil];
    [debugWindow.contentView layoutSubtreeIfNeeded];
    if (debugCode.enclosingScrollView.frame.size.width < 400 ||
        debugRegisters.enclosingScrollView.frame.size.height < 200 ||
        ![debugCode.string containsString:@"F00000"]) {
        NSLog(@"Assembly workspace layout %@  %@  %lu chars",
            NSStringFromRect(debugCode.enclosingScrollView.frame),
            NSStringFromRect(debugRegisters.enclosingScrollView.frame),
            (unsigned long)debugCode.string.length);
        return 70;
    }
    debugTarget.stringValue=@"0xf00000";
    NSButton *control=[NSButton new];
    control.tag=9;
    [self debugAction:control];
    [self frame:nil];
    if (!paused || session->stop.reason!="breakpoint" || screen->machine->ticks) return 71;
    control.tag=4;
    [self debugAction:control];
    if (screen->machine->cpu[0].retired!=1) return 72;
    control.tag=2;
    [self debugAction:control];
    if (!paused || screen->machine->ticks || session->breaks.size()!=1) return 73;
    control.tag=8;
    [self debugAction:control];
    if (session->active()) return 74;
    auto hash=screen->machine->stateHash();
    for (NSInteger i=0;i<debugPage.numberOfItems;++i) {
        [debugPage selectItemAtIndex:i];
        [self refreshDebug:nil];
    }
    if (hash!=screen->machine->stateHash()) return 75;
    if ([NSProcessInfo.processInfo.arguments containsObject:@"--debug-square"]) {
        [self insert:@"assembly-debug/square.f32" writable:NO];
        [self restart:nil];
        session->loadMap("assembly-debug/square.fmdebug.json");
        debugCore.selectedSegment=1;
        debugTarget.stringValue=@"WORKER";
        control.tag=9;
        [self debugAction:control];
        auto hit=session->advance(debug::Action::Continue,50000000);
        if (hit.reason!="breakpoint" || hit.core!=1) return 76;
        [self pauseMachine:nil];
        if (![debugCode.string containsString:@"square.asm:27"] ||
            ![debugCode.string containsString:@"WORKER:"]) return 77;
        control.tag=4;
        [self debugAction:control];
        if (screen->machine->cpu[1].r[0]!=12) return 78;
        [self unmount:nil];
        if (session->active() || !session->map.boot.empty()) return 79;
        [self restart:nil];
        [self pauseMachine:nil];
    }
    [debugWindow orderOut:nil];
    [self pauseMachine:nil];
    screen->machine->run(43000000);
    if (screen->machine->cpu[0].fault || !screen->machine->cpu[0].blocked)
        return 1;
    NSBitmapImageRep *rep = [screen bitmapImageRepForCachingDisplayInRect:screen.bounds];
    [screen cacheDisplayInRect:screen.bounds toBitmapImageRep:rep];
    NSData *png = [rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    if (![png writeToFile:@"boot.png" atomically:YES])
        return 2;
    auto *diskMenu = [NSApp.mainMenu itemAtIndex:1].submenu;
    auto *hardware = [[NSApp.mainMenu itemAtIndex:2].submenu itemAtIndex:2].submenu;
    [hardware performActionForItemAtIndex:0];
    if (!screen->machine->attached[2])
        return 3;
    NSString *root = NSFileManager.defaultManager.currentDirectoryPath;
    NSString *orbit = [root stringByAppendingPathComponent:@"Orbit.f32"];
    [diskMenu update];
    if (diskMenu.numberOfItems != 5 || !mountedDisk.hidden ||
        [diskMenu itemAtIndex:1].action != @selector(mount:) ||
        [diskMenu itemAtIndex:2].action != @selector(mountEmpty:) ||
        [diskMenu itemAtIndex:3].action != @selector(toggleWriteAccess:) || [diskMenu itemAtIndex:3].enabled ||
        [diskMenu itemAtIndex:4].action != @selector(unmount:) || [diskMenu itemAtIndex:4].enabled)
        return 24;
    // Create without a save panel, write via FuryOS, and verify after remount.
    NSURL *blankURL = [NSURL fileURLWithPath:[NSTemporaryDirectory()
        stringByAppendingPathComponent:[NSUUID.UUID.UUIDString stringByAppendingString:@".f32"]]];
    NSError *diskError = nil;
    if (![self createEmptyDisk:blankURL error:&diskError] || !screen->machine->disk.writable ||
        ![mountedDisk.title isEqualToString:blankURL.lastPathComponent]) return 34;
    for (char ch : std::string("MD TEST\r")) {
        screen->machine->key(ch,true);
        screen->machine->key(ch,false);
    }
    screen->machine->run(15000000);
    if (!screen->machine->disk.dirty || screen->machine->disk.busy) return 35;
    {
        auto &m = *screen->machine;
        auto ticks = m.ticks;
        [diskMenu update];
        auto access = [diskMenu itemAtIndex:3];
        if (!access.enabled || ![access.title isEqualToString:@"Make Disk Read-Only"]) return 88;
        [diskMenu performActionForItemAtIndex:3];
        [diskMenu update];
        if (m.disk.writable || m.disk.dirty || !access.enabled ||
            ![access.title isEqualToString:@"Make Disk Writable"]) return 89;
        [diskMenu performActionForItemAtIndex:3];
        if (!m.disk.writable || m.ticks != ticks) return 90;
    }
    [self unmount:nil];
    if ([self createEmptyDisk:blankURL error:&diskError] || !diskError || path) return 36;
    [self insert:blankURL.path writable:NO];
    bool savedDir = path && !memcmp(screen->machine->disk.image.data()+68*512,"TEST",4);
    [self unmount:nil];
    [NSFileManager.defaultManager removeItemAtURL:blankURL error:nullptr];
    if (!savedDir) return 37;
    [self insert:orbit writable:NO];
    [diskMenu update];
    if (!path || mountedDisk.hidden || mountedDisk.enabled ||
        ![mountedDisk.title isEqualToString:@"Orbit.f32"] || ![diskMenu itemAtIndex:4].enabled)
        return 4;
    // Change priority, override it once, then use the same mounted disk.
    NSMenu *startup = [[NSApp.mainMenu itemWithTitle:@"Hardware"].submenu itemWithTitle:@"Startup Order"].submenu;
    // Exercise real menu persistence without reading the user's preferences.
    auto temporary = std::filesystem::temp_directory_path()/NSUUID.UUID.UUIDString.UTF8String;
    setupPath = temporary/"setup.txt";
    [startup performActionForItemAtIndex:3];
    if (bootOrder.text() != "internal,link2") return 80;
    [[startup itemWithTitle:@"Try First"].submenu performActionForItemAtIndex:2];
    if (bootOrder.text() != "link2,internal") return 81;
    auto savedSetup = Setup::load(setupPath,{});
    if (savedSetup.boot.text() != bootOrder.text() || !savedSetup.slots[2].card) return 83;
    Setup::reset(setupPath);
    std::filesystem::remove(setupPath);
    std::filesystem::remove(temporary);
    setupPath.clear();
    [self restartReady:nil];
    screen->machine->run(45000000);
    if (screen->machine->fetchedProgram || !screen->machine->cpu[0].blocked ||
        bootOrder.text() != "link2,internal") return 82;
    [self restart:nil];
    [self internalBoot:nil];
    auto &m = *screen->machine;
    m.run(46000000);
    if (m.cpu[0].pc >= 0x40000 || m.cpu[0].fault || !m.attached[2])
        return 5;
    NSEvent *e = [NSEvent keyEventWithType:NSEventTypeKeyDown
                                  location:NSZeroPoint
                             modifierFlags:0
                                 timestamp:0
                              windowNumber:0
                                   context:nil
                                characters:@"6"
               charactersIgnoringModifiers:@"6"
                                 isARepeat:NO
                                   keyCode:88];
    [screen keyDown:e];
    m.run(400000);
    if (!m.down['6'] || m.reg(JOY) != 8 || m.cpu[0].r[8] != 312)
        return 6;
    [self toggleKeypad:nil];
    m.run(1);
    if (m.reg(JOY) || m.reg(JOY2)!=8) return 21;
    [self toggleKeypad:nil];
    [screen keyUp:e];
    [hardware performActionForItemAtIndex:1];
    [diskMenu performActionForItemAtIndex:[diskMenu indexOfItemWithTarget:self andAction:@selector(unmount:)]];
    m.run(1);
    if (m.reg(JOY) || m.down['6'] || m.attached[2] || path || !mountedDisk.hidden)
        return 7;
    NSString *copy = [NSTemporaryDirectory()
        stringByAppendingPathComponent:[NSUUID.UUID.UUIDString stringByAppendingString:@".f32"]];
    NSFileManager *files = NSFileManager.defaultManager;
    if (![files copyItemAtPath:orbit toPath:copy error:nullptr])
        return 8;
    [self insert:copy writable:YES];
    if (![mountedDisk.title isEqualToString:copy.lastPathComponent]) return 25;
    [self restart:nil];
    screen->machine->run(46000000);
    // Test a scaled, flipped AppKit content view, including queued points
    // and re-entry. A host click at (366,300) must hit the first star.
    NSWindow *testWindow = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 960, 600)
                                                       styleMask:NSWindowStyleMaskBorderless
                                                         backing:NSBackingStoreBuffered
                                                           defer:NO];
    testWindow.contentView = screen;
    [screen refreshCursor];
    if (!screen->automaticCursor)
        return 11;
    auto mouseEvent = ^NSEvent *(NSEventType type, CGFloat x, CGFloat y) {
        return [NSEvent mouseEventWithType:type location:NSMakePoint(x, y)
                            modifierFlags:0 timestamp:0 windowNumber:testWindow.windowNumber
                                  context:nil eventNumber:0 clickCount:1 pressure:1];
    };
    [screen mouseMoved:mouseEvent(NSEventTypeMouseMoved, 900, 40)];
    [screen mouseMoved:mouseEvent(NSEventTypeMouseMoved, 480, 450)];
    auto &game = *screen->machine;
    game.run(1);
    if (game.reg(CX) != 320 || game.reg(CY) != 100 ||
        game.reg(DX) != 320 || game.reg(DY) != 100)
        return 12;
    [screen mouseDown:mouseEvent(NSEventTypeLeftMouseDown, 366, 300)];
    game.run(1);
    if (game.reg(MX) != 244 || game.reg(MY) != 200 || game.reg(BUTTONS) != 1)
        return 13;
    screen->machine->run(3500000);
    if (!screen->machine->disk.dirty)
        return 9;
    [screen mouseUp:mouseEvent(NSEventTypeLeftMouseUp, 366, 300)];
    [screen setFrameSize:NSMakeSize(1280,800)];
    [screen pointAt:NSMakePoint(1279.9,799.9)];
    game.run(1);
    if (game.reg(BUTTONS) || game.reg(MX) != 639 || game.reg(MY) != 399)
        return 14;
    [self unmount:nil];
    [self insert:copy writable:NO];
    bool ok = screen->machine->disk.image.at(208 * 512 + 4) == 1;
    [self unmount:nil];
    [files removeItemAtPath:copy error:nullptr];
    if (!ok)
        return 10;
    [self insert:[root stringByAppendingPathComponent:@"CloverTracker.f32"] writable:NO];
    [self restart:nil];
    auto &tracker = *screen->machine;
    tracker.run(64000000);
    if (tracker.cpu[0].fault || tracker.disk.writable || tracker.reg(LBA) != 204)
        return 15;
    // At 2x scale, click C4 on the native piano in audition mode.
    [screen mouseDown:mouseEvent(NSEventTypeLeftMouseDown, 356, 104)];
    tracker.run(900000);
    if (tracker.reg(V0_FREQ_A) != 4186 || !tracker.voices[0].stage || tracker.mem[0x100208] != 69)
        return 16;
    [screen mouseUp:mouseEvent(NSEventTypeLeftMouseUp, 356, 104)];
    tracker.run(2000000);
    if (tracker.voices[0].stage) return 17;
    // A synthetic Core Media buffer exercises the real capture delegate
    // without discovering a device or requesting microphone access.
    AudioStreamBasicDescription asbd{};
    asbd.mSampleRate=22050;
    asbd.mFormatID=kAudioFormatLinearPCM;
    asbd.mFormatFlags=kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
    asbd.mChannelsPerFrame=asbd.mFramesPerPacket=1;
    asbd.mBytesPerPacket=asbd.mBytesPerFrame=2;
    asbd.mBitsPerChannel=16;
    std::int16_t samples[]={-32768,-1,0,32767};
    CMBlockBufferRef data=nullptr;
    CMAudioFormatDescriptionRef description=nullptr;
    CMSampleBufferRef sample=nullptr;
    if (CMAudioFormatDescriptionCreate(nullptr,&asbd,0,nullptr,0,nullptr,nullptr,&description) ||
        CMBlockBufferCreateWithMemoryBlock(nullptr,samples,sizeof(samples),kCFAllocatorNull,
                                            nullptr,0,sizeof(samples),0,&data) ||
        CMAudioSampleBufferCreateReadyWithPacketDescriptions(nullptr,data,description,4,
                                                            kCMTimeZero,nullptr,&sample))
        return 18;
    SamplerInput *source=[SamplerInput new];
    [source receive:sample];
    CFRelease(sample);
    CFRelease(data);
    CFRelease(description);
    std::vector<Byte> pcm;
    if (![source drain:pcm monitoring:NO] || pcm!=std::vector<Byte>{128,255,0,127}) return 19;
    [self insert:[root stringByAppendingPathComponent:@"CloverSampler.f32"] writable:NO];
    [self restart:nil];
    auto &adc=*screen->machine;
    adc.installSampler(2);
    adc.run(75000000);
    adc.key('R',true);
    adc.run(800000);
    adc.feedSampler(2,pcm);
    adc.run(10000);
    if (adc.cpu[0].fault || adc.dma[3].left!=44096 ||
        !std::equal(pcm.begin(),pcm.end(),adc.mem.begin()+0x110000)) return 20;
    // Finish a take and audition it after an output interruption. Exercise
    // the real Mac buffer path offline, without opening a speaker or mic.
    adc.key('R',false);
    std::vector<Byte> tone(12000);
    for (size_t j=0;j<tone.size();++j) tone[j]=j%50<25 ? 64 : 192;
    adc.feedSampler(2,tone);
    adc.run(14000000);
    adc.key(32,true);
    adc.run(400000);
    adc.key(32,false);
    adc.run(9000000);
    if (adc.samplers[2].mode!=Machine::Sampler::Monitor) return 38;
    engine=[AVAudioEngine new];
    player=[AVAudioPlayerNode new];
    format=[[AVAudioFormat alloc] initStandardFormatWithSampleRate:22050 channels:2];
    [engine attachNode:player];
    [engine connect:player to:engine.mainMixerNode format:format];
    NSError *renderError=nil;
    if (![engine enableManualRenderingMode:AVAudioEngineManualRenderingModeOffline
                 format:format maximumFrameCount:2048 error:&renderError] ||
        ![engine startAndReturnError:&renderError]) return 39;
    [engine stop];
    adc.audio.clear();
    adc.key('P',true);
    adc.run(2400000);
    adc.key('P',false);
    [self sendAudio];
    AVAudioPCMBuffer *result=[[AVAudioPCMBuffer alloc] initWithPCMFormat:format frameCapacity:2048];
    if (!engine.running || !player.isPlaying ||
        [engine renderOffline:2048 toBuffer:result error:&renderError]!=AVAudioEngineManualRenderingStatusSuccess)
        return 40;
    for(int channel=0;channel<2;channel++){
        auto *values=result.floatChannelData[channel];
        if (!std::any_of(values,values+result.frameLength,[](float v){return std::abs(v)>0.05f;}))
            return 41;
    }
    [player stop];
    [engine stop];
    // Swap the read-only boot image for a data disk without restarting.
    if (![self createEmptyDisk:blankURL error:&diskError]) return 42;
    for (char ch : std::string("STONE1\r")) {
        adc.key(ch,true);
        adc.run(400000);
        adc.key(ch,false);
        adc.run(400000);
    }
    adc.run(15000000);
    [self unmount:nil];
    NSData *savedTake=[NSData dataWithContentsOfURL:blankURL];
    [NSFileManager.defaultManager removeItemAtURL:blankURL error:nullptr];
    if (path || savedTake.length!=diskBytes) return 43;
    auto bytes=static_cast<const Byte *>(savedTake.bytes);
    if (memcmp(bytes+68*512,"TONE1.PCM",9) || fm::read(bytes+68*512+16)!=12004 ||
        memcmp(bytes+200*512,pcm.data(),4) || memcmp(bytes+200*512+4,tone.data(),tone.size())) return 44;
    [self inspect:nil];
    if (![registers.stringValue containsString:@"CORE 1"]) return 22;
    [inspector orderOut:nil];
    [self pauseMachine:nil];
    if (!paused) return 23;
    // Exercise host adapters without a physical printer, camera or prompt.
    Machine::Card printer;
    printer.printed={'A',12,'B'};
    PDFDocument *doc=linkDocument(printer);
    if(doc.pageCount!=2 || !doc.dataRepresentation.length)return 26;
    printer.raster=true;
    printer.printed.assign(64000,0xaa);
    if(!linkDocument(printer).dataRepresentation.length)return 27;
    if(scanImage([NSURL fileURLWithPath:[root stringByAppendingPathComponent:@"boot.png"]]).size()!=1024000)
        return 28;
    CVPixelBufferRef pixel=nullptr;
    if(CVPixelBufferCreate(nullptr,160,100,kCVPixelFormatType_32BGRA,nullptr,&pixel))return 29;
    CVPixelBufferLockBaseAddress(pixel,0);
    memset(CVPixelBufferGetBaseAddress(pixel),0,CVPixelBufferGetDataSize(pixel));
    static_cast<Byte *>(CVPixelBufferGetBaseAddress(pixel))[2]=255;
    CVPixelBufferUnlockBaseAddress(pixel,0);
    CMVideoFormatDescriptionRef videoDescription=nullptr;
    CMSampleTimingInfo timing={CMTimeMake(1,10),kCMTimeZero,kCMTimeInvalid};
    CMSampleBufferRef videoSample=nullptr;
    if(CMVideoFormatDescriptionCreateForImageBuffer(nullptr,pixel,&videoDescription) ||
       CMSampleBufferCreateReadyWithImageBuffer(nullptr,pixel,videoDescription,&timing,&videoSample))return 30;
    LinkCamera *camera=[LinkCamera new];
    [camera receiveVideo:videoSample];
    std::vector<Byte> pixels;
    CFRelease(videoSample);
    CFRelease(videoDescription);
    CVPixelBufferRelease(pixel);
    if(![camera drain:pixels] || pixels.size()!=32000 || read(pixels.data())!=0xf800)return 31;
    adc.attach(2,false);
    [hardware update];
    auto floppyItem=[hardware itemWithTitle:@"Install FuryDrive F32"];
    auto hdItem=[hardware itemWithTitle:@"Install FuryDrive HD-256"];
    auto ejectItem=[hardware itemWithTitle:@"Eject FuryDrive Image"];
    if (!floppyItem || !hdItem || !ejectItem) return 60;
    [self addCard:floppyItem];
    if (!screen->machine->mountDrive(2,orbit.fileSystemRepresentation,false)) return 61;
    [self restart:nil];
    if (screen->machine->drives[2].type!=1 || screen->machine->drives[2].writable) return 62;
    [self ejectDrive:ejectItem];
    if (screen->machine->drives[2].type) return 63;
    [self remove:[hardware itemAtIndex:1]];
    // Mount via the same path as Insert and New, using private settings
    // and a sparse HD. Restart retains the live mount and cold launch
    // restores the binding without granting future writes.
    setupPath = temporary/"setup.txt";
    [self addCard:hdItem];
    auto hdPath = temporary/"smoke.f256";
    NSURL *hdURL = [NSURL fileURLWithPath:[NSString stringWithUTF8String:hdPath.c_str()]];
    std::array<Byte,518> prefix{};
    std::copy_n(emptyDiskPrefix,sizeof(emptyDiskPrefix),prefix.begin());
    std::copy_n(hdHeader,sizeof(hdHeader),prefix.begin());
    prefix[40]='A';
    prefix[52]=1;
    if (![[NSData dataWithBytes:prefix.data() length:prefix.size()] writeToURL:hdURL
        options:NSDataWritingWithoutOverwriting error:nullptr]) return 84;
    std::filesystem::resize_file(hdPath,268435456);
    if (![self mountImage:hdURL port:2 writable:YES]) return 85;
    [self restart:nil];
    if (screen->machine->cards[2].id!=Machine::FuryDrive ||
        screen->machine->drives[2].type!=2 || !screen->machine->drives[2].writable) return 64;
    {
        [hardware update];
        auto index = [hardware indexOfItemWithTarget:self andAction:@selector(toggleWriteAccess:)];
        if (index < 0 || ![hardware itemAtIndex:index].enabled) return 91;
        auto gen = screen->machine->drives[2].generation;
        [hardware performActionForItemAtIndex:index];
        if (screen->machine->drives[2].writable || screen->machine->drives[2].generation != gen)
            return 92;
        [self restart:nil];
        [hardware update];
        if (screen->machine->drives[2].writable || ![[hardware itemAtIndex:index].title
                hasPrefix:@"Make Image Writable"]) return 93;
        [hardware performActionForItemAtIndex:index];
        if (!screen->machine->drives[2].writable) return 94;
    }
    {
        Machine cold;
        auto loaded = Setup::load(setupPath,{});
        if (!loaded.restoreDesktop(cold).empty() || cold.drives[2].type!=2 ||
            cold.drives[2].writable || cold.drives[2].path!=hdPath) return 86;
    }
    [self ejectDrive:ejectItem];
    if (screen->machine->drives[2].type || Setup::load(setupPath,{}).slots[2].image) return 87;
    Setup::reset(setupPath);
    std::filesystem::remove(hdPath);
    std::filesystem::remove(setupPath);
    std::filesystem::remove(temporary);
    setupPath.clear();
    [self remove:[hardware itemAtIndex:1]];
    auto cameraItem=[hardware itemWithTitle:@"Install Camera"];
    if(!cameraItem)return 32;
    [self addCard:cameraItem];
    [self restart:nil];
    if(screen->machine->cards[2].id!=Machine::Camera)return 33;
    NSMenu *keyboard = [NSApp.mainMenu itemWithTitle:@"Keyboard"].submenu;
    if (keyboard.numberOfItems != 12) return 45;
    auto &keysMachine = *screen->machine;
    for (int i = 0; i < 12; ++i) {
        if (![[keyboard itemAtIndex:i].title isEqualToString:[NSString stringWithFormat:@"F%d", i+1]])
            return 46;
        [keyboard performActionForItemAtIndex:i];
        keysMachine.deliver();
        Word key = 314 + i;
        if (keysMachine.keys.size() != 2 || keysMachine.keys.front() != key ||
            keysMachine.keys.back() != (key | 0x8000) || keysMachine.down[key]) return 47;
        keysMachine.keys.clear();
    }
    // Exercise the menu through FuryEdit's own keyboard loop.
    [self insert:[root stringByAppendingPathComponent:@"FuryEdit.f32"] writable:NO];
    [self restart:nil];
    auto &editor = *screen->machine;
    editor.installCard(3, Machine::Printer);
    editor.run(72000000);
    if (![self createEmptyDisk:blankURL error:&diskError]) return 48;
    auto type = [&](std::string text) {
        for (char ch : text) {
            editor.key(ch,true);
            editor.key(ch,false);
        }
        editor.run(2000000);
    };
    type("HELLO");
    [keyboard performActionForItemAtIndex:1]; // F2 saves.
    editor.run(1000000);
    type("TEST\r");
    editor.run(15000000);
    bool saved = editor.disk.dirty;
    type("X");
    [keyboard performActionForItemAtIndex:2]; // F3 restores the saved document.
    editor.run(1000000);
    type("TEST\r");
    editor.run(15000000);
    [keyboard performActionForItemAtIndex:0]; // F1 prints.
    editor.run(2000000);
    [self unmount:nil];
    [NSFileManager.defaultManager removeItemAtURL:blankURL error:nullptr];
    auto &job = editor.cards[3].printed;
    if (!saved || editor.cpu[0].fault || std::string(job.begin(),job.end()) != "HELLO") return 49;
    return 0;
}
