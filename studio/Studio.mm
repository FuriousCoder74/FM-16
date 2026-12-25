#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#import <AVFoundation/AVFoundation.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include "machine.hpp"
#include <cmath>
#include <algorithm>
#include <vector>

namespace {
using Color = unsigned;
constexpr Color bg = 0x101116, panel = 0x191b23, inset = 0x11131a, line = 0x30333f,
                ink = 0xf2f4fa, subtle = 0xa5abbd, dim = 0x727a91, mint = 0x64ebbd,
                accent[] = {mint, 0xb19aff, 0xffbc73, 0xff859e};
constexpr float W = 1160, H = 766;
constexpr int Tie = 1; // Shared .clover and SONG.DAT cell value.
NSColor *color(Color c, CGFloat a=1) {
    return [NSColor colorWithSRGBRed:(c>>16)/255. green:((c>>8)&255)/255. blue:(c&255)/255. alpha:a];
}
NSRect rect(CGFloat x, CGFloat y, CGFloat w, CGFloat h) { return NSMakeRect(x,y,w,h); }
void box(NSRect r, Color c, CGFloat radius=0, CGFloat alpha=1) {
    [color(c,alpha) setFill];
    [[NSBezierPath bezierPathWithRoundedRect:r xRadius:radius yRadius:radius] fill];
}
void text(NSString *s, NSRect r, CGFloat size=13, Color c=ink, int align=0,
          bool mono=false, CGFloat weight=NSFontWeightMedium) {
    NSFont *font = mono ? [NSFont monospacedSystemFontOfSize:size weight:weight] :
                          [NSFont systemFontOfSize:size weight:weight];
    NSDictionary *attrs = @{NSFontAttributeName:font,NSForegroundColorAttributeName:color(c)};
    NSSize actual = [s sizeWithAttributes:attrs];
    CGFloat x = align==0 ? NSMinX(r) : align==1 ? NSMidX(r)-actual.width/2 : NSMaxX(r)-actual.width;
    [NSGraphicsContext saveGraphicsState];
    NSRectClip(r);
    [s drawAtPoint:NSMakePoint(round(x),round(NSMidY(r)-actual.height/2)) withAttributes:attrs];
    [NSGraphicsContext restoreGraphicsState];
}
void icon(NSString *name, NSRect r, Color c, CGFloat size=14) {
    NSImage *image = [NSImage imageWithSystemSymbolName:name accessibilityDescription:nil];
    NSImageSymbolConfiguration *cfg = [NSImageSymbolConfiguration configurationWithPointSize:size
                                                                                     weight:NSFontWeightSemibold];
    cfg = [cfg configurationByApplyingConfiguration:
           [NSImageSymbolConfiguration configurationWithPaletteColors:@[color(c)]]];
    image = [image imageWithSymbolConfiguration:cfg];
    NSSize d = image.size;
    [image drawInRect:rect(round(NSMidX(r)-d.width/2), round(NSMidY(r)-d.height/2),d.width,d.height)
             fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
}
NSString *fmt(NSString *format, int n) { return [NSString stringWithFormat:format,n]; }
NSString *noteName(int n) {
    NSArray *names = @[@"C",@"C♯",@"D",@"D♯",@"E",@"F",@"F♯",@"G",@"G♯",@"A",@"A♯",@"B"];
    return [NSString stringWithFormat:@"%@%d",names[n%12],n/12-1];
}
NSURL *resource(NSString *name) { return [NSBundle.mainBundle.resourceURL URLByAppendingPathComponent:name]; }
NSData *json(id object) { return [NSJSONSerialization dataWithJSONObject:object options:NSJSONWritingSortedKeys|NSJSONWritingWithoutEscapingSlashes error:nullptr]; }
id mutableJSON(NSData *data) {
    return data ? [NSJSONSerialization JSONObjectWithData:data options:NSJSONReadingMutableContainers error:nullptr] : nil;
}
NSDictionary *fxDefaults() {
    return @{@"resonance":@0,@"crush":@0,@"hold":@0,@"fx":@0,
          @"paramA":@128,@"paramB":@120,@"wet":@90,@"extra":@64,@"pcm":@"",@"loop":@NO};
}
NSArray *controlKeys() {
    static NSArray *keys=@[@"pw_a",@"pw_b",@"gain_a",@"gain_b",@"tune_a",@"tune_b",@"synth",
        @"filter_mode",@"f_attack",@"f_decay",@"f_sustain",@"f_release",@"f_depth",@"lfo_wave",
        @"lfo_target",@"lfo_rate",@"lfo_depth",@"fx_words"];
    return keys;
}
NSDictionary *modDefaults() {
    static NSDictionary *values=nil;
    if (!values) {
        NSMutableDictionary *d=[@{@"loopStart":@0,@"loopEnd":@0} mutableCopy];
        for (unsigned i=0;i<fm::X_COUNT;i++) d[controlKeys()[i]]=@(fm::Machine::defaults[i]);
        values=d;
    }
    return values;
}
NSData *sampleData(NSDictionary *voice) {
    return [[NSData alloc] initWithBase64EncodedString:voice[@"pcm"] ?: @"" options:0];
}
int workspace(int mode, int words=0) { return mode>=1 && mode<=3 ? 2*(words ?: 4096) : 0; }
int allocationFor(NSDictionary *v) { return workspace([v[@"fx"] intValue],[v[@"fx_words"] intValue]); }
struct Hit {
    NSRect r;
    void (^action)(CGFloat);
    bool slider;
    int pianoKey = 0;
};
}

namespace {
NSString *python() {
    for (NSString *path in @[@STUDIO_PYTHON, @"/opt/homebrew/bin/python3", @"/usr/local/bin/python3", @"/usr/bin/python3"])
        if ([NSFileManager.defaultManager isExecutableFileAtPath:path]) return path;
    return nil;
}
// Always build in a private directory. Only a completed render can reach a chosen document.
NSData *compileProject(NSData *data, NSString *format, int voice, NSString **failure, NSString *take=nil) {
    NSURL *folder = [[NSURL fileURLWithPath:NSTemporaryDirectory()] URLByAppendingPathComponent:NSUUID.UUID.UUIDString];
    NSFileManager *fs = NSFileManager.defaultManager;
    NSError *error = nil;
    if (![fs createDirectoryAtURL:folder withIntermediateDirectories:NO attributes:nil error:&error]) {
        *failure = error.localizedDescription;
        return nil;
    }
    @try {
        NSURL *source = [folder URLByAppendingPathComponent:@"song.clover"];
        NSURL *output = [folder URLByAppendingPathComponent:@"output"];
        if (![data writeToURL:source options:NSDataWritingAtomic error:&error]) {
            *failure = error.localizedDescription;
            return nil;
        }
        if (!python()) { *failure = @"Python 3.9 or newer is required."; return nil; }
        NSTask *task = [NSTask new];
        task.executableURL = [NSURL fileURLWithPath:python()];
        task.arguments = @[@"-E", @"-B", resource(@"sdk/clovertracker.py").path,source.path,format,
                           @"--assets",NSBundle.mainBundle.resourceURL.path,
                           @"--voice",fmt(@"%d",voice+1),@"-o",output.path,@"--rom",resource(@"furyos.bin").path,
                           @"--emulator",[NSBundle.mainBundle URLForAuxiliaryExecutable:@"fm16"].path ?: @""];
        if (take) task.arguments = [task.arguments arrayByAddingObject:[@"--take=" stringByAppendingString:take]];
        NSPipe *pipe = [NSPipe pipe];
        task.standardError = pipe;
        task.standardOutput = pipe;
        if (![task launchAndReturnError:&error]) { *failure = error.localizedDescription; return nil; }
        NSData *log = [pipe.fileHandleForReading readDataToEndOfFile];
        [task waitUntilExit];
        if (task.terminationStatus) {
            NSString *message = [[NSString alloc] initWithData:log encoding:NSUTF8StringEncoding];
            *failure = [[message componentsSeparatedByString:@"error: "] lastObject] ?: @"Render failed";
            return nil;
        }
        if ([format isEqual:@"check"]) return log;
        NSData *result = [NSData dataWithContentsOfURL:output options:0 error:&error];
        if (!result) *failure = error.localizedDescription;
        return result;
    } @finally {
        [fs removeItemAtURL:folder error:nullptr];
    }
}
NSString *chooseRecording(NSData *data, NSString **failure) {
    NSData *catalog=compileProject(data,@"takes",0,failure);
    if (!catalog) return nil;
    NSArray *names=mutableJSON(catalog);
    if (names.count<=1) return names.firstObject;
    NSPopUpButton *files=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(0,0,280,26) pullsDown:NO];
    [files addItemsWithTitles:names];
    NSAlert *choice=[NSAlert new];
    choice.messageText=@"Choose a recording";
    choice.accessoryView=files;
    [choice addButtonWithTitle:@"Load Sample"];
    [choice addButtonWithTitle:@"Cancel"];
    if ([choice runModal]!=NSAlertFirstButtonReturn) return nil;
    return files.titleOfSelectedItem;
}
}

@interface Tracker : NSView <NSWindowDelegate> {
    NSMutableDictionary *song;
    NSURL *document;
    NSData *saved, *cachedSong, *cachedAudio;
    NSMutableArray<NSData *> *undoStack, *redoStack;
    NSString *title, *notice, *busy;
    AVAudioPlayer *player;
    fm::Machine synth;
    AVAudioEngine *previewEngine;
    AVAudioPlayerNode *previewPlayer;
    AVAudioFormat *previewFormat;
    unsigned previewGeneration;
    int heldNote, heldSource, previewVoice;
    bool writeMode, offline;
    int pageIndex;
    int tailFrames;
    int pattern, row, voice, octave, playStep, generation;
    bool repeatSong, playing, dragging, patternOnly;
    std::vector<Hit> hits;
    Hit dragHit;
    dispatch_queue_t renderer;
}
- (void)play:(id)sender;
- (void)exportMenu:(id)sender;
- (BOOL)confirmClose;
- (int)smoke;
@end

