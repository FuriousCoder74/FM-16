- (void)cardMenus:(NSMenu *)menu port:(int)i {
    NSArray *names = @[ @"Serial Modem", @"Printer", @"Scanner", @"Camera", @"Ethernet", @"FuryDrive F32", @"FuryDrive HD-256" ];
    for (int n = 0; n < names.count; n++)
        [self item:menu
             title:[@"Install " stringByAppendingString:names[n]]
            action:@selector(addCard:)
               key:@""]
            .tag = (n + 3) * 4 + i;
    [menu addItem:NSMenuItem.separatorItem];
    [self item:menu title:@"Insert FuryDrive Image…" action:@selector(insertDrive:) key:@""].tag = i;
    [self item:menu title:@"New FuryDrive Image…" action:@selector(blankDrive:) key:@""].tag = i;
    [self item:menu title:@"Make Image Writable" action:@selector(toggleWriteAccess:) key:@""].tag = i+1;
    [self item:menu title:@"Eject FuryDrive Image" action:@selector(ejectDrive:) key:@""].tag = i;
    [self item:menu title:@"Remember HD at Startup…" action:@selector(rememberDrive:) key:@""].tag = i;
    [self item:menu title:@"Forget Startup HD" action:@selector(forgetDrive:) key:@""].tag = i;
    [self item:menu title:@"Device Status" action:@selector(cardStatus:) key:@""].tag = i;
    [self item:menu title:@"Disconnect" action:@selector(toggleLine:) key:@""].tag = i;
    [self item:menu title:@"Choose Scanner Image…" action:@selector(scanSource:) key:@""].tag = i;
    [self item:menu title:@"Choose Webcam…" action:@selector(webcam:) key:@""].tag = i;
    [self item:menu title:@"Use Test Pattern" action:@selector(pattern:) key:@""].tag = i;
    [self item:menu title:@"Preview Last Print Job…" action:@selector(printJob:) key:@""].tag = i;
}
- (void)addCard:(NSMenuItem *)item {
    int k = item.tag % 4;
    if (screen->machine->attached[k]) return;
    int id=item.tag/4;
    screen->machine->installCard(k, std::min(id, int(Machine::FuryDrive)));
    if (id>Machine::FuryDrive) screen->machine->drives[k].model=2;
    [self savePreferences];
}
- (void)rememberDrive:(NSMenuItem *)item {
    int k = int(item.tag);
    auto &m = *screen->machine;
    auto &d = m.drives[k];
    NSAlert *a = [NSAlert new];
    a.messageText = [NSString stringWithFormat:@"Remember this HD in FuryLink %d?",k+1];
    a.informativeText = [NSString stringWithFormat:@"%s\nThis replaces the previous startup image for this slot. Enable the slot in Startup Order to boot it.",d.path.string().c_str()];
    [a addButtonWithTitle:@"Remember Read Only"];
    [a addButtonWithTitle:@"Cancel"];
    if (d.writable) [a addButtonWithTitle:@"Remember with Write Access"];
    auto result=[a runModal];
    if (result!=NSAlertFirstButtonReturn && result!=NSAlertThirdButtonReturn) return;
    auto &saved=setup.slots[k].image;
    auto previous=saved;
    try {
        setup.remember(m,k,result==NSAlertThirdButtonReturn);
        if (![self savePreferences]) saved=previous;
    } catch (const std::exception &e) {
        [self warning:[NSString stringWithUTF8String:e.what()]];
    }
}
- (void)forgetDrive:(NSMenuItem *)item {
    auto &saved=setup.slots[item.tag].image;
    auto previous=saved;
    saved.reset();
    if (![self savePreferences]) saved=previous;
}
- (void)saveAttachment:(int)k {
    if (defaultsOnly || setupPath.empty()) return;
    try {
        setup.saveAttachment(setupPath,*screen->machine,k);
    } catch (const std::exception &e) {
        [self warning:[NSString stringWithFormat:@"HD startup settings unchanged. %s",e.what()]];
    }
}
- (void)ejectDrive:(NSMenuItem *)item {
    int k = int(item.tag);
    if (!screen->machine->ejectDrive(k)) {
        [self warning:@"FuryDrive is busy or could not flush the image. Retry before removing it."];
        return;
    }
    [self saveAttachment:k];
}
- (BOOL)mountImage:(NSURL *)url port:(int)k writable:(BOOL)writable {
    std::error_code ec;
    if ((path && std::filesystem::equivalent(url.fileSystemRepresentation,path.fileSystemRepresentation,ec)) ||
        !screen->machine->mountDrive(k,url.fileSystemRepresentation,writable)) return NO;
    [self saveAttachment:k];
    return YES;
}
- (void)insertDrive:(NSMenuItem *)item {
    int k=item.tag;
    auto &m=*screen->machine;
    NSOpenPanel *panel=[NSOpenPanel openPanel];
    panel.allowedContentTypes=@[[UTType typeWithFilenameExtension:m.drives[k].model==2 ? @"f256" : @"f32"]];
    NSButton *writes=[NSButton checkboxWithTitle:@"Allow guest writes directly to this image" target:nil action:nil];
    writes.state=NSControlStateValueOff;
    panel.accessoryView=writes;
    if (m.drives[k].model==2 && !defaultsOnly)
        panel.message=@"This HD becomes the slot’s startup image. Future launches are read-only unless you approve write access separately.";
    if ([panel runModal]!=NSModalResponseOK) return;
    if (![self mountImage:panel.URL port:k writable:writes.state==NSControlStateValueOn])
        [self warning:@"Check the image size and permissions, and choose a disk that is not already mounted."];
}
- (void)blankDrive:(NSMenuItem *)item {
    int k=item.tag;
    auto &m=*screen->machine;
    bool hd=m.drives[k].model==2;
    NSSavePanel *panel=[NSSavePanel savePanel];
    panel.nameFieldStringValue=hd ? @"Archive.f256" : @"Backup.f32";
    NSTextField *label=[NSTextField textFieldWithString:@"ARCHIVE"];
    label.frame=NSMakeRect(0,0,180,24);
    if (hd) panel.accessoryView=label;
    panel.message=hd ? @"Enter a volume label below. Creates a writable 256 MiB FuryFS2 image." :
                       @"Creates a writable 32 MiB FuryFS1 image.";
    if (hd && !defaultsOnly)
        panel.message=@"Creates a writable 256 MiB FuryFS2 image. It reopens read-only on startup unless you approve future writes.";
    if ([panel runModal]!=NSModalResponseOK) return;
    std::array<Byte,518> prefix{};
    std::copy_n(emptyDiskPrefix,sizeof(emptyDiskPrefix),prefix.begin());
    if (hd) {
        NSString *name=label.stringValue.uppercaseString;
        if ([name rangeOfString:@"^[A-Z][A-Z0-9_-]{0,11}$" options:NSRegularExpressionSearch].length!=name.length ||
            !name.length || [@[@"DISK",@"LINK1",@"LINK2",@"LINK3",@"LINK4",@"BOOT",@"SAVE",@"HOME",@"SYS"] containsObject:name]) {
            [self warning:@"Choose a non-reserved label of 1–12 characters beginning with a letter."];
            return;
        }
        std::copy_n(hdHeader,sizeof(hdHeader),prefix.begin());
        std::copy_n(name.UTF8String,name.length,prefix.begin()+40);
        prefix[52]=1;
    }
    NSError *error=nil;
    NSData *data=[NSData dataWithBytes:prefix.data() length:prefix.size()];
    if (![data writeToURL:panel.URL options:NSDataWritingWithoutOverwriting error:&error]) {
        [self warning:error.localizedDescription];
        return;
    }
    NSFileHandle *f=[NSFileHandle fileHandleForWritingToURL:panel.URL error:&error];
    if (!f || ![f truncateAtOffset:hd ? 268435456 : 33554432 error:&error] ||
        ![f synchronizeAndReturnError:&error] || ![f closeAndReturnError:&error] ||
        ![self mountImage:panel.URL port:k writable:YES])
        [self warning:error.localizedDescription ?: @"Could not mount the new FuryDrive image."];
}
- (void)cardStatus:(NSMenuItem *)item {
    auto &m = *screen->machine;
    int k = item.tag;
    auto &c = m.cards[k];
    NSArray *names = @[
        @"Empty", @"Loopback", @"Mono Sampler", @"Serial Modem", @"Printer", @"Scanner", @"Camera",
        @"Ethernet", @"FuryDrive"
    ];
    NSAlert *alert = [NSAlert new];
    alert.messageText = [NSString stringWithFormat:@"FuryLink %d • %@", k + 1, names[c.id]];
    NSString *source = @"";
    if (c.id == Machine::FuryDrive) {
        auto &d=m.drives[k];
        source=[NSString stringWithFormat:@"%@ • %@ • %@", d.model==2 ? @"HD-256" : @"F32",
            d.type ? [NSString stringWithUTF8String:d.path.filename().string().c_str()] : @"Empty",
            !d.type ? @"" : !d.writable ? @"Read only" : d.dirty ? @"Pending flush" : @"Writable"];
    }
    if (c.id == Machine::Camera)
        source = cameraDevice[k].localizedName ?: @"Moving bars";
    if (c.id == Machine::Scanner)
        source = c.live ? @"Image loaded" : @"Test chart";
    if (c.id == Machine::Modem)
        source = [NSString
            stringWithFormat:@"%u baud • %@\nATDT1 BBS • ATDT2 Echo • ATDT3 Busy • ATDT4 No answer",
                             c.baud, c.carrier ? @"Carrier" : @"On hook"];
    if (c.id == Machine::Ethernet)
        source = [NSString stringWithFormat:@"Virtual LAN • 02:46:4D:16:00:%02X", k + 1];
    if (c.id == Machine::Printer)
        source = [NSString stringWithFormat:@"%@ • Last job %zu bytes",
                                            c.offline ? @"Out of paper" : @"Paper loaded",
                                            c.printed.size()];
    alert.informativeText =
        [NSString stringWithFormat:@"%@\n%@ • RX %zu • TX %zu • Dropped %u • Error %u", source,
                                   c.offline  ? @"Paused"
                                   : c.active ? @"Active"
                                              : @"Ready",
                                   m.links[k].size(), c.tx.size(), c.drops, c.error];
    [alert runModal];
}
- (void)toggleLine:(NSMenuItem *)item {
    auto &m = *screen->machine;
    m.lineState(item.tag, !m.cards[item.tag].offline);
    [self syncCameras];
}
- (void)scanSource:(NSMenuItem *)item {
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    panel.allowedContentTypes = @[ UTTypeImage ];
    if ([panel runModal] != NSModalResponseOK)
        return;
    auto pixels = scanImage(panel.URL);
    if (pixels.empty()) {
        [self warning:@"Could not decode the scanner image."];
        return;
    }
    screen->machine->feedPixels(item.tag, std::move(pixels));
}
- (void)stopCamera:(int)k {
    [cameraCapture[k] stop];
    cameraCapture[k] = nil;
    [self title];
}
- (void)pattern:(NSMenuItem *)item {
    int k = item.tag;
    ++cameraEpoch[k];
    [self stopCamera:k];
    cameraDevice[k] = nil;
    screen->machine->feedPixels(k, {});
    screen->machine->lineState(k, false);
}
- (void)webcam:(NSMenuItem *)item {
    int k = item.tag;
    NSArray *types;
    if (@available(macOS 14.0, *))
        types = @[
            AVCaptureDeviceTypeBuiltInWideAngleCamera, AVCaptureDeviceTypeExternal,
            AVCaptureDeviceTypeContinuityCamera
        ];
    else
        types = @[ AVCaptureDeviceTypeBuiltInWideAngleCamera, AVCaptureDeviceTypeExternalUnknown ];
    NSArray<AVCaptureDevice *> *devices =
        [AVCaptureDeviceDiscoverySession
            discoverySessionWithDeviceTypes:types
                                  mediaType:AVMediaTypeVideo
                                   position:AVCaptureDevicePositionUnspecified]
            .devices;
    if (!devices.count) {
        [self warning:@"No webcams found."];
        return;
    }
    NSAlert *dialog = [NSAlert new];
    dialog.messageText = @"Enable a webcam for this FuryLink camera?";
    dialog.informativeText = @"Guests can use this camera until restart, removal or switching to "
                             @"the test pattern. Audio requires a separate Mono Sampler.";
    NSPopUpButton *picker =
        [[NSPopUpButton alloc] initWithFrame:NSMakeRect(0, 0, 340, 28) pullsDown:NO];
    for (AVCaptureDevice *d in devices)
        [picker.menu addItemWithTitle:d.localizedName action:nil keyEquivalent:@""];
    [picker selectItemAtIndex:0];
    dialog.accessoryView = picker;
    [dialog addButtonWithTitle:@"Enable Camera"];
    [dialog addButtonWithTitle:@"Cancel"];
    if ([dialog runModal] != NSAlertFirstButtonReturn)
        return;
    AVCaptureDevice *device = devices[picker.indexOfSelectedItem];
    auto epoch = ++cameraEpoch[k];
    [AVCaptureDevice requestAccessForMediaType:AVMediaTypeVideo
                             completionHandler:^(BOOL allowed) {
                               dispatch_async(dispatch_get_main_queue(), ^{
                                 auto &m = *self->screen->machine;
                                 if (self->logURL || self->cameraEpoch[k] != epoch ||
                                     m.cards[k].id != Machine::Camera)
                                     return;
                                 if (!allowed) {
                                     m.lineState(k, true);
                                     [self warning:@"Camera access denied. Enable FM-16 in Privacy "
                                                   @"& Security or select Use Test Pattern."];
                                     return;
                                 }
                                 [self stopCamera:k];
                                 self->cameraDevice[k] = device;
                                 m.lineState(k, false);
                                 [self syncCameras];
                               });
                             }];
}
- (void)syncCameras {
    auto &m = *screen->machine;
    for (int i = 0; i < 4; i++) {
        if (!cameraDevice[i])
            continue;
        auto &c = m.cards[i];
        if (!c.active || c.offline) {
            if (cameraCapture[i])
                [self stopCamera:i];
            continue;
        }
        if (!cameraCapture[i]) {
            m.awaitCamera(i);
            cameraCapture[i] = [LinkCamera new];
            [cameraCapture[i] start:cameraDevice[i]];
            [self title];
        }
        std::vector<Byte> pixels;
        if (!cameraDevice[i].connected || ![cameraCapture[i] drain:pixels]) {
            m.lineState(i, true);
            [self stopCamera:i];
            [self warning:@"Webcam disconnected or unavailable. Choose another camera or the test "
                          @"pattern."];
        } else if (!pixels.empty())
            m.feedPixels(i, std::move(pixels));
    }
}
- (void)printJob:(NSMenuItem *)item {
    PDFDocument *doc = linkDocument(screen->machine->cards[item.tag]);
    if (!doc) {
        [self warning:@"The print preview is limited to 32 pages. Print a shorter document."];
        return;
    }
    PDFView *viewer = [[PDFView alloc] initWithFrame:NSMakeRect(0, 0, 420, 490)];
    viewer.document = doc;
    viewer.autoScales = YES;
    NSAlert *preview = [NSAlert new];
    preview.messageText = @"FuryLink Print Preview";
    preview.accessoryView = viewer;
    for (NSString *label in @[ @"Close", @"Save PDF…", @"Save Page PNG…", @"Print…" ])
        [preview addButtonWithTitle:label];
    auto choice = [preview runModal] - NSAlertFirstButtonReturn;
    if (choice == 3) {
        NSPrintOperation *operation = [doc printOperationForPrintInfo:NSPrintInfo.sharedPrintInfo
                                                          scalingMode:kPDFPrintPageScaleToFit
                                                           autoRotate:YES];
        [operation runOperation];
    } else if (choice == 1 || choice == 2) {
        NSSavePanel *panel = [NSSavePanel savePanel];
        panel.allowedContentTypes = choice == 1 ? @[ UTTypePDF ] : @[ UTTypePNG ];
        panel.nameFieldStringValue = choice == 1 ? @"FuryLink.pdf" : @"Page.png";
        if ([panel runModal] != NSModalResponseOK)
            return;
        NSData *data;
        if (choice == 1)
            data = doc.dataRepresentation;
        else {
            NSImage *page = [viewer.currentPage thumbnailOfSize:NSMakeSize(1280, 1600)
                                                         forBox:kPDFDisplayBoxMediaBox];
            NSBitmapImageRep *rep = [NSBitmapImageRep imageRepWithData:page.TIFFRepresentation];
            data = [rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
        }
        if (![data writeToURL:panel.URL atomically:YES])
            [self warning:@"Could not export the selected job."];
    }
}
