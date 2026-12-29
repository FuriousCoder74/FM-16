// Host methods. Port authorization exists only for this application run.
- (void)installSampler:(NSMenuItem *)item {
    int port = int(item.tag);
    if (inputDevice || (screen->machine->attached[port] && !screen->machine->samplers[port].installed)) return;
    NSArray *types;
    if (@available(macOS 14.0,*))
        types = @[AVCaptureDeviceTypeMicrophone,AVCaptureDeviceTypeExternal];
    else
        types = @[AVCaptureDeviceTypeBuiltInMicrophone,AVCaptureDeviceTypeExternalUnknown];
    NSArray<AVCaptureDevice *> *devices = [AVCaptureDeviceDiscoverySession
        discoverySessionWithDeviceTypes:types mediaType:AVMediaTypeAudio
        position:AVCaptureDevicePositionUnspecified].devices;
    if (!devices.count) {
        [self warning:@"No audio inputs found. Connect an input and try again."];
        return;
    }
    NSAlert *dialog = [NSAlert new];
    dialog.messageText = [NSString stringWithFormat:@"Mono Sampler on FuryLink %d",port+1];
    dialog.informativeText = @"Choose an input. CloverSampler monitors this input continuously. Any guest can listen or record while installed, including after a restart. Uninstall Hardware disconnects it.";
    NSPopUpButton *picker = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(0,0,340,28) pullsDown:NO];
    for (AVCaptureDevice *device in devices) {
        [picker.menu addItemWithTitle:device.localizedName action:nil keyEquivalent:@""];
    }
    [picker selectItemAtIndex:0];
    dialog.accessoryView = picker;
    [dialog addButtonWithTitle:@"Install"];
    [dialog addButtonWithTitle:@"Cancel"];
    if ([dialog runModal] != NSAlertFirstButtonReturn) return;
    AVCaptureDevice *chosen = devices[picker.indexOfSelectedItem];
    [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio completionHandler:^(BOOL allowed) {
        dispatch_async(dispatch_get_main_queue(), ^{
            if (!allowed) {
                [self warning:@"Microphone access is off. Allow FM-16 in System Settings → Privacy & Security → Microphone."];
                return;
            }
            if (self->inputDevice || (self->screen->machine->attached[port] && !self->screen->machine->samplers[port].installed)) return;
            self->inputDevice = chosen;
            self->inputPort = port;
            self->screen->machine->installSampler(port);
            [self savePreferences];
            [self title];
        });
    }];
}
- (void)stopSampler {
    if (!capture) return;
    [capture stop:captureQueue];
    capture = nil;
    [self title];
}
- (void)syncSampler {
    if (!inputDevice) return;
    auto &m = *screen->machine;
    auto &adc = m.samplers[inputPort];
    BOOL changed = inputMode != adc.mode;
    inputMode = adc.mode;
    if (!adc.mode) [self stopSampler];
    if (changed) [self title];
    BOOL ok = inputDevice.connected;
    if (ok && adc.mode) {
        if (!capture) {
            if (!captureQueue)
                captureQueue = dispatch_queue_create("com.furiosystems.fm16.sampler",DISPATCH_QUEUE_SERIAL);
            capture = [SamplerInput new];
            [capture start:inputDevice queue:captureQueue];
            lastInput = m.ticks;
            [self title];
        }
        std::vector<Byte> pcm;
        ok = [capture drain:pcm monitoring:adc.mode == Machine::Sampler::Monitor];
        // Discard callbacks queued before the guest armed its DMA.
        if (changed && adc.mode == Machine::Sampler::Record) pcm.clear();
        if (!pcm.empty()) {
            m.feedSampler(inputPort,pcm);
            lastInput = m.ticks;
        }
        ok = ok && m.ticks-lastInput < 5*24000000 && !adc.overflow;
    }
    if (!ok) {
        m.attach(inputPort,false);
        inputDevice = nil;
        [self stopSampler];
        [self title];
        [self warning:@"The sampler lost its input or could not keep up. Check the device and reinstall it on FuryLink."];
    }
}