@implementation Tracker
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (NSArray *)patterns { return song[@"patterns"]; }
- (NSMutableDictionary *)instrument { return song[@"voices"][voice]; }
- (NSMutableArray *)notes { return song[@"patterns"][pattern][row]; }
- (instancetype)initWithFrame:(NSRect)frame {
    if ((self = [super initWithFrame:frame])) {
        renderer = dispatch_queue_create("fm16.clovertracker.render",DISPATCH_QUEUE_SERIAL);
        undoStack = [NSMutableArray array];
        redoStack = [NSMutableArray array];
        previewFormat = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:22050 channels:2];
        octave = 4;
        playStep = -1;
        repeatSong = true;
        song = mutableJSON([NSData dataWithContentsOfURL:resource(@"Moonrise.clover")]);
        saved = json(song);
        title = @"Moonrise";
        notice = @"Ready";
    }
    return self;
}
- (void)refresh {
    self.needsDisplay = YES;
    self.window.documentEdited = ![saved isEqual:json(song)];
}
- (void)stopTransport {
    generation++;
    [player stop];
    player = nil;
    playing = false;
    playStep = -1;
    busy = nil;
    notice = @"Ready";
    [self refresh];
}
- (void)cutPreview {
    previewGeneration++;
    [previewPlayer stop];
    heldNote = 0;
    heldSource = 0;
    self.needsDisplay = YES;
}
- (void)stop {
    [self cutPreview];
    [self stopTransport];
}
- (void)windowDidResignKey:(NSNotification *)notification { [self cutPreview]; }
- (void)releaseSource:(int)source {
    if (!heldNote || heldSource != source) return;
    heldNote = 0;
    synth.reg(fm::V0_GATE) = (synth.reg(fm::V0_GATE)&~3) | 2;
    tailFrames=44100;
    self.needsDisplay = YES;
}
// Fill short buffers on the main queue so a held note tracks inspector edits.
// The device callback never touches the document or the Clover machine.
- (AVAudioPCMBuffer *)previewBuffer {
    NSDictionary *v = song[@"voices"][previewVoice];
    for (unsigned i=0;i<fm::X_COUNT;i++) {
        NSString *key=controlKeys()[i];
        synth.controls[0][i]=[(v[key] ?: modDefaults()[key]) intValue];
    }
    synth.reg(fm::V0_WAVES) = [v[@"a"] intValue] | ([v[@"b"] intValue]<<4);
    synth.reg(fm::V0_MIX) = [v[@"mix"] intValue];
    synth.reg(fm::V0_PAN) = [v[@"pan"] intValue];
    synth.reg(fm::V0_ATTACK) = [v[@"attack"] intValue];
    synth.reg(fm::V0_DECAY) = [v[@"decay"] intValue];
    synth.reg(fm::V0_SUSTAIN) = [v[@"sustain"] intValue];
    synth.reg(fm::V0_RELEASE) = [v[@"release"] intValue];
    synth.reg(fm::V0_FILTER) = [v[@"filter"] intValue] | ([v[@"resonance"] intValue]<<8);
    synth.reg(fm::V0_CRUSH) = [v[@"crush"] intValue] | ([v[@"hold"] intValue]<<8);
    synth.reg(fm::V0_FX) = [v[@"fx"] intValue];
    synth.reg(fm::V0_FX_BASE) = 65536-([v[@"fx_words"] intValue] ?: 4096);
    synth.reg(fm::V0_FX_PARAMS) = [v[@"paramA"] intValue] | ([v[@"paramB"] intValue]<<8);
    synth.reg(fm::V0_FX_MIX) = [v[@"wet"] intValue] | ([v[@"extra"] intValue]<<8);
    synth.reg(fm::V0_DRIVE) = [v[@"drive"] intValue];
    AVAudioPCMBuffer *pcm = [[AVAudioPCMBuffer alloc] initWithPCMFormat:previewFormat frameCapacity:256];
    pcm.frameLength = pcm.frameCapacity;
    for (unsigned i=0; i<pcm.frameLength; ++i) {
        synth.sample();
        ++synth.samples;
        for (int c=0; c<2; ++c) {
            pcm.floatChannelData[c][i] = synth.audio.front()/32768.f;
            synth.audio.pop_front();
        }
    }
    return pcm;
}
- (void)queuePreview:(unsigned)token {
    if (token != previewGeneration) return;
    if (!heldNote && !synth.voices[0].stage) {
        if (!synth.reg(fm::V0_FX) || tailFrames<=0) return;
        tailFrames-=256;
    }
    [previewPlayer scheduleBuffer:[self previewBuffer] completionHandler:^{
        dispatch_async(dispatch_get_main_queue(), ^{ [self queuePreview:token]; });
    }];
}
- (void)press:(int)n source:(int)source {
    // Audition replaces only the live note. Writing stops playback via beginEdit.
    [self cutPreview];
    if (writeMode) [self put:n];
    heldNote = n;
    heldSource = source;
    previewVoice = voice;
    synth.reg(fm::MASTER) = 255;
    synth.reg(fm::V0_FREQ_A) = synth.reg(fm::V0_FREQ_B) = lround(7040*exp2((n-69)/12.0));
    synth.effects[0]={};
    NSData *pcm=sampleData(self.instrument);
    unsigned loop=[self.instrument[@"loopStart"] unsignedIntValue];
    unsigned end=[self.instrument[@"loop"] boolValue] ? [self.instrument[@"loopEnd"] unsignedIntValue] : 0;
    if (!end) end=(unsigned)pcm.length;
    synth.reg(fm::V0_START)=0;
    synth.reg(fm::V0_LOOP)=loop&65535;
    synth.reg(fm::V0_LOOP_H)=loop>>16;
    synth.reg(fm::V0_END)=end&65535;
    synth.reg(fm::V0_END_H)=end>>16;
    if (pcm.length) {
        [pcm getBytes:&synth.mem[0x300000] length:pcm.length];
        synth.reg(fm::V0_RATE)=lround(4096*exp2((n-60)/12.0));
    }
    synth.reg(fm::V0_GATE) = pcm.length ? ([self.instrument[@"loop"] boolValue]?29:21) : 1;
    NSError *error = nil;
    if (!previewEngine) {
        previewEngine = [AVAudioEngine new];
        if (offline && ![previewEngine enableManualRenderingMode:AVAudioEngineManualRenderingModeOffline
            format:previewFormat maximumFrameCount:256 error:&error]) {
            NSLog(@"Manual rendering failed %@",error);
            [self cutPreview];
            return;
        }
        previewPlayer = [AVAudioPlayerNode new];
        [previewEngine attachNode:previewPlayer];
#if __MAC_OS_X_VERSION_MAX_ALLOWED >= 270000
        if (@available(macOS 27.0, *)) {
            [previewEngine connect:previewPlayer to:previewEngine.mainMixerNode format:previewFormat error:&error];
        } else
#endif
            [previewEngine connect:previewPlayer to:previewEngine.mainMixerNode format:previewFormat];
    }
    if (error || (!previewEngine.running && ![previewEngine startAndReturnError:&error])) {
        [self cutPreview];
        previewEngine = nil;
        previewPlayer = nil;
        notice = @"Piano audio unavailable";
        NSLog(@"Clover preview %@",error);
        return;
    }
    for (int i=0; i<3; ++i) [self queuePreview:previewGeneration];
    [previewPlayer play];
}
- (void)beginEdit {
    [self stopTransport];
    [undoStack addObject:json(song)];
    if (undoStack.count > 100) [undoStack removeObjectAtIndex:0];
    [redoStack removeAllObjects];
}
- (void)restore:(NSMutableArray *)from to:(NSMutableArray *)to {
    if (!from.count) return;
    [self stop];
    [to addObject:json(song)];
    song = mutableJSON(from.lastObject);
    [from removeLastObject];
    pattern = std::min(pattern,(int)self.patterns.count-1);
    [self refresh];
}
- (void)undoEdit:(id)sender { [self restore:undoStack to:redoStack]; }
- (void)redoEdit:(id)sender { [self restore:redoStack to:undoStack]; }
- (void)put:(int)key {
    [self beginEdit];
    [self notes][voice] = @(key);
    if ([self aramBytes]>131072) {
        [self undoEdit:nil];
        [redoStack removeAllObjects];
        notice=@"Not enough ARAM for another note";
        return;
    }
    row = (row+1)%16;
    [self refresh];
}
- (void)changePattern:(int)operation {
    if (operation < 0 && self.patterns.count == 1) {
        notice = @"Keep at least one pattern"; return;
    }
    if (operation >= 0 && self.patterns.count >= 8) {
        notice = @"Eight patterns maximum"; return;
    }
    [self beginEdit];
    NSMutableArray *patterns = song[@"patterns"];
    if (operation < 0) {
        [patterns removeObjectAtIndex:pattern];
        pattern = std::min(pattern,(int)patterns.count-1);
    } else {
        NSMutableArray *next = mutableJSON(json(patterns[pattern]));
        if (!operation) for (NSMutableArray *step in next)
            for (int k=0;k<4;k++) step[k] = @0;
        [patterns insertObject:next atIndex:++pattern];
        if ([self aramBytes]>131072) {
            pattern--;
            [self undoEdit:nil];
            [redoStack removeAllObjects];
            notice=@"Not enough ARAM to duplicate";
            return;
        }
    }
    row = 0;
    [self refresh];
}
- (void)alert:(NSString *)message {
    NSAlert *alert = [NSAlert new];
    alert.messageText = @"CloverTracker";
    alert.informativeText = message ?: @"Operation failed";
    [alert runModal];
}
- (BOOL)saveTo:(NSURL *)url {
    NSError *error = nil;
    NSData *data = json(song);
    if (![data writeToURL:url options:NSDataWritingAtomic error:&error]) {
        [self alert:error.localizedDescription]; return NO;
    }
    saved = data;
    document = url;
    title = url.lastPathComponent.stringByDeletingPathExtension;
    notice = @"Saved";
    [self refresh];
    return YES;
}
- (NSURL *)destination:(NSString *)ext {
    NSSavePanel *panel = [NSSavePanel savePanel];
    panel.nameFieldStringValue = [title stringByAppendingPathExtension:ext];
    panel.allowedContentTypes = @[[UTType typeWithFilenameExtension:ext] ?: UTTypeData];
    return [panel runModal] == NSModalResponseOK ? panel.URL : nil;
}
- (void)saveAs:(id)sender {
    NSURL *url = [self destination:@"clover"];
    if (url) [self saveTo:url];
}
- (void)save:(id)sender {
    if (document) [self saveTo:document]; else [self saveAs:sender];
}
- (BOOL)confirmClose {
    if ([saved isEqual:json(song)]) return YES;
    NSAlert *a = [NSAlert new];
    a.messageText = [@"Save changes to " stringByAppendingString:title];
    [a addButtonWithTitle:@"Save"];
    [a addButtonWithTitle:@"Cancel"];
    [a addButtonWithTitle:@"Discard Changes"];
    NSModalResponse response = [a runModal];
    if (response == NSAlertThirdButtonReturn) return YES;
    if (response == NSAlertFirstButtonReturn) [self save:nil];
    return [saved isEqual:json(song)];
}
- (BOOL)windowShouldClose:(NSWindow *)window { return [self confirmClose]; }
- (void)replaceSong:(NSMutableDictionary *)value url:(NSURL *)url name:(NSString *)name {
    [self stop];
    [undoStack removeAllObjects]; [redoStack removeAllObjects];
    song = value;
    document = url;
    title = name;
    saved = json(song);
    pattern = row = voice = 0;
    [self refresh];
}
- (void)newSong:(id)sender {
    if (![self confirmClose]) return;
    NSMutableDictionary *value = mutableJSON([NSData dataWithContentsOfURL:resource(@"Moonrise.clover")]);
    NSMutableArray *rows = [NSMutableArray array];
    for (int i=0;i<16;i++) [rows addObject:[@[@0,@0,@0,@0] mutableCopy]];
    value[@"patterns"] = [NSMutableArray arrayWithObject:rows];
    [self replaceSong:value url:nil name:@"Untitled"];
}
- (void)demo:(id)sender {
    if ([self confirmClose]) [self replaceSong:mutableJSON([NSData dataWithContentsOfURL:resource(@"Moonrise.clover")])
                                         url:nil name:@"Moonrise"];
}
- (void)firefly:(id)sender {
    if ([self confirmClose]) [self replaceSong:mutableJSON([NSData dataWithContentsOfURL:resource(@"Firefly.clover")])
                                         url:nil name:@"Firefly"];
}
- (void)undertow:(id)sender {
    if ([self confirmClose]) [self replaceSong:mutableJSON([NSData dataWithContentsOfURL:resource(@"Undertow.clover")])
                                         url:nil name:@"Undertow"];
}
- (void)openSong:(id)sender {
    if (![self confirmClose]) return;
    NSOpenPanel *p = [NSOpenPanel openPanel];
    p.allowedContentTypes = @[[UTType typeWithFilenameExtension:@"clover"] ?: UTTypeData,
                              [UTType typeWithFilenameExtension:@"f32"] ?: UTTypeData];
    if ([p runModal] != NSModalResponseOK) return;
    NSNumber *size = nil;
    [p.URL getResourceValue:&size forKey:NSURLFileSizeKey error:nullptr];
    NSString *failure = nil;
    BOOL disk = [p.URL.pathExtension.lowercaseString isEqual:@"f32"];
    BOOL validSize = disk ? size.longLongValue==33554432 : size.longLongValue<=262144;
    NSData *data = size && validSize ? [NSData dataWithContentsOfURL:p.URL] : nil;
    if (disk && data) data = compileProject(data,@"import",0,&failure);
    if (!data || !compileProject(data,@"check",0,&failure) || !mutableJSON(data)) {
        [self alert:failure ?: @"Cannot read this CloverTracker file."]; return;
    }
    [self replaceSong:mutableJSON(data) url:disk ? nil : p.URL name:p.URL.lastPathComponent.stringByDeletingPathExtension];
}
- (void)startAudio:(NSData *)data {
    NSError *error = nil;
    player = [[AVAudioPlayer alloc] initWithData:data error:&error];
    player.numberOfLoops = repeatSong ? -1 : 0;
    if (!patternOnly) pattern=0;
    playStep=pattern*16;
    if (![player play]) { [self alert:error.localizedDescription ?: @"Audio playback unavailable."]; return; }
    playing = true;
    notice = patternOnly ? @"Playing pattern" : @"Playing song";
    [self refresh];
}
- (void)render:(NSString *)format to:(NSURL *)url {
    [self stop];
    NSData *data = json(song);
    int version = generation, selectedVoice = voice;
    if (!url && patternOnly) {
        NSMutableDictionary *clip = [song mutableCopy];
        clip[@"patterns"] = @[self.patterns[pattern]];
        data = json(clip);
    }
    if (!url && [data isEqual:cachedSong]) { [self startAudio:cachedAudio]; return; }
    busy = url ? @"Exporting…" : @"Rendering in FuryOS…";
    [self refresh];
    dispatch_async(renderer, ^{
        NSString *failure = nil;
        NSData *result = compileProject(data,format,selectedVoice,&failure);
        dispatch_async(dispatch_get_main_queue(), ^{
            if (version != self->generation) return;
            self->busy = nil;
            if (!result) { [self alert:failure]; [self refresh]; return; }
            if ([format isEqual:@"wav"]) { self->cachedSong = data; self->cachedAudio = result; }
            if (!url) [self startAudio:result];
            else {
                NSError *error = nil;
                if ([result writeToURL:url options:NSDataWritingAtomic error:&error])
                    self->notice = @"Export complete";
                else [self alert:error.localizedDescription];
                [self refresh];
            }
        });
    });
}
- (void)play:(id)sender {
    if (playing || busy) [self stop]; else [self render:@"wav" to:nil];
}
- (void)tick:(NSTimer *)timer {
    if (!playing) return;
    if (!player.isPlaying) { [self stopTransport]; return; }
    int count = patternOnly ? 16 : (int)self.patterns.count*16;
    int step = std::min((int)(player.currentTime*count/player.duration),count-1);
    if (patternOnly) step += pattern*16;
    if (step != playStep) {
        playStep = step;
        pattern = step/16;
        self.needsDisplay = YES;
    }
}
- (void)exportItem:(NSMenuItem *)item {
    NSString *ext = item.representedObject;
    NSURL *url = [self destination:[ext isEqual:@"editor"] ? @"f32" : ext];
    if (url) [self render:ext to:url];
}
- (void)exportMenu:(id)sender {
    NSMenu *menu = [NSMenu new];
    for (NSArray *pair in @[@[@"Stereo WAV…",@"wav"],@[@"Playback disk…",@"f32"],
                             @[@"FM-16 editor disk…",@"editor"],
                             @[@"Clover sequence…",@"seq"],@[@"PCM bank…",@"bank"],@[@"Selected voice patch…",@"patch"]]) {
        NSMenuItem *item = [menu addItemWithTitle:pair[0] action:@selector(exportItem:) keyEquivalent:@""];
        item.representedObject = pair[1]; item.target = self;
    }
    [menu popUpMenuPositioningItem:nil atLocation:NSMakePoint(1000*self.bounds.size.width/W,62*self.bounds.size.height/H)
                            inView:self];
}

