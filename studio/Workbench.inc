// Local HTML controls. File access stays in AppKit and the SDK worker.
@interface Workbench : NSObject <WKScriptMessageHandlerWithReply, NSWindowDelegate>
@property NSWindow *window;
@property WKWebView *view;
@property NSTask *worker;
@property NSPipe *requests, *responses;
@property dispatch_queue_t queue;
@property BOOL ready,dirty,testing;
@property NSInteger selected;
@property NSString *testResult;
@end

@implementation Workbench
- (instancetype)init {
    if (!(self=[super init])) return nil;
    self.queue=dispatch_queue_create("com.furiosystems.sdk",DISPATCH_QUEUE_SERIAL);
    WKWebViewConfiguration *config=[WKWebViewConfiguration new];
    config.websiteDataStore=WKWebsiteDataStore.nonPersistentDataStore;
    [config.userContentController addScriptMessageHandlerWithReply:self
          contentWorld:WKContentWorld.pageWorld name:@"studio"];
    NSRect bounds=rect(0,0,1160,760);
    self.window=[[NSWindow alloc] initWithContentRect:bounds styleMask:NSWindowStyleMaskTitled|
        NSWindowStyleMaskResizable|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable
        backing:NSBackingStoreBuffered defer:NO];
    self.window.delegate=self;
    self.window.releasedWhenClosed=NO;
    self.window.contentMinSize=NSMakeSize(960,660);
    self.window.title=@"FuryStudio  —  Tools";
    self.view=[[WKWebView alloc] initWithFrame:bounds configuration:config];
    self.window.contentView=self.view;
    [self.window center];
    NSString *(^read)(NSString *)=^NSString *(NSString *name) {
        return [NSString stringWithContentsOfURL:resource(name) encoding:NSUTF8StringEncoding error:nil];
    };
    NSString *html=[read(@"tools.html") stringByReplacingOccurrencesOfString:@"/*SCRIPT*/" withString:read(@"tools.js")];
    [self.view loadHTMLString:html baseURL:nil];
    return self;
}
- (void)show:(NSInteger)index {
    self.selected=index;
    if (self.ready) [self.view evaluateJavaScript:fmt(@"selectTool(%d)",int(index)) completionHandler:nil];
    [self.window makeKeyAndOrderFront:nil];
}
- (BOOL)confirmQuit {
    if (!self.dirty) return YES;
    NSAlert *alert=[NSAlert new];
    alert.messageText=@"Discard unsaved FuryStudio artwork and samples?";
    alert.informativeText=@"Choose Cancel, then Save Project in Tools to keep your edits.";
    [alert addButtonWithTitle:@"Cancel"];
    [alert addButtonWithTitle:@"Discard"];
    return alert.runModal==NSAlertSecondButtonReturn;
}
- (void)windowWillClose:(NSNotification *)note {
    [self.view evaluateJavaScript:@"stopPlayback()" completionHandler:nil];
}
- (NSString *)process:(NSData *)request {
    if (!self.worker.running) {
        self.worker=[NSTask new];
        self.worker.executableURL=[NSURL fileURLWithPath:python()];
        self.worker.arguments=@[@"-E",@"-B",resource(@"sdk/studio.py").path,NSBundle.mainBundle.resourceURL.path,
            [NSBundle.mainBundle URLForAuxiliaryExecutable:@"furydbg"].path];
        self.requests=[NSPipe pipe];
        self.responses=[NSPipe pipe];
        self.worker.standardInput=self.requests;
        self.worker.standardOutput=self.responses;
        NSError *error=nil;
        if (![self.worker launchAndReturnError:&error]) return nil;
    }
    NSFileHandle *input=self.requests.fileHandleForWriting;
    if (![input writeData:request error:nil] ||
        ![input writeData:[@"\n" dataUsingEncoding:NSUTF8StringEncoding] error:nil]) return nil;
    NSMutableData *message=[NSMutableData data];
    do {
        NSData *part=self.responses.fileHandleForReading.availableData;
        if (!part.length) return nil;
        [message appendData:part];
    } while (((const char *)message.bytes)[message.length-1]!='\n');
    return [[NSString alloc] initWithData:message encoding:NSUTF8StringEncoding];
}
- (void)userContentController:(WKUserContentController *)controller didReceiveScriptMessage:(WKScriptMessage *)message
                  replyHandler:(void (^)(id,NSString *))reply {
    if (!message.frameInfo.mainFrame || ![message.body isKindOfClass:NSString.class]) {
        reply(nil,@"Invalid request"); return;
    }
    NSMutableDictionary *q=mutableJSON([message.body dataUsingEncoding:NSUTF8StringEncoding]);
    NSString *op=q[@"action"];
    if ([op isEqual:@"ready"]) { self.ready=YES; reply(@(self.testing ? -1 : self.selected),nil); return; }
    if ([op isEqual:@"dirty"]) {
        self.dirty=[q[@"value"] boolValue]; self.window.documentEdited=self.dirty;
        reply(@YES,nil); return;
    }
    if (self.testing && [op isEqual:@"capture"]) {
        int index=[q[@"index"] intValue];
        [self.view takeSnapshotWithConfiguration:nil completionHandler:^(NSImage *image, NSError *error) {
            NSBitmapImageRep *rep=[NSBitmapImageRep imageRepWithData:image.TIFFRepresentation];
            NSData *png=[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
            BOOL ok=[png writeToFile:fmt(@"studio-tool-%d.png",index) atomically:YES];
            reply(ok ? @YES : nil,ok ? nil : @"Could not capture view");
        }];
        return;
    }
    if ([op isEqual:@"tested"]) { self.testResult=q[@"result"]; reply(@YES,nil); return; }
    [q removeObjectForKey:@"input"];
    [q removeObjectForKey:@"output"];
    if ([@[@"openDisk",@"painting",@"symbols",@"add",@"boot",@"palette",@"image",@"lut",@"pcm",@"project"] containsObject:op]) {
        NSOpenPanel *panel=[NSOpenPanel openPanel];
        panel.message=q[@"prompt"] ?: @"Choose a source file";
        if (panel.runModal!=NSModalResponseOK) { reply(@"{}",nil); return; }
        q[@"input"]=panel.URL.path;
        if ([op isEqual:@"pcm"] && [panel.URL.pathExtension.lowercaseString isEqual:@"f32"]) {
            NSNumber *size=nil;
            [panel.URL getResourceValue:&size forKey:NSURLFileSizeKey error:nullptr];
            if (size.longLongValue!=32*1024*1024) { reply(nil,@"Choose a 32 MiB FuryDisk."); return; }
            NSString *failure=nil;
            NSData *data=[NSData dataWithContentsOfURL:panel.URL];
            if (!data) { reply(nil,@"Cannot read the disk."); return; }
            NSString *take=chooseRecording(data,&failure);
            if (!take) { reply(failure ? nil : @"{}",failure); return; }
            q[@"take"]=take;
        }
    }
    if ([@[@"export",@"extract",@"add",@"boot"] containsObject:op]) {
        NSSavePanel *panel=[NSSavePanel savePanel];
        panel.message=@"Choose a new filename. Existing files are protected.";
        panel.nameFieldStringValue=[q[@"filename"] lastPathComponent];
        if (panel.runModal!=NSModalResponseOK) { reply(@"{}",nil); return; }
        q[@"output"]=panel.URL.path;
    }
    if (!python()) { reply(nil,@"Install Python 3.9 or newer."); return; }
    NSData *request=[NSJSONSerialization dataWithJSONObject:q options:0 error:nil];
    dispatch_async(self.queue,^{
        NSString *response=[self process:request];
        dispatch_async(dispatch_get_main_queue(),^{
            reply(response,response ? nil : @"SDK worker unavailable. Reopen your disk.");
        });
    });
}
@end
