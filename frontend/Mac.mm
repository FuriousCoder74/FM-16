#include "debug.hpp"
#include "setup.hpp"
#include "empty_disk.hpp"
#import <AVFoundation/AVFoundation.h>
#import <AppKit/AppKit.h>
#import <GameController/GameController.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <map>
#include <memory>
#include <sstream>
using namespace fm;
#include "Sampler.h"
#include "FuryLink.h"
#ifdef FM16_LAUNCH_PREVIEW
static NSString *const appName = @"FM-16 Preview";
#else
static NSString *const appName = @"FM-16";
#endif
static constexpr Word firstFunctionKey = 314;
static NSString *resource(NSString *name) {
    return [NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:name];
}

@interface DisplayView : NSView {
  @public
    std::unique_ptr<Machine> machine;
    std::map<unsigned, Word> held;
    std::vector<uint32_t> pixels;
    Word buttons, pad[2], published[2];
    bool secondKeypad;
    NSTrackingArea *tracking;
    NSCursor *transparentCursor;
    bool automaticCursor;
    int pointerX, pointerY;
}
- (void)releaseKeys;
@end
@implementation DisplayView
- (BOOL)acceptsFirstResponder {
    return YES;
}
- (BOOL)isFlipped {
    return YES;
}
- (void)drawRect:(NSRect)dirty {
    pixels.resize(640 * 400);
    for (unsigned i = 0; i < pixels.size(); i++) {
        unsigned p = machine->video.frame[i];
        pixels[i] = 0xff000000 | ((p >> 11) * 255 / 31 << 16) | (((p >> 5) & 63) * 255 / 63 << 8) |
                    (p & 31) * 255 / 31;
    }
    auto space = CGColorSpaceCreateDeviceRGB();
    auto ctx = CGBitmapContextCreate(pixels.data(), 640, 400, 8, 2560, space,
                                     kCGImageAlphaNoneSkipFirst | kCGBitmapByteOrder32Host);
    auto image = CGBitmapContextCreateImage(ctx);
    auto target = NSGraphicsContext.currentContext.CGContext;
    CGContextSetInterpolationQuality(target, kCGInterpolationNone);
    CGContextTranslateCTM(target, 0, self.bounds.size.height);
    CGContextScaleCTM(target, 1, -1);
    CGContextDrawImage(target, NSRectToCGRect(self.bounds), image);
    CGImageRelease(image);
    CGContextRelease(ctx);
    CGColorSpaceRelease(space);
}
// A cursor rectangle leaves the title bar, menus and other applications alone.
- (void)resetCursorRects {
    [super resetCursorRects];
    if (!automaticCursor || !self.window.isKeyWindow)
        return;
    if (!transparentCursor) {
        NSImage *blank = [[NSImage alloc] initWithSize:NSMakeSize(16, 16)];
        [blank lockFocus];
        NSRectFillUsingOperation(NSMakeRect(0, 0, 16, 16), NSCompositingOperationClear);
        [blank unlockFocus];
        transparentCursor = [[NSCursor alloc] initWithImage:blank hotSpot:NSZeroPoint];
    }
    [self addCursorRect:self.bounds cursor:transparentCursor];
}
- (void)refreshCursor {
    bool automatic = machine->reg(CURSOR) == 1;
    if (automaticCursor != automatic) {
        automaticCursor = automatic;
        [self.window invalidateCursorRectsForView:self];
    }
}
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if (tracking)
        [self removeTrackingArea:tracking];
    tracking = [[NSTrackingArea alloc]
        initWithRect:NSZeroRect
             options:NSTrackingMouseMoved | NSTrackingMouseEnteredAndExited |
                     NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect
               owner:self
            userInfo:nil];
    [self addTrackingArea:tracking];
}
// NSView is flipped. Map points to physical Prism pixels once, regardless
// of Retina scale, then send relative motion through the normal input queue.
- (void)pointAt:(NSPoint)p {
    NSRect bounds = self.bounds;
    if (NSIsEmptyRect(bounds))
        return;
    int x = std::clamp(int(floor((p.x - NSMinX(bounds)) * 640 / NSWidth(bounds))), 0, 639);
    int y = std::clamp(int(floor((p.y - NSMinY(bounds)) * 400 / NSHeight(bounds))), 0, 399);
    machine->schedule({Input::Motion, machine->ticks, x - pointerX, y - pointerY, buttons});
    // Multiple AppKit events can arrive before the next emulated tick.
    pointerX = x;
    pointerY = y;
}
- (void)syncPointer {
    if (!machine || !self.window.isKeyWindow)
        return;
    NSPoint p = [self convertPoint:self.window.mouseLocationOutsideOfEventStream fromView:nil];
    if (NSPointInRect(p, self.bounds))
        [self pointAt:p];
}
- (void)motion:(NSEvent *)e {
    [self pointAt:[self convertPoint:e.locationInWindow fromView:nil]];
}
- (void)mouseEntered:(NSEvent *)e {
    [self motion:e];
}
- (void)mouseMoved:(NSEvent *)e {
    [self motion:e];
}
- (void)mouseDragged:(NSEvent *)e {
    [self motion:e];
}
- (void)rightMouseDragged:(NSEvent *)e {
    [self motion:e];
}
- (void)otherMouseDragged:(NSEvent *)e {
    [self motion:e];
}
- (void)mouseDown:(NSEvent *)e {
    buttons |= 1;
    [self motion:e];
}
- (void)mouseUp:(NSEvent *)e {
    buttons &= ~1;
    [self motion:e];
}
- (void)rightMouseDown:(NSEvent *)e {
    buttons |= 2;
    [self motion:e];
}
- (void)rightMouseUp:(NSEvent *)e {
    buttons &= ~2;
    [self motion:e];
}
- (void)otherMouseDown:(NSEvent *)e {
    buttons |= 4;
    [self motion:e];
}
- (void)otherMouseUp:(NSEvent *)e {
    buttons &= ~4;
    [self motion:e];
}
- (void)joystick {
    Word value = 0;
    for (auto [code, key] : held)
        switch (code) {
        case 89:
            value |= 5;
            break;
        case 91:
            value |= 1;
            break;
        case 92:
            value |= 9;
            break;
        case 86:
            value |= 4;
            break;
        case 88:
            value |= 8;
            break;
        case 83:
            value |= 6;
            break;
        case 84:
            value |= 2;
            break;
        case 85:
            value |= 10;
            break;
        case 82:
            value |= 16;
            break;
        case 87:
            value |= 32;
            break;
        case 65:
            value |= 64;
            break;
        case 76:
            value |= 128;
            break;
        }
    for (int i=0;i<2;++i) {
        Word combined=pad[i] | (i==secondKeypad ? value : 0);
        if (combined!=published[i]) {
            machine->schedule({Input::Stick,machine->ticks,i,combined,0});
            published[i]=combined;
        }
    }
}
- (void)pollControllers {
    NSArray<GCController *> *devices=GCController.controllers;
    for (NSUInteger i=0; i<2; ++i) {
        GCExtendedGamepad *g=i<devices.count ? devices[i].extendedGamepad : nil;
        auto d=g.dpad;
        auto stick=g.leftThumbstick;
        pad[i]=(d.up.pressed || stick.yAxis.value>0.5f ? 1:0) |
               (d.down.pressed || stick.yAxis.value< -0.5f ? 2:0) |
               (d.left.pressed || stick.xAxis.value< -0.5f ? 4:0) |
               (d.right.pressed || stick.xAxis.value>0.5f ? 8:0) |
               (g.buttonA.pressed ? 16:0) | (g.buttonB.pressed ? 32:0) |
               (g.buttonX.pressed ? 64:0) | (g.buttonY.pressed ? 128:0);
    }
    [self joystick];
}
- (void)keyDown:(NSEvent *)e {
    if (e.isARepeat || held.count(e.keyCode))
        return;
    NSString *s = e.charactersIgnoringModifiers.uppercaseString;
    Word key = s.length ? [s characterAtIndex:0] : 0;
    switch (key) {
    case NSLeftArrowFunctionKey:
        key = 336;
        break;
    case NSRightArrowFunctionKey:
        key = 335;
        break;
    case NSUpArrowFunctionKey:
        key = 338;
        break;
    case NSDownArrowFunctionKey:
        key = 337;
        break;
    case 127:
        key = 8;
        break;
    default:
        if (key >= NSF1FunctionKey && key <= NSF12FunctionKey)
            key = firstFunctionKey + key - NSF1FunctionKey;
    }
    if (key >= 512)
        key = 0;
    held[e.keyCode] = key;
    if (key)
        machine->schedule({Input::Key, machine->ticks, key, 1, 0});
    [self joystick];
}
- (void)keyUp:(NSEvent *)e {
    auto it = held.find(e.keyCode);
    if (it == held.end())
        return;
    Word key = it->second;
    held.erase(it);
    if (key)
        machine->schedule({Input::Key, machine->ticks, key, 0, 0});
    [self joystick];
}
- (void)flagsChanged:(NSEvent *)e {
    machine->key(481, e.modifierFlags & NSEventModifierFlagShift);
    machine->key(480, e.modifierFlags & NSEventModifierFlagControl);
    machine->key(482, e.modifierFlags & NSEventModifierFlagOption);
}
- (void)releaseKeys {
    machine->deliver();
    held.clear();
    pad[0]=pad[1]=0;
    [self joystick];
    buttons = 0;
    machine->mouse(0, 0, 0);
    for (int i = 0; i < 512; i++)
        if (machine->down[i])
            machine->key(i, false);
}
@end