- (void)hit:(NSRect)r action:(void (^)(void))action {
    hits.push_back({r, ^(CGFloat){ action(); }, false});
}
- (void)button:(NSRect)r symbol:(NSString *)name active:(BOOL)active action:(void (^)(void))action {
    box(r,active ? mint : line,7,active ? 0.14 : 0.7);
    icon(name,r,active ? mint : ink);
    [self hit:r action:action];
}
- (void)mouseDown:(NSEvent *)e {
    [self.window makeFirstResponder:self];
    [self displayIfNeeded];
    NSPoint p = [self convertPoint:e.locationInWindow fromView:nil];
    p.x *= W/self.bounds.size.width; p.y *= H/self.bounds.size.height;
    for (auto it=hits.rbegin();it!=hits.rend();++it) {
        if (!NSPointInRect(p,it->r)) continue;
        Hit h = *it;
        if (h.pianoKey) { [self press:h.pianoKey source:-1]; return; }
        if (h.slider) { dragHit=h; dragging=true; [self beginEdit]; }
        h.action(std::clamp((p.x-h.r.origin.x)/h.r.size.width,0.,1.));
        [self refresh];
        return;
    }
}
- (void)mouseDragged:(NSEvent *)e {
    if (heldSource == -1 && !writeMode && heldNote) {
        NSPoint p = [self convertPoint:e.locationInWindow fromView:nil];
        p.x *= W/self.bounds.size.width; p.y *= H/self.bounds.size.height;
        for (auto it=hits.rbegin();it!=hits.rend();++it) {
            if (!it->pianoKey || !NSPointInRect(p,it->r)) continue;
            if (heldNote != it->pianoKey) [self press:it->pianoKey source:-1];
            return;
        }
    }
    if (!dragging) return;
    CGFloat x = [self convertPoint:e.locationInWindow fromView:nil].x*W/self.bounds.size.width;
    dragHit.action(std::clamp((x-dragHit.r.origin.x)/dragHit.r.size.width,0.,1.));
    [self refresh];
}
- (void)mouseUp:(NSEvent *)e { [self releaseSource:-1]; dragging=false; dragHit={}; }
- (void)keyUp:(NSEvent *)e { [self releaseSource:e.keyCode+1]; }
- (void)keyDown:(NSEvent *)e {
    NSString *key = e.charactersIgnoringModifiers.lowercaseString;
    if (!key.length) return;
    if (e.modifierFlags & (NSEventModifierFlagCommand|NSEventModifierFlagControl)) {
        [super keyDown:e]; return;
    }
    switch ([key characterAtIndex:0]) {
        case ' ': if (!e.isARepeat) [self play:nil]; break;
        case 9: if (!e.isARepeat) writeMode=!writeMode; break;
        case 27: [self stop]; break;
        case NSUpArrowFunctionKey: row=(row+15)%16; break;
        case NSDownArrowFunctionKey: row=(row+1)%16; break;
        case NSLeftArrowFunctionKey: voice=(voice+3)%4; break;
        case NSRightArrowFunctionKey: voice=(voice+1)%4; break;
        case '-': octave=std::max(1,octave-1); break;
        case '=': case '+': octave=std::min(6,octave+1); break;
        case 127: case NSDeleteFunctionKey: [self put:0]; break;
        case 't': case 'l': if (!e.isARepeat) [self put:Tie]; break;
        default: {
            NSRange r = [@"zsxdcvgbhnjm" rangeOfString:key];
            if (r.location==NSNotFound) { [super keyDown:e]; return; }
            if (!e.isARepeat) [self press:12*(octave+1)+(int)r.location source:e.keyCode+1];
        }
    }
    [self refresh];
}
- (int)aramBytes {
    int bytes = 8;
    for (NSArray *page in self.patterns)
        for (NSArray *step in page) for (int k=0;k<4;k++)
            if ([step[k] intValue]>Tie && ![song[@"voices"][k][@"mute"] boolValue]) bytes+=16;
    for (NSDictionary *v in song[@"voices"]) bytes+=(int)sampleData(v).length+allocationFor(v);
    return bytes;
}
- (void)header {
    for (int k=0;k<4;++k) {
        NSRect leaf = rect(25+(k%2)*18,21+(k/2)*18,16,16);
        [color(mint) setFill];
        [[NSBezierPath bezierPathWithOvalInRect:leaf] fill];
        box(rect(leaf.origin.x+(1-k%2)*8,leaf.origin.y+(1-k/2)*8,8,8),mint);
    }
    text(@"F U R Y S T U D I O",rect(72,15,200,16),10,mint,0,false,NSFontWeightBold);
    text(@"CloverTracker",rect(71,30,240,30),23,ink,0,false,NSFontWeightBold);
    NSRect mode = rect(245,20,112,38);
    box(mode,panel,8);
    text(patternOnly?@"Pattern":@"Song",rect(248,20,79,38),14,ink,1);
    icon(@"arrow.left.arrow.right",rect(324,20,25,38),subtle,12);
    [self hit:mode action:^{
        [self stop];
        self->patternOnly = !self->patternOnly;
        self->notice = self->patternOnly ? @"Preview current pattern" : @"Preview entire song";
    }];
    NSRect play = rect(365,20,105,38);
    box(play,mint,9);
    icon(playing||busy ? @"stop.fill":@"play.fill",rect(376,20,26,38),bg,14);
    text(busy?@"Cancel":playing?@"Stop":@"Play",rect(403,20,60,38),14,bg,0,false,NSFontWeightBold);
    [self hit:play action:^{ [self play:nil]; }];
    [self button:rect(478,20,40,38) symbol:@"repeat" active:repeatSong action:^{
        self->repeatSong = !self->repeatSong;
        self->player.numberOfLoops = self->repeatSong ? -1:0;
    }];
    box(rect(536,20,150,38),panel,8);
    for (int delta : {-1,1}) {
        NSRect r = rect(delta<0?536:652,20,34,38);
        icon(delta<0?@"minus":@"plus",r,subtle,12);
        [self hit:r action:^{
            [self beginEdit];
            self->song[@"bpm"] = @(std::clamp([self->song[@"bpm"] intValue]+delta,50,240));
        }];
    }
    [self hit:rect(570,20,81,38) action:^{
        NSAlert *alert=[NSAlert new];
        alert.messageText=@"Tempo in BPM";
        alert.informativeText=@"Choose a whole number from 50 to 240.";
        NSTextField *field=[[NSTextField alloc] initWithFrame:rect(0,0,150,25)];
        field.stringValue=[self->song[@"bpm"] stringValue];
        alert.accessoryView=field;
        alert.window.initialFirstResponder=field;
        [alert addButtonWithTitle:@"Set Tempo"];
        [alert addButtonWithTitle:@"Cancel"];
        if ([alert runModal] != NSAlertFirstButtonReturn) return;
        int bpm=field.intValue;
        if (bpm<50 || bpm>240 || ![field.stringValue isEqual:fmt(@"%d",bpm)]) {
            [self alert:@"Enter a tempo from 50 to 240."]; return;
        }
        [self beginEdit];
        self->song[@"bpm"]=@(bpm);
    }];
    text([song[@"bpm"] stringValue],rect(567,20,43,38),18,ink,1,true,NSFontWeightBold);
    text(@"BPM",rect(616,20,34,38),11,subtle,0,false,NSFontWeightBold);
    text([NSString stringWithFormat:@"%02d · %02d",pattern+1,playing?playStep%16+1:row+1],
         rect(702,20,100,38),16,mint,1,true);
    [self button:rect(864,20,38,38) symbol:@"doc.badge.plus" active:NO action:^{ [self newSong:nil]; }];
    [self button:rect(910,20,38,38) symbol:@"folder" active:NO action:^{ [self openSong:nil]; }];
    [self button:rect(956,20,38,38) symbol:@"square.and.arrow.down" active:NO action:^{ [self save:nil]; }];
    NSRect exportRect=rect(1004,20,132,38);
    box(exportRect,0x343847,8);
    icon(@"square.and.arrow.up",rect(1016,19,24,38),ink);
    text(@"Export",rect(1048,20,61,38),14);
    icon(@"chevron.down",rect(1105,20,18,38),subtle,10);
    [self hit:exportRect action:^{ [self exportMenu:nil]; }];
    box(rect(0,76,W,1),line);
    text(title,rect(24,87,230,43),19,ink,0,false,NSFontWeightSemibold);
    text(@"PATTERNS",rect(268,87,85,43),11,subtle,0,false,NSFontWeightBold);
    for (int i=0;i<(int)self.patterns.count;i++) {
        NSRect r = rect(350+i*43,93,37,31);
        box(r,i==pattern ? mint:panel,6);
        text(fmt(@"%02d",i+1),r,13,i==pattern?bg:subtle,1,true,NSFontWeightSemibold);
        [self hit:r action:^{ [self stop]; self->pattern=i; self->row=0; }];
    }
    [self button:rect(705,93,32,31) symbol:@"plus" active:NO action:^{ [self changePattern:0]; }];
    [self button:rect(744,93,32,31) symbol:@"plus.square.on.square" active:NO action:^{ [self changePattern:1]; }];
    [self button:rect(783,93,32,31) symbol:@"trash" active:NO action:^{ [self changePattern:-1]; }];
    int bytes = [self aramBytes];
    text(@"ARAM",rect(849,87,56,43),11,subtle,0,false,NSFontWeightBold);
    text([NSString stringWithFormat:@"%d B / 128 KiB",bytes],rect(900,87,232,43),13,ink,2,true);
}
- (void)grid {
    box(rect(24,144,702,482),panel,12);
    text(@"ROW",rect(24,146,58,48),10,subtle,1,false,NSFontWeightBold);
    for (int k=0;k<4;k++) {
        int x=82+160*k;
        NSMutableDictionary *inst = song[@"voices"][k];
        bool muted=[inst[@"mute"] boolValue];
        Color c=muted?dim:accent[k];
        if (voice==k) box(rect(x,147,160,48),c,6,0.09);
        text(fmt(@"%02d",k+1),rect(x+10,144,23,52),11,c,0,true,NSFontWeightBold);
        text(inst[@"name"],rect(x+34,144,90,52),13,c,0,false,NSFontWeightSemibold);
        [self hit:rect(x,144,160,52) action:^{ self->voice=k; }];
        NSRect mute = rect(x+126,158,24,24);
        box(mute,muted?0xff859e:line,5);
        text(@"M",mute,11,muted?bg:subtle,1,true,NSFontWeightBold);
        [self hit:mute action:^{
            [self beginEdit]; self->song[@"voices"][k][@"mute"]=@(!muted);
            if ([self aramBytes]>131072) {
                [self undoEdit:nil];
                [self->redoStack removeAllObjects];
                self->notice=@"Not enough ARAM to unmute";
            }
        }];
    }
    for (int i=0;i<16;i++) {
        int y=196+26*i;
        bool current=playing && playStep==pattern*16+i;
        if (i%4==0) box(rect(25,y,700,26),0x242732);
        if (current || (!playing && i==row)) box(rect(25,y,700,26),current?mint:accent[voice],0,0.09);
        if (current) box(rect(24,y,4,26),mint);
        text(fmt(@"%02d",i+1),rect(25,y,56,26),12,current?mint:i%4==0?ink:dim,1,true);
        for (int k=0;k<4;k++) {
            bool selected = !playing && row==i && voice==k;
            bool muted = [song[@"voices"][k][@"mute"] boolValue];
            int n = [song[@"patterns"][pattern][i][k] intValue];
            int x=82+k*160;
            NSRect cell=rect(x+3,y+1,154,24);
            Color c=accent[k];
            if (selected) box(cell,c,5);
            else if (n && !muted) box(rect(x+9,y+4,142,18),c,4,0.08);
            if (n==Tie) {
                Color fg=selected?bg:muted?dim:c;
                box(rect(x+19,y+12,21,2),fg,1,0.65);
                text(@"TIE",cell,12,fg,1,true,NSFontWeightSemibold);
            } else if (n) {
                box(rect(x+19,y+8,3+(n-24)*0.27,10),selected?bg:muted?dim:c,2,0.65);
                text(noteName(n),cell,14,selected?bg:muted?dim:c,1,true,NSFontWeightSemibold);
            } else text(@"·  ·  ·",cell,12,selected?bg:0x52596d,1,true);
            [self hit:cell action:^{ [self stop]; self->row=i; self->voice=k; }];
        }
    }
    for (int k=0;k<4;k++) box(rect(82+k*160,196,1,416),line);
}
- (void)piano {
    box(rect(24,640,702,84),panel,12);
    [self button:rect(38,649,25,26) symbol:@"minus" active:NO action:^{ self->octave=std::max(1,self->octave-1); }];
    text(fmt(@"Octave %d",octave),rect(63,649,86,26),13,ink,1,true);
    [self button:rect(149,649,25,26) symbol:@"plus" active:NO action:^{ self->octave=std::min(6,self->octave+1); }];
    for (int i=0;i<2;i++) {
        NSRect mode = i?rect(117,683,57,30):rect(38,683,76,30);
        box(mode,writeMode==i?(i?accent[3]:mint):line,6);
        text(i?@"Write":@"Audition",mode,13,writeMode==i?bg:subtle,1,false,NSFontWeightSemibold);
        [self hit:mode action:^{ self->writeMode=i; }];
    }
    int key = heldNote ?: (writeMode ? [[self notes][voice] intValue] : 0);
    NSString *keys = @"ZSXDCVGBHNJM";
    int white=0;
    for (bool black : {false,true}) {
        white=0;
        for (int i=0;i<12;i++) {
            bool accidental = i==1||i==3||i==6||i==8||i==10;
            int x=190+white*60;
            if (!accidental) white++;
            if (accidental!=black) continue;
            int n=12*(octave+1)+i;
            NSRect r=black?rect(x-21,651,40,35):rect(x,651,58,62);
            box(r,n==key?accent[voice]:black?0x252735:0xdfe3ec,5);
            text([keys substringWithRange:NSMakeRange(i,1)],rect(r.origin.x,NSMaxY(r)-22,r.size.width,20),
                 12,black&&n!=key?ink:bg,1,true,NSFontWeightBold);
            hits.push_back({r,nil,false,n});
        }
    }
    NSRect tie = rect(620,651,87,29), rest = rect(620,684,87,29);
    box(tie,line,6);
    text(@"T",rect(625,651,27,29),13,accent[voice],1,true,NSFontWeightBold);
    text(@"Tie",rect(657,651,45,29),13,ink);
    [self hit:tie action:^{ [self put:Tie]; }];
    box(rest,line,6);
    icon(@"delete.left",rect(625,684,27,29),subtle,14);
    text(@"Rest",rect(657,684,45,29),13,ink);
    [self hit:rest action:^{ [self put:0]; }];
}
- (void)slider:(NSString *)label key:(NSString *)key y:(int)y min:(int)lo max:(int)hi {
    NSMutableDictionary *inst = self.instrument;
    int v=[(inst[key] ?: modDefaults()[key]) intValue];
    if ([key isEqual:@"loopEnd"] && !v) v=hi;
    CGFloat f=(v-lo)/(CGFloat)std::max(1,hi-lo);
    if ([key isEqual:@"crush"]) f=1-f;
    Color c=accent[voice];
    text(label,rect(766,y,80,26),13,subtle);
    box(rect(850,y+11,186,4),0x383c4b,2);
    box(rect(850,y+11,186*f,4),c,2);
    box(rect(844+186*f,y+7,12,12),ink,6);
    NSString *value=fmt(@"%d",v);
    if ([key isEqual:@"attack"] || [key isEqual:@"decay"] || [key isEqual:@"release"])
        value=fmt(@"%d ms",(int)round(v/22.05));
    int fx=[inst[@"fx"] intValue];
    if ([key hasPrefix:@"tune_"]) value=[NSString stringWithFormat:@"%+.0f ct",1200*log2(v/4096.)];
    if ([key hasPrefix:@"pw_"]) value=fmt(@"%d%%",(int)round(v*100./256));
    if ([key isEqual:@"lfo_rate"]) value=[NSString stringWithFormat:@"%.2f Hz",v/100.];
    if ([key isEqual:@"f_attack"] || [key isEqual:@"f_decay"] || [key isEqual:@"f_release"])
        value=fmt(@"%d ms",(int)round(v/22.05));
    if ([key isEqual:@"drive"]) value=[NSString stringWithFormat:@"%.2f×",1+v/16.];
    if ([key isEqual:@"paramA"] && fx==1)
        value=fmt(@"%d ms",(int)round((allocationFor(inst)/2)*(v+1)/256./22.05));
    if ([key isEqual:@"paramA"] && fx>=3) value=[NSString stringWithFormat:@"%.2f Hz",(v+1)*22050./1048576];
    if ([key isEqual:@"wet"]) value=fmt(@"%d%%",(int)round(v*100./255));
    if ([key isEqual:@"hold"]) value=fmt(@"%d smp",v+1);
    if ([key isEqual:@"crush"]) value=fmt(@"%d bits",12-v);
    if ([key isEqual:@"gate"]) value=fmt(@"%d%%",v);
    if ([key isEqual:@"pan"]) value=v==128?@"C":fmt(v<128?@"L %d":@"R %d",abs(v-128));
    text(value,rect(1046,y,68,26),12,ink,2,true);
    hits.push_back({rect(850,y,186,26),^(CGFloat fraction){
        if ([key hasPrefix:@"loop"]) [self cutPreview];
        if (modDefaults()[key]) [self extendProject];
        else if (!self.instrument[key]) [self upgrade];
        if ([key isEqual:@"crush"]) fraction=1-fraction;
        self.instrument[key] = @((int)round(lo+(hi-lo)*fraction));
    },true});
}
- (NSArray *)waveNames { return @[@"Sine",@"Triangle",@"Saw",@"Pulse",@"Noise"]; }
- (void)wave:(NSString *)key label:(NSString *)label x:(int)x {
    NSMutableDictionary *inst=self.instrument;
    int shape=[inst[key] intValue];
    NSArray *names=self.waveNames;
    NSRect r=rect(x,232,168,87);
    Color c=accent[voice];
    box(r,inset,8);
    text(label,rect(x+12,241,58,18),10,subtle,0,false,NSFontWeightBold);
    text(names[shape],rect(x+54,239,80,22),13,ink,2);
    icon(@"chevron.down",rect(x+139,239,19,22),dim,10);
    NSBezierPath *curve=[NSBezierPath bezierPath];
    for (int i=0;i<=140;i++) {
        double t = fmod(i/70.,1.);
        NSString *pw=[key isEqual:@"a"] ? @"pw_a" : @"pw_b";
        double duty=[(inst[pw] ?: @128) intValue]/256.;
        double samples[]={sin(t*2*M_PI),1-4*fabs(t-0.5),2*t-1,t<duty?1.:-1.,
                          sin(i*573.8)*cos(i*1.1)};
        NSPoint pt=NSMakePoint(x+14+i,289-15*samples[shape]);
        if (i==0) [curve moveToPoint:pt]; else [curve lineToPoint:pt];
    }
    [color(c) setStroke]; curve.lineWidth=1.8; [curve stroke];
    [self hit:r action:^{
        NSMenu *menu=[NSMenu new];
        for (int i=0;i<5;++i) {
            NSMenuItem *item=[menu addItemWithTitle:names[i] action:@selector(selectWave:) keyEquivalent:@""];
            item.target=self; item.representedObject=key; item.tag=i;
            if (i==shape) item.state=NSControlStateValueOn;
        }
        [menu popUpMenuPositioningItem:nil atLocation:NSMakePoint(x*self.bounds.size.width/W,320*self.bounds.size.height/H) inView:self];
    }];
}
- (void)selectWave:(NSMenuItem *)sender {
    [self beginEdit];
    self.instrument[sender.representedObject]=@(sender.tag);
    [self refresh];
}
- (void)renameVoice {
    NSAlert *a = [NSAlert new];
    a.messageText = @"Rename voice";
    NSTextField *field = [[NSTextField alloc] initWithFrame:rect(0,0,250,25)];
    field.stringValue = self.instrument[@"name"];
    a.accessoryView=field;
    a.window.initialFirstResponder=field;
    [a addButtonWithTitle:@"Rename"];
    [a addButtonWithTitle:@"Cancel"];
    if ([a runModal] != NSAlertFirstButtonReturn) return;
    NSString *name = [field.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    if (!name.length || name.length>14 || [name rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location!=NSNotFound) {
        [self alert:@"Use a name between 1 and 14 characters."]; return;
    }
    [self beginEdit];
    self.instrument[@"name"]=name;
    [self refresh];
}
- (void)upgrade {
    if ([song[@"version"] intValue]>=2) return;
    song[@"version"]=@2;
    for (NSMutableDictionary *v in song[@"voices"]) [v addEntriesFromDictionary:fxDefaults()];
}
- (void)extendProject {
    [self upgrade];
    if ([song[@"version"] intValue]==3) return;
    for (NSMutableDictionary *v in song[@"voices"]) [v addEntriesFromDictionary:modDefaults()];
    song[@"version"]=@3;
}
- (void)toggle:(NSString *)label bit:(int)bit rect:(NSRect)r {
    bool on=([self.instrument[@"synth"] intValue]&bit)!=0;
    box(r,on?accent[voice]:line,6,on?0.2:1);
    text(label,r,13,on?accent[voice]:subtle,1);
    [self hit:r action:^{
        [self beginEdit]; [self extendProject];
        self.instrument[@"synth"]=@([self.instrument[@"synth"] intValue]^bit);
    }];
}
- (void)setChoice:(NSMenuItem *)sender {
    [self beginEdit]; [self extendProject];
    self.instrument[sender.representedObject]=@(sender.tag);
    [self refresh];
}
- (void)choice:(NSString *)label key:(NSString *)key names:(NSArray *)items y:(int)y {
    int selected=[self.instrument[key] intValue];
    NSRect r=rect(850,y,264,29);
    text(label,rect(766,y,82,29),13,subtle);
    box(r,inset,6);
    text(items[selected],rect(862,y,205,29),13,accent[voice]);
    icon(@"chevron.down",rect(1082,y,23,29),subtle,11);
    [self hit:r action:^{
        NSMenu *menu=[NSMenu new];
        for (int i=0;i<(int)items.count;i++) {
            NSMenuItem *item=[menu addItemWithTitle:items[i] action:@selector(setChoice:) keyEquivalent:@""];
            item.target=self; item.representedObject=key; item.tag=i;
            if (i==selected) item.state=NSControlStateValueOn;
        }
        [menu popUpMenuPositioningItem:nil atLocation:NSMakePoint(850*self.bounds.size.width/W,(y+29)*self.bounds.size.height/H) inView:self];
    }];
}
- (void)modulation {
    [self choice:@"Filter" key:@"filter_mode" names:@[@"Classic",@"Low-pass  12 dB",@"Band-pass  12 dB",
        @"High-pass  12 dB",@"Classic  24 dB",@"Low-pass  24 dB",@"Band-pass  24 dB",@"High-pass  24 dB"] y:236];
    [self slider:@"Base cutoff" key:@"filter" y:274 min:0 max:255];
    [self slider:@"Resonance" key:@"resonance" y:304 min:0 max:255];
    text(@"FILTER ENVELOPE",rect(766,340,340,20),11,subtle,0,false,NSFontWeightBold);
    [self slider:@"Attack" key:@"f_attack" y:365 min:0 max:4410];
    [self slider:@"Decay" key:@"f_decay" y:395 min:0 max:11025];
    [self slider:@"Sustain" key:@"f_sustain" y:425 min:0 max:2047];
    [self slider:@"Release" key:@"f_release" y:455 min:0 max:11025];
    [self slider:@"Amount" key:@"f_depth" y:485 min:-255 max:255];
    box(rect(766,522,348,1),line);
    text(@"LOW FREQUENCY OSCILLATOR",rect(766,533,345,20),11,subtle,0,false,NSFontWeightBold);
    [self choice:@"Target" key:@"lfo_target" names:@[@"Off",@"Pitch",@"Pulse width",@"Cutoff",@"Amplitude"] y:561];
    [self choice:@"Shape" key:@"lfo_wave" names:@[@"Sine",@"Triangle",@"Saw",@"Square"] y:598];
    [self slider:@"Rate" key:@"lfo_rate" y:637 min:0 max:2000];
    [self slider:@"Depth" key:@"lfo_depth" y:671 min:0 max:255];
}
- (void)trimSample {
    NSData *data=sampleData(self.instrument);
    NSUInteger start=[self.instrument[@"loopStart"] unsignedIntegerValue];
    NSUInteger end=[self.instrument[@"loopEnd"] unsignedIntegerValue] ?: data.length;
    if (start>=end || end>data.length) return;
    [self stop]; [self beginEdit]; [self extendProject];
    self.instrument[@"pcm"]=[[data subdataWithRange:NSMakeRange(start,end-start)] base64EncodedStringWithOptions:0];
    self.instrument[@"loopStart"]=self.instrument[@"loopEnd"]=@0;
    [self refresh];
}
- (void)sourcePage {
    NSData *pcm=sampleData(self.instrument);
    if (pcm.length) {
        [self sampleView:pcm];
        int end=[self.instrument[@"loopEnd"] intValue] ?: (int)pcm.length;
        int start=[self.instrument[@"loopStart"] intValue];
        text(@"LOOP REGION   /   SAMPLE FRAMES",rect(766,386,348,25),11,subtle,0,false,NSFontWeightBold);
        [self slider:@"Start" key:@"loopStart" y:425 min:0 max:end-1];
        [self slider:@"End" key:@"loopEnd" y:461 min:start+1 max:(int)pcm.length];
        NSRect crop=rect(766,515,348,32);
        box(crop,line,6); text(@"Trim to region",crop,13,ink,1);
        [self hit:crop action:^{ [self trimSample]; }];
        text(@"Loop plays the attack once, then repeats the region.",rect(766,565,348,25),12,subtle);
        text(@"Trim removes audio outside the markers. ⌘Z undoes it.",rect(766,591,348,25),12,subtle);
    } else {
        for (int i=0;i<2;i++) {
            int y=236+i*157;
            int shape=[self.instrument[i?@"b":@"a"] intValue];
            text(i?@"OSCILLATOR B":@"OSCILLATOR A",rect(766,y,170,22),11,subtle,0,false,NSFontWeightBold);
            text(self.waveNames[shape],rect(946,y,168,22),13,accent[voice],2);
            [self slider:@"Tune" key:i?@"tune_b":@"tune_a" y:y+30 min:2048 max:8192];
            [self slider:@"Gain" key:i?@"gain_b":@"gain_a" y:y+64 min:0 max:255];
            [self slider:@"Width" key:i?@"pw_b":@"pw_a" y:y+98 min:1 max:255];
            box(rect(766,y+140,348,1),line);
        }
        [self toggle:@"Ring mod" bit:1 rect:rect(766,558,169,30)];
        [self toggle:@"Hard sync" bit:2 rect:rect(945,558,169,30)];
        text(@"Choose waveforms and set the mix in Sound.",rect(766,604,348,24),12,subtle);
        text(@"Width affects pulse waves. Sync resets B on A’s cycle.",rect(766,630,348,24),12,subtle);
    }
}
- (void)saveInstrument:(id)sender {
    NSSavePanel *p=[NSSavePanel savePanel];
    p.nameFieldStringValue=[self.instrument[@"name"] stringByAppendingPathExtension:@"clovervoice"];
    if ([p runModal]!=NSModalResponseOK) return;
    NSError *error=nil;
    if (![json(self.instrument) writeToURL:p.URL options:NSDataWritingAtomic error:&error])
        [self alert:error.localizedDescription];
}
- (BOOL)installInstrument:(NSData *)data {
    id v=data ? mutableJSON(data) : nil;
    if (![v isKindOfClass:NSDictionary.class]) return NO;
    NSMutableDictionary *candidate=mutableJSON(json(song));
    NSMutableArray *voices=candidate[@"voices"];
    voices[voice]=v;
    int version=1;
    for (NSDictionary *patch in voices)
        version=std::max(version,patch[@"pw_a"]?3:patch[@"pcm"]?2:1);
    candidate[@"version"]=@(version);
    for (NSMutableDictionary *patch in voices) {
        if (version>=2 && !patch[@"pcm"]) [patch addEntriesFromDictionary:fxDefaults()];
        if (version>=3 && !patch[@"pw_a"]) [patch addEntriesFromDictionary:modDefaults()];
    }
    NSString *failure=nil;
    if (!compileProject(json(candidate),@"check",voice,&failure)) return NO;
    [self stop]; [self beginEdit]; song=candidate;
    [self refresh];
    return YES;
}
- (void)openInstrument:(id)sender {
    NSOpenPanel *p=[NSOpenPanel openPanel];
    p.allowedContentTypes=@[[UTType typeWithFilenameExtension:@"clovervoice"] ?: UTTypeData];
    if ([p runModal]!=NSModalResponseOK) return;
    NSNumber *size=nil;
    [p.URL getResourceValue:&size forKey:NSURLFileSizeKey error:nullptr];
    if (!size || size.longLongValue>262144 || ![self installInstrument:[NSData dataWithContentsOfURL:p.URL]])
        [self alert:@"The instrument is invalid or exceeds this song’s ARAM budget."];
}
- (void)loadSample:(NSData *)data {
    if (!data.length) { [self alert:@"Cannot read the sample."]; return; }
    NSString *failure=nil;
    NSString *take=nil;
    if (data.length>=8 && !memcmp(data.bytes,"FURYFS1",8)) {
        take=chooseRecording(data,&failure);
        if (!take) {
            if (failure) [self alert:failure];
            return;
        }
    }
    NSData *pcm=compileProject(data,@"pcm",0,&failure,take);
    if (!pcm.length) { [self alert:failure]; return; }
    if ([self aramBytes]-sampleData(self.instrument).length+pcm.length > 131072) {
        [self alert:@"This sample would exceed 128 KiB of ARAM. Try a shorter clip."]; return;
    }
    [self stop];
    [self beginEdit];
    [self upgrade];
    self.instrument[@"pcm"]=[pcm base64EncodedStringWithOptions:0];
    self.instrument[@"loop"]=@NO;
    if (self.instrument[@"loopStart"]) self.instrument[@"loopStart"]=self.instrument[@"loopEnd"]=@0;
    pageIndex=2;
    notice=@"Sample loaded · Z plays C4 at octave 4";
    [self refresh];
}
- (void)demoSample:(id)sender {
    [self loadSample:[NSData dataWithContentsOfURL:resource(@"pluck.wav")]];
}
- (void)importSample:(id)sender {
    NSOpenPanel *p=[NSOpenPanel openPanel];
    p.allowedContentTypes=@[UTTypeWAV,UTTypeAIFF,[UTType typeWithFilenameExtension:@"f32"] ?: UTTypeData];
    if ([p runModal]!=NSModalResponseOK) return;
    NSNumber *size=nil;
    [p.URL getResourceValue:&size forKey:NSURLFileSizeKey error:nullptr];
    if (!size || size.longLongValue>64*1024*1024) { [self alert:@"Choose a WAV, AIFF or CloverSampler disk up to 64 MiB."]; return; }
    [self loadSample:[NSData dataWithContentsOfURL:p.URL]];
}
- (void)chooseEffect:(NSMenuItem *)item {
    int old=[self.instrument[@"fx"] intValue];
    int fx=(int)item.tag;
    if (fx==old) return;
    if ([self aramBytes]+workspace(fx)-allocationFor(self.instrument)>131072) {
        [self alert:@"This effect needs another 8 KiB of free ARAM."]; return;
    }
    [self beginEdit];
    [self upgrade];
    self.instrument[@"fx"]=@(fx);
    if (self.instrument[@"fx_words"]) self.instrument[@"fx_words"]=@0;
    self.instrument[@"paramA"]=@(fx>=3?32:128);
    self.instrument[@"paramB"]=@128;
    self.instrument[@"extra"]=@64;
    self.instrument[@"wet"]=@(fx==4?128:90);
    [self refresh];
}
- (void)effects {
    Color c=accent[voice];
    text(@"DISTORTION",rect(766,236,170,22),11,subtle,0,false,NSFontWeightBold);
    [self slider:@"Drive" key:@"drive" y:265 min:0 max:64];
    [self toggle:@"Soft saturation" bit:4 rect:rect(766,302,348,30)];
    box(rect(766,350,348,1),line);
    text(@"BITCRUSHER",rect(766,360,320,22),11,subtle,0,false,NSFontWeightBold);
    [self slider:@"Bit depth" key:@"crush" y:388 min:0 max:11];
    [self slider:@"Hold" key:@"hold" y:420 min:0 max:255];
    box(rect(766,458,348,1),line);
    NSArray *names=@[@"Bypass",@"Delay",@"Reverb",@"Chorus",@"Phaser"];
    int fx=[self.instrument[@"fx"] intValue];
    text(@"VOICE FX",rect(766,474,90,32),11,subtle,0,false,NSFontWeightBold);
    NSRect r=rect(850,474,264,32);
    box(r,inset,7);
    text(names[fx],rect(863,474,155,32),14,c,0,false,NSFontWeightSemibold);
    icon(@"chevron.down",rect(1082,474,23,32),subtle,11);
    [self hit:r action:^{
        NSMenu *menu=[NSMenu new];
        for (int i=0;i<5;i++) {
            NSMenuItem *item=[menu addItemWithTitle:names[i] action:@selector(chooseEffect:) keyEquivalent:@""];
            item.target=self; item.tag=i;
            if (fx==i) item.state=NSControlStateValueOn;
        }
        [menu popUpMenuPositioningItem:nil atLocation:NSMakePoint(850*self.bounds.size.width/W,506*self.bounds.size.height/H) inView:self];
    }];
    if (fx) {
        [self slider:fx==1?@"Time":fx==2?@"Size":@"Rate" key:@"paramA" y:520 min:0 max:255];
        [self slider:fx==1?@"Feedback":fx==2?@"Decay":@"Depth" key:@"paramB" y:554 min:0 max:255];
        int y=588;
        if (fx==2 || fx==4) {
            [self slider:fx==2?@"Damping":@"Feedback" key:@"extra" y:y min:0 max:255];
            y+=34;
        }
        [self slider:@"Wet mix" key:@"wet" y:y min:0 max:255];
    }
    if (fx==1 || fx==3) {
        text(@"Buffer",rect(766,627,80,30),13,subtle);
        for (int i=0;i<4;i++) {
            int size=4096<<i;
            NSRect r=rect(850+67*i,627,63,30);
            bool on=allocationFor(self.instrument)==size;
            box(r,on?c:line,6,on?0.2:1);
            text(fmt(@"%d KiB",size/1024),r,11,on?c:ink,1);
            [self hit:r action:^{
                if ([self aramBytes]-allocationFor(self.instrument)+size>131072) {
                    [self alert:@"Insufficient ARAM for this buffer."]; return;
                }
                [self beginEdit]; [self extendProject];
                self.instrument[@"fx_words"]=@(size/2);
            }];
        }
    }
    text(!fx?@"Choose an effect for this voice.":workspace(fx)?fmt(@"%d bytes of ARAM reserved for this voice.",allocationFor(self.instrument)):@"Phaser uses no ARAM.",
         rect(766,673,350,24),12,subtle);
}
- (void)sampleView:(NSData *)pcm {
    box(rect(766,232,348,87),inset,8);
    text(fmt(@"PCM   ·   %d ms",(int)round(pcm.length/22.05)),rect(778,236,158,24),12,ink);
    text(@"C4 = original pitch",rect(924,236,178,24),12,subtle,2);
    auto *p=(const int8_t *)pcm.bytes;
    for (unsigned i=0;i<320;i++) {
        int lo=0,hi=0;
        for (NSUInteger j=i*pcm.length/320;j<(i+1)*pcm.length/320;j++) {
            lo=std::min(lo,int(p[j])); hi=std::max(hi,int(p[j]));
        }
        box(rect(780+i,286-hi/6.,1,1+(hi-lo)/6.),accent[voice]);
    }
    int start=[self.instrument[@"loopStart"] intValue];
    int end=[self.instrument[@"loopEnd"] intValue] ?: (int)pcm.length;
    for (int boundary : {start,end})
        box(rect(780+320.*boundary/pcm.length,262,2,48),ink);
    for (int i=0;i<2;i++) {
        NSRect r=rect(766+178*i,329,170,26);
        box(r,line,6);
        text(i?@"Back to synth":[self.instrument[@"loop"] boolValue]?@"Loop on":@"Loop off",r,13,ink,1);
        [self hit:r action:^{
            [self stop]; [self beginEdit];
            if (i) {
                self.instrument[@"pcm"]=@"";
                if (self.instrument[@"loopStart"]) self.instrument[@"loopStart"]=self.instrument[@"loopEnd"]=@0;
            }
            self.instrument[@"loop"]=@(!i && ![self.instrument[@"loop"] boolValue]);
        }];
    }
}
- (void)inspector {
    Color c=accent[voice];
    box(rect(744,144,392,580),panel,12);
    box(rect(766,160,6,22),c,3);
    text(self.instrument[@"name"],rect(782,151,170,38),18,ink,0,false,NSFontWeightSemibold);
    icon(@"pencil",rect(952,151,24,38),subtle,13);
    [self hit:rect(782,151,194,38) action:^{ [self renameVoice]; }];
    NSRect load=rect(990,157,124,26);
    box(load,line,6);
    text(@"Load sample…",load,12,ink,1);
    [self hit:load action:^{ [self importSample:nil]; }];
    NSArray *tabs=@[@"Sound",@"Effects",@"Source",@"Filter & Mod"];
    for (int i=0;i<4;i++) {
        NSRect r=rect(766+i*82,193,i==3?102:78,28);
        bool active=i==pageIndex;
        box(r,active?c:line,6,active?0.17:1);
        text(tabs[i],r,13,active?c:ink,1,false,NSFontWeightMedium);
        [self hit:r action:^{ self->pageIndex=i; }];
    }
    if (pageIndex==1) { [self effects]; return; }
    if (pageIndex==2) { [self sourcePage]; return; }
    if (pageIndex==3) { [self modulation]; return; }
    NSData *pcm=sampleData(self.instrument);
    if (pcm.length) {
        NSRect source=rect(766,232,348,87);
        box(source,inset,8);
        text(@"SAMPLE",rect(780,243,110,22),11,subtle,0,false,NSFontWeightBold);
        text([self.instrument[@"loop"] boolValue]?@"Looping":@"One shot",rect(780,266,160,32),17,c);
        text(fmt(@"%d frames",(int)pcm.length),rect(940,243,160,22),12,subtle,2,true);
        text(@"Edit in Source →",rect(940,266,160,32),13,ink,2);
        [self hit:source action:^{ self->pageIndex=2; }];
    } else {
        [self wave:@"a" label:@"OSC A" x:766];
        [self wave:@"b" label:@"OSC B" x:946];
        [self slider:@"Mix B" key:@"mix" y:329 min:0 max:255];
    }
    [self slider:@"Pan" key:@"pan" y:360 min:0 max:255];
    box(rect(766,395,348,1),line);
    text(@"AMPLITUDE",rect(766,403,206,25),11,subtle,0,false,NSFontWeightBold);
    NSMutableDictionary *inst=self.instrument;
    CGFloat a=8+[inst[@"attack"] intValue]*64./4410;
    CGFloat d=12+[inst[@"decay"] intValue]*86./11025;
    CGFloat s=[inst[@"sustain"] intValue]*44./2047;
    CGFloat r=8+[inst[@"release"] intValue]*98./11025;
    box(rect(766,435,348,68),inset,7);
    for (int i=0;i<9;++i) box(rect(780+i*40,442,1,54),line,0,0.6);
    NSBezierPath *curve=[NSBezierPath bezierPath];
    [curve moveToPoint:NSMakePoint(780,491)];
    [curve lineToPoint:NSMakePoint(780+a,447)];
    [curve lineToPoint:NSMakePoint(780+a+d,491-s)];
    [curve lineToPoint:NSMakePoint(1100-r,491-s)];
    [curve lineToPoint:NSMakePoint(1100,491)];
    [color(c,0.13) setFill]; [curve fill]; [color(c) setStroke]; curve.lineWidth=2; [curve stroke];
    [self slider:@"Attack" key:@"attack" y:510 min:0 max:4410];
    [self slider:@"Decay" key:@"decay" y:541 min:0 max:11025];
    [self slider:@"Sustain" key:@"sustain" y:572 min:0 max:2047];
    [self slider:@"Release" key:@"release" y:603 min:0 max:11025];
    box(rect(766,639,348,1),line);
    [self slider:@"Gate" key:@"gate" y:648 min:5 max:100];
    text(@"Gate sets how long a note holds on its final row.",rect(766,679,350,23),12,subtle);
}
- (void)drawRect:(NSRect)dirty {
    hits.clear();
    [NSGraphicsContext saveGraphicsState];
    NSAffineTransform *transform=[NSAffineTransform transform];
    [transform scaleXBy:self.bounds.size.width/W yBy:self.bounds.size.height/H];
    [transform concat];
    box(rect(0,0,W,H),bg);
    [self header]; [self grid]; [self piano]; [self inspector];
    box(rect(26,742,7,7),busy?accent[2]:mint,4);
    text(heldNote ? [@"Playing  " stringByAppendingString:noteName(heldNote)] : (busy ?: notice),rect(41,731,240,28),12,subtle);
    text(@"Arrows   Move    ·    Tab   Audition / Write    ·    T   Tie    ·    Delete   Rest    ·    Space   Play / Stop",
         rect(298,731,632,28),12,subtle,1);
    text(@"22,050 Hz    /    Stereo",rect(929,731,204,28),11,subtle,2,true);
    [NSGraphicsContext restoreGraphicsState];
}
- (int)smoke {
    offline=true;
    NSBitmapImageRep *rep=[self bitmapImageRepForCachingDisplayInRect:self.bounds];
    [self cacheDisplayInRect:self.bounds toBitmapImageRep:rep];
    NSData *png=[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    if (![png writeToFile:@"CloverTracker.png" atomically:YES]) return 1;
    NSData *original=json(song);
    auto click = ^(CGFloat x,CGFloat y) {
        [self cacheDisplayInRect:self.bounds toBitmapImageRep:rep];
        NSPoint p = [self convertPoint:NSMakePoint(x,y) toView:nil];
        NSEvent *e = [NSEvent mouseEventWithType:NSEventTypeLeftMouseDown location:p modifierFlags:0
                                      timestamp:0 windowNumber:self.window.windowNumber context:nil
                                    eventNumber:1 clickCount:1 pressure:1];
        [self mouseDown:e];
        [self mouseUp:e];
        [self cacheDisplayInRect:self.bounds toBitmapImageRep:rep];
    };
    click(293,38);
    if (!patternOnly) return 8;
    click(291,38);
    click(344,263);
    if (patternOnly || row!=2 || voice!=1) return 9;
    click(269,702);
    if (row!=2 || heldNote || undoStack.count || ![original isEqual:json(song)]) return 14;
    auto key = ^(NSEventType type, NSString *s, unsigned short code) {
        return [NSEvent keyEventWithType:type location:NSZeroPoint modifierFlags:0 timestamp:0
            windowNumber:self.window.windowNumber context:nil characters:s charactersIgnoringModifiers:s
            isARepeat:NO keyCode:code];
    };
    [self keyDown:key(NSEventTypeKeyDown,@"n",3)];
    AVAudioPCMBuffer *pcm=[[AVAudioPCMBuffer alloc] initWithPCMFormat:previewFormat frameCapacity:256];
    NSError *audioError=nil;
    if ([previewEngine renderOffline:256 toBuffer:pcm error:&audioError] != AVAudioEngineManualRenderingStatusSuccess) {
        NSLog(@"Preview render failed %@",audioError);
        return 20;
    }
    float peak=0;
    for (unsigned i=0;i<pcm.frameLength;i++) peak=std::max(peak,std::abs(pcm.floatChannelData[0][i]));
    if (!peak || synth.reg(fm::V0_FREQ_A)!=7040) return 15;
    [self releaseSource:3];
    if (heldNote!=69) return 16;
    click(943,342);
    [self previewBuffer];
    if (!heldNote || synth.reg(fm::V0_MIX)!=128) return 17;
    [self keyUp:key(NSEventTypeKeyUp,@"n",3)];
    for (int i=0;i<44;i++) [self previewBuffer];
    if (heldNote || synth.voices[0].stage) return 18;
    [self undoEdit:nil];
    click(145,695);
    click(269,702);
    if (row!=3 || [song[@"patterns"][0][2][1] intValue]!=62) return 2;
    [self keyDown:key(NSEventTypeKeyDown,@"t",17)];
    click(665,665);
    if (row!=5 || [song[@"patterns"][0][3][1] intValue]!=Tie ||
        [song[@"patterns"][0][4][1] intValue]!=Tie) return 30;
    int tiedBytes=[self aramBytes];
    click(665,698);
    if (row!=6 || [song[@"patterns"][0][5][1] intValue]!=0 ||
        [self aramBytes] > tiedBytes) return 31;
    for (int i=0;i<3;i++) [self undoEdit:nil];
    [self undoEdit:nil];
    if (![original isEqual:json(song)]) return 3;
    click(943,342);
    if ([self.instrument[@"mix"] intValue]!=128) {NSLog(@"mix %@", self.instrument[@"mix"]);return 10;}
    [self undoEdit:nil];
    click(219,170);
    if (![song[@"voices"][0][@"mute"] boolValue]) return 11;
    [self undoEdit:nil];
    voice=0;
    [self changePattern:1]; [self put:53];
    if (self.patterns.count!=5 || [song[@"patterns"][0][1][0] intValue]!=0) return 4;
    [self changePattern:-1];
    if (![original isEqual:json(song)]) return 5;
    NSString *failure=nil;
    NSURL *copy = [[NSURL fileURLWithPath:NSTemporaryDirectory()] URLByAppendingPathComponent:NSUUID.UUID.UUIDString];
    if (![self saveTo:copy]) return 12;
    NSData *readback = [NSData dataWithContentsOfURL:copy];
    [NSFileManager.defaultManager removeItemAtURL:copy error:nullptr];
    if (![readback isEqual:original] || !compileProject(readback,@"check",0,&failure)) return 13;
    NSData *disk=compileProject(original,@"editor",0,&failure);
    if (!disk || ![mutableJSON(compileProject(disk,@"import",0,&failure)) isEqual:song]) return 19;
    NSData *wav=compileProject(original,@"wav",0,&failure);
    if (!wav) { NSLog(@"%@",failure); return 6; }
    title=@"Moonrise";
    click(54,697);
    // Exercise both transports with a muted backing track and offline live audio.
    for (bool single : {false,true}) {
        patternOnly=single;
        NSData *track=wav;
        if (single) {
            NSMutableDictionary *clip=[song mutableCopy];
            clip[@"patterns"]=@[self.patterns[pattern]];
            track=compileProject(json(clip),@"wav",0,&failure);
            if (!track) return 38;
        }
        AVAudioPlayer *backing=[[AVAudioPlayer alloc] initWithData:track error:nullptr];
        double seconds=single?2:8;
        if (backing.duration<=seconds || backing.duration>=seconds+1) return 7;
        backing.volume=0;
        player=backing;
        player.numberOfLoops=-1;
        player.currentTime=0.5;
        playing=true;
        playStep=pattern*16+3;
        int token=generation, step=playStep, cursor=row;
        NSUInteger edits=undoStack.count;
        // Headless builders may lack an audio device. Still check transport state.
        BOOL running=[player play];
        [self keyDown:key(NSEventTypeKeyDown,@"n",3)];
        if (heldNote!=69 || !playing || player!=backing || playStep!=step) return 35;
        [self keyUp:key(NSEventTypeKeyUp,@"n",3)];
        click(269,702);
        if (heldNote || !playing || player!=backing || generation!=token || playStep!=step ||
            row!=cursor || undoStack.count!=edits || ![original isEqual:json(song)]) return 36;
        if (running && (!player.isPlaying || player.currentTime<0.4)) return 37;
        if (!running) NSLog(@"No audio device for backing track, checked offline state only");
        click(145,695); // Write still stops the rendered track and records the note.
        click(269,702);
        if (playing || player || undoStack.count!=edits+1 || row!=(cursor+1)%16) return 39;
        [self undoEdit:nil];
        click(54,697);
        [self stop];
    }
    patternOnly=false;
    click(980,207); // Source
    click(943,313);
    if ([self.instrument[@"gain_a"] intValue]!=128) return 32;
    [self undoEdit:nil];
    [self demoSample:nil];
    if (sampleData(self.instrument).length!=4410 || pageIndex!=2) return 21;
    click(804,207); // Sound links to the sample editor.
    click(1050,280);
    if (pageIndex!=2) return 33;
    click(811,342);
    [self press:60 source:4];
    if (synth.reg(fm::V0_RATE)!=4096 || synth.reg(fm::V0_GATE)!=28 || !synth.voices[0].position) return 22;
    [self cacheDisplayInRect:self.bounds toBitmapImageRep:rep];
    [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@"Sampler.png" atomically:YES];
    click(1060,207); // Filter & Mod
    click(943,284);
    click(972,315);
    [self previewBuffer];
    if (synth.reg(fm::V0_FILTER)!=(128 | (167<<8))) return 34;
    click(886,207); // Effects
    click(943,276);
    click(972,315);
    NSMenuItem *fx=[NSMenuItem new];
    fx.tag=2;
    [self chooseEffect:fx];
    [self previewBuffer];
    if (synth.reg(fm::V0_FX)!=2 || synth.reg(fm::V0_FILTER)!=(128 | (167<<8)) ||
        synth.reg(fm::V0_DRIVE)!=32 || !(synth.controls[0][fm::X_SYNTH]&4) || !heldNote) return 23;
    [self cacheDisplayInRect:self.bounds toBitmapImageRep:rep];
    [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@"Effects.png" atomically:YES];
    [self stop];
    click(982,207);
    click(880,435);
    click(990,471);
    if ([self.instrument[@"loopStart"] intValue]<=0 || [self.instrument[@"loopEnd"] intValue]>=4410) return 25;
    click(850,535);
    if (sampleData(self.instrument).length>=4410) return 26;
    click(1076,207);
    click(980,496);
    [self press:60 source:4];
    if (!synth.controls[0][fm::X_F_DEPTH] || [song[@"version"] intValue]!=3) return 27;
    [self cacheDisplayInRect:self.bounds toBitmapImageRep:rep];
    [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@"Modulation.png" atomically:YES];
    [self stop];
    if (![self installInstrument:json(self.instrument)]) return 28;
    NSData *enhanced=compileProject(json(song),@"editor",0,&failure);
    if (!enhanced || ![mutableJSON(compileProject(enhanced,@"import",0,&failure)) isEqual:song]) return 24;
    return 0;
}
@end

#include "Workbench.inc"

@interface Studio : NSObject <NSApplicationDelegate>
@property(strong) NSWindow *window;
@property(strong) Tracker *tracker;
@property(strong) Workbench *tools;
@end
@implementation Studio
- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    NSRect bounds=rect(0,0,W,H);
    self.window = [[NSWindow alloc] initWithContentRect:bounds styleMask:NSWindowStyleMaskTitled|
                  NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable|NSWindowStyleMaskResizable
                  backing:NSBackingStoreBuffered defer:NO];
    self.window.title=@"FuryStudio  —  CloverTracker";
    self.window.releasedWhenClosed=NO;
    self.window.contentAspectRatio=NSMakeSize(W,H);
    self.window.contentMinSize=NSMakeSize(W*0.78,H*0.78);
    self.tracker=[[Tracker alloc] initWithFrame:bounds];
    self.window.contentView=self.tracker;
    self.window.delegate=self.tracker;
    NSMenu *menu=[NSMenu new];
    NSMenu *(^submenu)(NSString *)=^NSMenu *(NSString *name){
        NSMenu *m=[[NSMenu alloc] initWithTitle:name];
        [menu addItemWithTitle:name action:NULL keyEquivalent:@""].submenu=m;
        return m;
    };
    NSMenu *app=submenu(@"FuryStudio");
    [app addItemWithTitle:@"About FuryStudio" action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
    [app addItemWithTitle:@"Quit FuryStudio" action:@selector(terminate:) keyEquivalent:@"q"];
    NSMenu *file=submenu(@"File");
    [file addItemWithTitle:@"New" action:@selector(newSong:) keyEquivalent:@"n"];
    [file addItemWithTitle:@"Open…" action:@selector(openSong:) keyEquivalent:@"o"];
    [file addItemWithTitle:@"Load Pluck Sample" action:@selector(demoSample:) keyEquivalent:@""];
    [file addItemWithTitle:@"Load Sample…" action:@selector(importSample:) keyEquivalent:@"i"];
    [file addItemWithTitle:@"Open Firefly Demo" action:@selector(firefly:) keyEquivalent:@""];
    [file addItemWithTitle:@"Open Undertow Sampler Demo" action:@selector(undertow:) keyEquivalent:@""];
    [file addItemWithTitle:@"Open Moonrise Demo" action:@selector(demo:) keyEquivalent:@""];
    [file addItem:NSMenuItem.separatorItem];
    [file addItemWithTitle:@"Save" action:@selector(save:) keyEquivalent:@"s"];
    [file addItemWithTitle:@"Save As…" action:@selector(saveAs:) keyEquivalent:@"S"];
    [file addItemWithTitle:@"Export…" action:@selector(exportMenu:) keyEquivalent:@"e"];
    [file addItemWithTitle:@"Close" action:@selector(performClose:) keyEquivalent:@"w"];
    NSMenu *edit=submenu(@"Edit");
    [edit addItemWithTitle:@"Undo" action:@selector(undoEdit:) keyEquivalent:@"z"];
    [edit addItemWithTitle:@"Redo" action:@selector(redoEdit:) keyEquivalent:@"Z"];
    [edit addItem:NSMenuItem.separatorItem];
    [edit addItemWithTitle:@"Cut" action:@selector(cut:) keyEquivalent:@"x"];
    [edit addItemWithTitle:@"Copy" action:@selector(copy:) keyEquivalent:@"c"];
    [edit addItemWithTitle:@"Paste" action:@selector(paste:) keyEquivalent:@"v"];
    [edit addItemWithTitle:@"Select All" action:@selector(selectAll:) keyEquivalent:@"a"];
    NSMenu *library=submenu(@"Instrument");
    [library addItemWithTitle:@"Load Instrument…" action:@selector(openInstrument:) keyEquivalent:@""];
    [library addItemWithTitle:@"Save Instrument…" action:@selector(saveInstrument:) keyEquivalent:@""];
    NSMenu *tools=submenu(@"Tools");
    NSArray *names=@[@"Palette",@"Sprites & Animation",@"Tile Maps",@"Combiner",@"PCM Editor",
                     @"Disk",@"CPU & Memory",@"Budget & Profiler",@"PrismPaint",@"CloverTracker"];
    for (int i=0;i<names.count;i++) {
        NSMenuItem *item=[tools addItemWithTitle:names[i] action:@selector(showTool:) keyEquivalent:fmt(@"%d",i==8?0:i==9?9:i+1)];
        item.target=self;
        item.tag=i;
    }
    NSApp.mainMenu=menu;
    [self.window center];
    [self.window makeKeyAndOrderFront:nil];
    [self.window makeFirstResponder:self.tracker];
    [NSTimer scheduledTimerWithTimeInterval:1./30 target:self.tracker selector:@selector(tick:) userInfo:nil repeats:YES];
    [NSApp activateIgnoringOtherApps:YES];
}
- (void)showTool:(NSMenuItem *)sender {
    if (sender.tag==9) { [self.window makeKeyAndOrderFront:nil]; return; }
    if (!self.tools) self.tools=[Workbench new];
    [self.tools show:sender.tag];
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender { return YES; }
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)sender {
    if (self.tools && ![self.tools confirmQuit]) {
        [self.tools.window makeKeyAndOrderFront:nil];
        return NSTerminateCancel;
    }
    return (!self.window.visible && !self.window.miniaturized) || [self.tracker confirmClose] ? NSTerminateNow:NSTerminateCancel;
}
@end

int main() {
    @autoreleasepool {
        NSApplication *app=NSApplication.sharedApplication;
        app.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
        if ([NSProcessInfo.processInfo.arguments containsObject:@"--smoke"]) {
            NSWindow *window=[[NSWindow alloc] initWithContentRect:rect(0,0,W,H)
                          styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
            Tracker *tracker=[[Tracker alloc] initWithFrame:window.contentView.bounds];
            window.contentView=tracker;
            int status=[tracker smoke];
            if (status) return status;
            Workbench *tools=[Workbench new];
            tools.testing=YES;
            NSDate *until=[NSDate dateWithTimeIntervalSinceNow:45];
            while (!tools.testResult && until.timeIntervalSinceNow>0)
                [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
            if (![tools.testResult isEqual:@"ok"]) {
                NSLog(@"Tool tests failed: %@",tools.testResult); return 90;
            }
            return 0;
        }
        NSImage *badge=[NSImage imageWithSize:NSMakeSize(256,256) flipped:YES drawingHandler:^BOOL(NSRect){
            box(rect(12,12,232,232),bg,53);
            for(int k=0;k<4;k++) {
                int x=45+86*(k%2),y=45+86*(k/2);
                [color(accent[k]) setFill];
                [[NSBezierPath bezierPathWithOvalInRect:rect(x,y,80,80)] fill];
                box(rect(x+(1-k%2)*40,y+(1-k/2)*40,40,40),accent[k]);
            }
            return YES;
        }];
        app.applicationIconImage=badge;
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        __attribute__((objc_precise_lifetime)) Studio *host=[Studio new];
        app.delegate=host;
        [app run];
    }
}
