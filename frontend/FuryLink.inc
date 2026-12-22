- (void)cardMenus:(NSMenu *)menu port:(int)i {
    NSArray *names = @[ @"Serial Modem", @"Printer", @"Scanner", @"Camera", @"Ethernet" ];
    for (int n = 0; n < 5; n++)
        [self item:menu
             title:[@"Install " stringByAppendingString:names[n]]
            action:@selector(addCard:)
               key:@""]
            .tag = (n + 3) * 4 + i;
    [menu addItem:NSMenuItem.separatorItem];
    [self item:menu title:@"Device Status" action:@selector(cardStatus:) key:@""].tag = i;
    [self item:menu title:@"Disconnect" action:@selector(toggleLine:) key:@""].tag = i;
    [self item:menu title:@"Choose Scanner Image…" action:@selector(scanSource:) key:@""].tag = i;
    [self item:menu title:@"Choose Webcam…" action:@selector(webcam:) key:@""].tag = i;
    [self item:menu title:@"Use Test Pattern" action:@selector(pattern:) key:@""].tag = i;
    [self item:menu title:@"Preview Last Print Job…" action:@selector(printJob:) key:@""].tag = i;
}
- (void)addCard:(NSMenuItem *)item {
    int k = item.tag % 4;
    if (!screen->machine->attached[k])
        screen->machine->installCard(k, item.tag / 4);
}
- (void)cardStatus:(NSMenuItem *)item {
    auto &m = *screen->machine;
    int k = item.tag;
    auto &c = m.cards[k];
    NSArray *names = @[
        @"Empty", @"Loopback", @"Mono Sampler", @"Serial Modem", @"Printer", @"Scanner", @"Camera",
        @"Ethernet"
    ];
    NSAlert *alert = [NSAlert new];
    alert.messageText = [NSString stringWithFormat:@"FuryLink %d • %@", k + 1, names[c.id]];
    NSString *source = @"";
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