@interface Host : NSObject <NSApplicationDelegate, NSWindowDelegate, NSMenuItemValidation> {
    NSWindow *window;
    DisplayView *screen;
    NSString *path;
    NSMenuItem *mountedDisk;
    NSTimer *timer;
    std::unique_ptr<debug::Session> session;
    std::optional<std::pair<int,Addr>> runTarget;
    std::optional<Addr> browsePC;
    NSPanel *debugWindow;
    NSTextView *debugCode, *debugRegisters, *debugDetail;
    NSTextField *debugStatus, *debugTarget, *debugCondition, *debugMemory, *debugLength;
    NSPopUpButton *debugPage, *debugItems, *debugMode, *debugActor;
    NSButton *debugBoth, *debugWords;
    NSSegmentedControl *debugCore;
    NSPanel *inspector;
    NSTextField *registers;
    bool paused;
    BootOrder bootOrder;
    Setup setup;
    std::filesystem::path setupPath;
    bool defaultsOnly;
    std::ostringstream inputLog;
    NSURL *logURL;
    Word outputMode;
    AVCaptureDevice *inputDevice;
    AVCaptureDevice *cameraDevice[4];
    LinkCamera *cameraCapture[4];
    unsigned cameraEpoch[4];
    SamplerInput *capture;
    dispatch_queue_t captureQueue;
    int inputPort;
    Tick lastInput;
    Word inputMode;
    AVAudioEngine *engine;
    AVAudioPlayerNode *player;
    AVAudioFormat *format;
    NSTimeInterval nextOutputRetry;
    BOOL outputUnavailable;
}
@end
@implementation Host
#include "Smoke.inc"
- (NSMenu *)menu:(NSString *)name {
    NSMenuItem *item = [NSApp.mainMenu addItemWithTitle:name action:nil keyEquivalent:@""];
    item.submenu = [[NSMenu alloc] initWithTitle:name];
    return item.submenu;
}
- (NSMenuItem *)item:(NSMenu *)menu title:(NSString *)name action:(SEL)action key:(NSString *)key {
    NSMenuItem *item = [menu addItemWithTitle:name action:action keyEquivalent:key];
    item.target = self;
    return item;
}
- (BOOL)savePreferences {
    if (setupPath.empty()) return YES; // Smoke and debugger tests never read personal setup.
    if (defaultsOnly) {
        [self warning:@"Started with defaults. Changes are temporary until you reset saved setup or relaunch normally."];
        return NO;
    }
    setup.capture(*screen->machine);
    setup.boot = bootOrder;
    setup.filter = outputMode;
    setup.keypad = screen->secondKeypad;
    try {
        setup.save(setupPath);
        return YES;
    } catch (const std::exception &e) {
        [self warning:[NSString stringWithFormat:@"Setup was not saved. %s",e.what()]];
        return NO;
    }
}
- (void)resetPreferences:(id)sender {
    NSAlert *a = [NSAlert new];
    a.messageText = @"Reset saved FM-16 setup?";
    a.informativeText = @"The next launch will use defaults. Current mounts and image files stay unchanged.";
    [a addButtonWithTitle:@"Reset"];
    [a addButtonWithTitle:@"Cancel"];
    if ([a runModal] != NSAlertFirstButtonReturn) return;
    try {
        Setup::reset(setupPath);
        setup = Setup{};
        defaultsOnly = false;
    } catch (const std::exception &e) {
        [self warning:[NSString stringWithUTF8String:e.what()]];
    }
}
- (NSString *)bootDevice:(NSInteger)index {
    return index ? [NSString stringWithFormat:@"FuryLink %ld HD-256", (long)index] : @"Internal F32";
}
- (void)toggleBoot:(NSMenuItem *)item { bootOrder.toggle(Byte(item.tag)); [self savePreferences]; }
- (void)firstBoot:(NSMenuItem *)item { bootOrder.first(Byte(item.tag)); [self savePreferences]; }
- (void)internalBoot:(id)sender { bootOrder = BootOrder{}; [self savePreferences]; }
- (void)monitorBoot:(id)sender { bootOrder = BootOrder::parse("ready"); [self savePreferences]; }
- (void)menus {
    NSApp.mainMenu = [NSMenu new];
    NSMenu *app = [self menu:@"FM-16"];
    [self item:app title:@"Restart FM-16" action:@selector(restart:) key:@"r"];
    [self item:app title:@"Restart to READY Once" action:@selector(restartReady:) key:@""];
    [self item:app title:@"Shut Down FM-16" action:@selector(shutdown:) key:@"q"];
    NSMenu *disk = [self menu:@"Disk"];
    mountedDisk = [disk addItemWithTitle:@"" action:nil keyEquivalent:@""];
    mountedDisk.enabled = NO;
    [self title];
    [self item:disk title:@"Mount FuryDisk…" action:@selector(mount:) key:@"o"];
    [self item:disk title:@"Mount Empty Disk…" action:@selector(mountEmpty:) key:@""];
    [self item:disk title:@"Make Disk Writable" action:@selector(toggleWriteAccess:) key:@""].tag = 0;
    [self item:disk title:@"Unmount Disk" action:@selector(unmount:) key:@"e"];
    NSMenu *hw = [self menu:@"Hardware"];
    for (int i = 0; i < 4; i++) {
        NSMenuItem *item = [self item:hw
                                title:[NSString stringWithFormat:@"FuryLink %d", i + 1]
                               action:nil
                                  key:@""];
        item.submenu = [[NSMenu alloc] initWithTitle:item.title];
        [self item:item.submenu title:@"Install Loopback" action:@selector(install:) key:@""].tag =
            i;
        [self item:item.submenu title:@"Uninstall Hardware" action:@selector(remove:) key:@""].tag =
            i;
        [self item:item.submenu title:@"Install Mono Sampler…" action:@selector(installSampler:) key:@""].tag = i;
        [self cardMenus:item.submenu port:i];
    }
    NSMenuItem *boot = [self item:hw title:@"Startup Order" action:nil key:@""];
    boot.submenu = [[NSMenu alloc] initWithTitle:boot.title];
    [boot.submenu addItemWithTitle:@"Checked drives run in numbered order" action:nil keyEquivalent:@""];
    for (int i = 0; i <= 4; ++i)
        [self item:boot.submenu title:[self bootDevice:i] action:@selector(toggleBoot:) key:@""].tag=i;
    [boot.submenu addItem:NSMenuItem.separatorItem];
    NSMenuItem *first = [self item:boot.submenu title:@"Try First" action:nil key:@""];
    first.submenu = [[NSMenu alloc] initWithTitle:first.title];
    for (int i = 0; i <= 4; ++i)
        [self item:first.submenu title:[self bootDevice:i] action:@selector(firstBoot:) key:@""].tag=i;
    [self item:boot.submenu title:@"Internal Only" action:@selector(internalBoot:) key:@""];
    [self item:boot.submenu title:@"Always Start at READY" action:@selector(monitorBoot:) key:@""];
    [self item:hw title:@"Keypad Controls Joystick 2" action:@selector(toggleKeypad:) key:@""];
    [self item:hw title:@"Reset Saved Setup…" action:@selector(resetPreferences:) key:@""];
    NSMenu *keyboard = [self menu:@"Keyboard"];
    for (int i = 0; i < 12; ++i)
        [self item:keyboard title:[NSString stringWithFormat:@"F%d", i + 1]
             action:@selector(sendFunctionKey:) key:@""].tag = firstFunctionKey + i;
    NSMenu *debug=[self menu:@"Debug"];
    [self item:debug title:@"Restart and Record Controls…" action:@selector(recordControls:) key:@""];
    [self item:debug title:@"Assembly Debugger" action:@selector(assemblyDebugger:) key:@"d"];
    [self item:debug title:@"Machine Inspector" action:@selector(inspect:) key:@"i"];
    [self item:debug title:@"Pause" action:@selector(pauseMachine:) key:@"p"];
    [self item:debug title:@"Step Core 0" action:@selector(stepCore:) key:@"1"].tag=0;
    [self item:debug title:@"Step Core 1" action:@selector(stepCore:) key:@"2"].tag=1;
    NSMenuItem *output = [self item:hw title:@"Clover Output Filter" action:nil key:@""];
    output.submenu = [[NSMenu alloc] initWithTitle:output.title];
    NSArray *names = @[@"8 kHz (Default)", @"Bypass", @"6 kHz", @"7 kHz", @"9 kHz"];
    for (int i=0;i<5;++i)
        [self item:output.submenu title:names[i] action:@selector(outputFilter:) key:@""].tag=i;
}
- (void)toggleKeypad:(id)sender {
    screen->secondKeypad=!screen->secondKeypad;
    [self savePreferences];
    [screen joystick];
}
#include "Inspector.inc"
#include "Debugger.inc"
- (void)sendFunctionKey:(NSMenuItem *)item {
    Word key = item.tag;
    for (auto &entry : screen->held)
        if (entry.second == key) return; // Don't release a physical key.
    auto &m = *screen->machine;
    // The keyboard FIFO preserves both edges, even on the same tick.
    m.schedule({Input::Key, m.ticks, key, 1, 0});
    m.schedule({Input::Key, m.ticks, key, 0, 0});
}
- (void)outputFilter:(NSMenuItem *)item {
    outputMode=Word(item.tag);
    screen->machine->reg(OUTPUT_MODE)=outputMode;
    [self savePreferences];
}
- (BOOL)validateMenuItem:(NSMenuItem *)item {
    if (item.action == @selector(toggleBoot:)) {
        int rank = bootOrder.priority(Byte(item.tag));
        NSString *name = [self bootDevice:item.tag];
        item.title = rank ? [NSString stringWithFormat:@"%d. %@", rank, name] : name;
        item.state = rank ? NSControlStateValueOn : NSControlStateValueOff;
        return YES;
    }
    if (item.action == @selector(monitorBoot:) || item.action == @selector(internalBoot:)) {
        bool selected = bootOrder.text() == (item.action == @selector(monitorBoot:) ? "ready" : "internal");
        item.state = selected ? NSControlStateValueOn : NSControlStateValueOff;
        return YES;
    }
    if (item.action == @selector(toggleWriteAccess:)) {
        int device = int(item.tag);
        auto &m = *screen->machine;
        if (device < 0 || device > 4) return NO;
        if (device) {
            auto &d = m.drives[device-1];
            item.title = d.writable ? @"Make Image Read-Only" : @"Make Image Writable";
            if (d.file) {
                NSString *name = [NSString stringWithUTF8String:d.path.filename().c_str()];
                item.title = [item.title stringByAppendingFormat:@" • %@", name];
            }
        } else {
            item.title = m.disk.writable ? @"Make Disk Read-Only" : @"Make Disk Writable";
        }
        return !logURL && (device || path) && canChangeWriteAccess(m, device);
    }
    if (item.action==@selector(addCard:))return !screen->machine->attached[item.tag%4];
    if (item.tag>=0 && item.tag<4) {
        auto &c=screen->machine->cards[item.tag];
        auto &drive=screen->machine->drives[item.tag];
        if (item.action==@selector(insertDrive:) || item.action==@selector(blankDrive:))
            return c.id==Machine::FuryDrive && !drive.type && !logURL;
        if (item.action==@selector(rememberDrive:))
            return !defaultsOnly && drive.type==2 && drive.file && !c.active;
        if (item.action==@selector(forgetDrive:)) {
            auto &image=setup.slots[item.tag].image;
            item.title=image ? [NSString stringWithFormat:@"Forget Startup HD • %s (%@)",
                image->path.filename().string().c_str(), image->writable ? @"Writable" : @"Read Only"]
                : @"Forget Startup HD";
            return image.has_value() && !defaultsOnly;
        }
        if (item.action==@selector(ejectDrive:)) return drive.type && !c.active;
        if(item.action==@selector(cardStatus:))return c.id!=0;
        if(item.action==@selector(toggleLine:)){
            item.title=c.id==Machine::Printer?(c.offline?@"Load Paper":@"Remove Paper"):(c.offline?@"Reconnect":@"Disconnect");
            return c.id!=0 && c.id!=Machine::FuryDrive;
        }
        if(item.action==@selector(scanSource:))return c.id==Machine::Scanner && !c.active && !logURL;
        if(item.action==@selector(webcam:))return c.id==Machine::Camera && !logURL;
        if(item.action==@selector(pattern:))return c.id==Machine::Camera || (c.id==Machine::Scanner && !c.active);
        if(item.action==@selector(printJob:))return c.id==Machine::Printer && !c.printed.empty();
    }
    if (item.action==@selector(recordControls:))
        item.title=logURL ? @"Stop and Save Controls" : @"Restart and Record Controls…";
    if (item.action==@selector(toggleKeypad:))
        item.state=screen->secondKeypad ? NSControlStateValueOn : NSControlStateValueOff;
    if (item.action==@selector(pauseMachine:))
        item.title=paused ? @"Resume" : @"Pause";
    if (item.action == @selector(outputFilter:))
        item.state = item.tag==screen->machine->reg(OUTPUT_MODE) ? NSControlStateValueOn : NSControlStateValueOff;
    if (item.action == @selector(unmount:))
        return path != nil;
    if (item.action == @selector(installSampler:))
        return !inputDevice && (!screen->machine->attached[item.tag] ||
                                screen->machine->samplers[item.tag].installed);
    if (item.action == @selector(install:))
        return !screen->machine->attached[item.tag];
    if (item.action == @selector(remove:))
        return screen->machine->attached[item.tag] && !screen->machine->drives[item.tag].type;
    return YES;
}
- (void)warning:(NSString *)message {
    NSAlert *a = [NSAlert new];
    a.messageText = message;
    [a runModal];
}
- (BOOL)flush {
    for (auto &drive:screen->machine->drives)
        if (!drive.flush()) {
            [self warning:@"FuryDrive write failed. Check the backing media and retry."];
            return NO;
        }
    return [self flushInternalDisk];
}
- (BOOL)flushInternalDisk {
    auto &d = screen->machine->disk;
    if (!d.dirty)
        return YES;
    NSData *bytes = [NSData dataWithBytesNoCopy:d.image.data()
                                         length:d.image.size()
                                   freeWhenDone:NO];
    if (![bytes writeToFile:path atomically:YES]) {
        [self warning:@"Could not save the FuryDisk. It remains mounted."];
        return NO;
    }
    d.dirty = false;
    return YES;
}
- (void)toggleWriteAccess:(NSMenuItem *)item {
    if (logURL || (!item.tag && !path) || !canChangeWriteAccess(*screen->machine, int(item.tag))) return;
    auto &m = *screen->machine;
    int device = int(item.tag);
    bool writable = !(device ? m.drives[device-1].writable : m.disk.writable);
    std::filesystem::path internal;
    if (!device) {
        if (!writable && ![self flushInternalDisk]) return;
        internal = path.fileSystemRepresentation;
        if (writable && ![NSFileManager.defaultManager
                isWritableFileAtPath:[NSURL fileURLWithPath:path].URLByDeletingLastPathComponent.path]) {
            [self warning:@"The disk’s folder is read-only. Mount a copy in a writable folder."];
            return;
        }
    }
    if (!setWriteAccess(m, device, writable, internal)) {
        [self warning:@"Access unchanged. Check that the image is still the same file and can be saved."];
        return;
    }
    [self title];
    if (inspector.visible) [self updateInspector];
}
- (void)title {
    mountedDisk.title = path.lastPathComponent ?: @"";
    mountedDisk.toolTip = path;
    mountedDisk.hidden = path == nil;
    window.title =
        path ? [NSString stringWithFormat:@"%@   •   %@%@", appName, path.lastPathComponent,
                                          screen->machine->disk.writable ? @"" : @" (read-only)"]
             : appName;
    if (outputUnavailable)
        window.title = [window.title stringByAppendingString:@"   •   AUDIO OUTPUT UNAVAILABLE"];
    for(int i=0;i<4;i++) if(cameraCapture[i])
        window.title=[window.title stringByAppendingFormat:@"   •   CAMERA %d   %@",i+1,cameraDevice[i].localizedName];
    if (inputDevice)
        window.title = [window.title stringByAppendingFormat:@"   •   %@  %d   %@", capture ? (inputMode == Machine::Sampler::Monitor ? @"LIVE" : @"REC") : @"FuryLink", inputPort+1, inputDevice.localizedName];
}
- (void)insert:(NSString *)fileName writable:(BOOL)writable {
    if (![self flush])
        return;
    for (auto &drive:screen->machine->drives) {
        std::error_code ec;
        if (drive.file && std::filesystem::equivalent(fileName.fileSystemRepresentation,drive.path,ec)) {
            [self warning:@"This image is mounted in a FuryDrive."];
            return;
        }
    }
    NSData *data = [NSData dataWithContentsOfFile:fileName];
    if (data.length != diskBytes) {
        [self warning:@"A FuryDisk image must be exactly 32 MiB."];
        return;
    }
    auto p = (const Byte *)data.bytes;
    screen->machine->mount({p, p + data.length}, writable);
    [self resetDebug:NO];
    path = fileName;
    [self title];
}
#include "Sampler.inc"
#include "FuryLink.inc"
- (BOOL)createEmptyDisk:(NSURL *)url error:(NSError **)error {
    if (![self flush]) return NO;
    std::vector<Byte> image(diskBytes);
    std::copy_n(emptyDiskPrefix, sizeof(emptyDiskPrefix), image.begin());
    NSData *data = [NSData dataWithBytesNoCopy:image.data() length:image.size() freeWhenDone:NO];
    if (![data writeToURL:url options:NSDataWritingWithoutOverwriting error:error]) return NO;
    if (!screen->machine->mount(std::move(image), true)) {
        [self warning:@"The new FuryDisk was saved but could not be mounted."];
        return NO;
    }
    [self resetDebug:NO];
    path = url.path;
    [self title];
    return YES;
}
- (void)mountEmpty:(id)sender {
    NSSavePanel *panel = [NSSavePanel savePanel];
    panel.allowedContentTypes = @[ [UTType typeWithFilenameExtension:@"f32"] ];
    panel.nameFieldStringValue = @"Untitled.f32";
    panel.prompt = @"Create and Mount";
    panel.message = @"Choose a new filename for a formatted 32 MiB FuryDisk. Guest writes will be enabled.";
    if ([panel runModal] != NSModalResponseOK) return;
    NSError *error = nil;
    if (![self createEmptyDisk:panel.URL error:&error] && error)
        [self warning:error.localizedDescription];
}
- (void)mount:(id)sender {
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    panel.allowedContentTypes = @[ [UTType typeWithFilenameExtension:@"f32"] ];
    NSButton *writes = [NSButton checkboxWithTitle:@"Allow guest writes to this image"
                                            target:nil
                                            action:nil];
    writes.state = NSControlStateValueOff;
    panel.accessoryView = writes;
    if ([panel runModal] == NSModalResponseOK)
        [self insert:panel.URL.path writable:writes.state == NSControlStateValueOn];
}
- (void)unmount:(id)sender {
    if (![self flush])
        return;
    screen->machine->eject();
    [self resetDebug:NO];
    path = nil;
    [self title];
}
- (void)install:(NSMenuItem *)item {
    screen->machine->attach(int(item.tag), true);
    [self savePreferences];
}
- (void)remove:(NSMenuItem *)item {
    ++cameraEpoch[item.tag];
    [self stopCamera:int(item.tag)];
    cameraDevice[item.tag]=nil;
    screen->machine->attach(int(item.tag), false);
    [self savePreferences];
    if (inputDevice && item.tag == inputPort) {
        inputDevice = nil;
        [self stopSampler];
        [self title];
    }
}
- (void)shutdown:(id)sender {
    [NSApp terminate:nil];
}
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)app {
    if (![self flush]) return NSTerminateCancel;
    [self saveControls];
    [self stopSampler];
    for(int i=0;i<4;i++)[self stopCamera:i];
    return NSTerminateNow;
}
- (BOOL)windowShouldClose:(NSWindow *)sender {
    return [self flush];
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)app {
    return YES;
}
- (void)windowDidResize:(NSNotification *)n {
    [screen syncPointer];
}
- (void)windowDidMove:(NSNotification *)n {
    [screen syncPointer];
}
- (void)windowDidBecomeKey:(NSNotification *)n {
    [window invalidateCursorRectsForView:screen];
    [screen syncPointer];
}
- (void)windowDidResignKey:(NSNotification *)n {
    [window invalidateCursorRectsForView:screen];
    [screen releaseKeys];
}
- (void)saveControls {
    if (!logURL) return;
    screen->machine->record=nullptr;
    auto data=inputLog.str();
    NSError *error=nil;
    if (![[NSData dataWithBytes:data.data() length:data.size()] writeToURL:logURL
               options:NSDataWritingWithoutOverwriting error:&error])
        [self warning:error.localizedDescription];
    inputLog.str("");
    logURL=nil;
}
- (void)recordControls:(id)sender {
    if (logURL) { [self saveControls]; return; }
    for(auto &c:screen->machine->cards) if(c.live){
        [self warning:@"Select Use Test Pattern before recording controls. External images are private."];
        return;
    }
    NSSavePanel *panel=[NSSavePanel savePanel];
    panel.nameFieldStringValue=@"controls.txt";
    panel.message=@"Choose a new file. Restarts the guest and records keys, mouse, joystick and FuryLink changes. Excludes audio and disk contents.";
    if ([panel runModal]!=NSModalResponseOK) return;
    if ([NSFileManager.defaultManager fileExistsAtPath:panel.URL.path]) {
        [self warning:@"Choose a new recording filename."];
        return;
    }
    if (![self restartWithMonitor:NO]) return;
    logURL=panel.URL;
    auto &m=*screen->machine;
    inputLog << Setup::recordingHeader(m, m.down[481] ? "ready" : bootOrder.text());
    m.record=&inputLog;
    for (int i=0;i<4;++i)
        if (m.cards[i].id) {
            // Replay mounts supplied images before tick zero. A second card
            // insertion would discard that mount and change its generation.
            if (!m.drives[i].type) m.inputEvent("card",i,m.cards[i].id);
            if(m.cards[i].offline)m.inputEvent("line",i,1);
        } else if (m.attached[i]) m.inputEvent(m.samplers[i].installed ? "sampler" : "link",i,1);
    if (m.down[481]) m.inputEvent("key",481,1);
}
- (void)restart:(id)sender { [self restartWithMonitor:NO]; }
- (void)restartReady:(id)sender { [self restartWithMonitor:YES]; }
- (BOOL)restartWithMonitor:(BOOL)monitor {
    if (screen->machine && ![self flush]) return NO;
    [self saveControls];
    paused=false;
    [self stopSampler];
    for(int i=0;i<4;i++){
        ++cameraEpoch[i];
        if(cameraCapture[i])[self stopCamera:i];
        cameraDevice[i]=nil;
    }
    auto fresh = std::make_unique<Machine>();
    fresh->reg(OUTPUT_MODE)=outputMode;
    fresh->load(file(resource(@"furyos.bin").fileSystemRepresentation));
    if (screen->machine) {
        [screen releaseKeys];
        auto &old = *screen->machine;
        fresh->disk.image = std::move(old.disk.image);
        fresh->disk.dirty = old.disk.dirty;
        fresh->disk.writable = old.disk.writable;
        for (int i = 0; i < 4; i++) {
            auto &c=old.cards[i];
            if (old.samplers[i].installed) fresh->installSampler(i);
            else if(!c.id) fresh->attached[i]=old.attached[i];
            else {
                fresh->installCard(i,c.id);
                if (c.id==Machine::FuryDrive) {
                    fresh->drives[i]=std::move(old.drives[i]);
                    fresh->drives[i].sequential=~Addr{};
                    continue;
                }
                fresh->cards[i].printed=std::move(c.printed);
                fresh->cards[i].raster=c.raster;
                if(c.id==Machine::Scanner)fresh->feedPixels(i,std::move(c.pixels));
                fresh->lineState(i,c.offline);
            }
        }
    } else if (!defaultsOnly && !setupPath.empty()) {
        auto errors=setup.restoreDesktop(*fresh);
        if (!errors.empty()) [self warning:[NSString stringWithUTF8String:errors.c_str()]];
    }
    bool shift = NSEvent.modifierFlags & NSEventModifierFlagShift;
    if (monitor || shift || bootOrder.text() != "internal")
        bootOrder.apply(*fresh, monitor || shift);
    if (shift) fresh->key(481, true);
    screen->machine = std::move(fresh);
    [self resetDebug:YES];
    screen->pointerX = screen->pointerY = 0;
    [screen refreshCursor];
    [screen syncPointer];
    [player stop];
    return YES;
}
- (void)frame:(NSTimer *)timer {
    auto &m = *screen->machine;
    if (paused) return;
    if (window.isKeyWindow) [screen pollControllers];
    if (session->active() || debugWindow.visible || runTarget) {
        auto stop = runTarget ? session->advance(debug::Action::Cursor,400000,runTarget->first,runTarget->second)
                              : session->advance(debug::Action::Continue,400000);
        if (stop.reason!="limit") {
            [self pauseMachine:nil];
            [self assemblyDebugger:nil];
            screen.needsDisplay=YES;
            return;
        }
        if (debugWindow.visible && (m.ticks/400000)%6==0) [self refreshDebug:nil];
    } else m.run(400000);
    if (inspector.visible) [self updateInspector];
    [self syncSampler];
    [self syncCameras];
    [screen refreshCursor];
    screen.needsDisplay = YES;
    [self sendAudio];
}
- (void)outputFailed:(NSError *)error {
    [player stop];
    [engine stop];
    if (!outputUnavailable) {
        NSLog(@"Clover output unavailable %@", error);
        outputUnavailable = YES;
        [self title];
    }
    nextOutputRetry = NSProcessInfo.processInfo.systemUptime + 1;
}
- (BOOL)startOutput {
    // macOS can stop the output graph during an input or output device
    // change. Discard old scheduled buffers and restart independently of
    // the guest, so a live recording and its ARAM contents survive.
    if (engine.running) return YES;
    if (NSProcessInfo.processInfo.systemUptime < nextOutputRetry) return NO;
    if (!engine) {
        engine = [AVAudioEngine new];
        player = [AVAudioPlayerNode new];
        format = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:22050 channels:2];
        [engine attachNode:player];
        NSError *error = nil;
#if __MAC_OS_X_VERSION_MAX_ALLOWED >= 270000
        if (@available(macOS 27.0, *)) {
            [engine connect:player to:engine.mainMixerNode format:format error:&error];
        } else
#endif
            [engine connect:player to:engine.mainMixerNode format:format];
        if (error) {
            [self outputFailed:error];
            engine = nil;
            return NO;
        }
    }
    [player stop];
    NSError *startError = nil;
    if (![engine startAndReturnError:&startError]) {
        [self outputFailed:startError];
        engine = nil; // Reconnect to the current default mixer on retry.
        return NO;
    }
    return YES;
}
- (void)sendAudio {
    auto &m = *screen->machine;
    if (![self startOutput]) {
        m.audio.clear();
        return;
    }
    AVAudioFrameCount count = AVAudioFrameCount(m.audio.size() / 2);
    if (!count) return;
    AVAudioPCMBuffer *b = [[AVAudioPCMBuffer alloc] initWithPCMFormat:format frameCapacity:count];
    b.frameLength = count;
    for (unsigned j = 0; j < count; j++)
        for (int c = 0; c < 2; c++) {
            b.floatChannelData[c][j] = float(m.audio.front()) / 32768;
            m.audio.pop_front();
        }
    [player scheduleBuffer:b completionHandler:nil];
    if (!player.isPlaying) {
#if __MAC_OS_X_VERSION_MAX_ALLOWED >= 270000
        if (@available(macOS 27.0, *)) {
            NSError *error = nil;
            if (![player playAndReturnError:&error]) {
                [self outputFailed:error];
                return;
            }
        } else
#endif
            [player play];
    }
    if (outputUnavailable) {
        outputUnavailable = NO;
        [self title];
    }
}
- (void)applicationDidFinishLaunching:(NSNotification *)note {
    NSRect rect = NSMakeRect(0, 0, 960, 600);
    window = [[NSWindow alloc]
        initWithContentRect:rect
                  styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                            NSWindowStyleMaskResizable | NSWindowStyleMaskMiniaturizable
                    backing:NSBackingStoreBuffered
                      defer:NO];
    window.releasedWhenClosed = NO;
    window.contentAspectRatio = NSMakeSize(8, 5);
    window.contentMinSize = NSMakeSize(640, 400);
    screen = [[DisplayView alloc] initWithFrame:rect];
    window.contentView = screen;
    window.delegate = self;
    NSURL *base = [NSFileManager.defaultManager URLsForDirectory:NSApplicationSupportDirectory
                                                      inDomains:NSUserDomainMask].firstObject;
    defaultsOnly = (NSEvent.modifierFlags & NSEventModifierFlagOption) ||
                   [NSProcessInfo.processInfo.arguments containsObject:@"--defaults"];
    try {
        if (!base) throw std::runtime_error("Application Support is unavailable.");
        setupPath = std::filesystem::path(base.fileSystemRepresentation)/appName.fileSystemRepresentation/"setup.txt";
        if (!defaultsOnly) setup = Setup::load(setupPath, {});
        bootOrder = setup.boot;
        outputMode = Word(setup.filter);
        screen->secondKeypad = setup.keypad;
    } catch (const std::exception &e) {
        defaultsOnly = true;
        [self warning:[NSString stringWithFormat:@"Using defaults. %s",e.what()]];
    }
    [self restart:nil];
    [self title];
    [self menus];
    [window center];
    [window makeKeyAndOrderFront:nil];
    [window makeFirstResponder:screen];
    [NSApp activateIgnoringOtherApps:YES];
    [self startOutput];
    timer = [NSTimer scheduledTimerWithTimeInterval:1. / 60
                                             target:self
                                           selector:@selector(frame:)
                                           userInfo:nil
                                            repeats:YES];
}
@end
int main() {
    @autoreleasepool {
        NSApplication *app = NSApplication.sharedApplication;
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        __attribute__((objc_precise_lifetime)) Host *host = [Host new];
        if ([NSProcessInfo.processInfo.arguments containsObject:@"--smoke"])
            return [host smoke];
        app.delegate = host;
        [app run];
        (void)host;
    }
    return 0;
}
