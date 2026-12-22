// Mac adapters only supply pixels and render completed virtual jobs.
#import <CoreVideo/CoreVideo.h>
#import <ImageIO/ImageIO.h>
#import <PDFKit/PDFKit.h>

static Word linkRGB(Byte r, Byte g, Byte b) {
    return (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3);
}

@interface LinkCamera : NSObject <AVCaptureVideoDataOutputSampleBufferDelegate> {
    AVCaptureSession *session;
    dispatch_queue_t queue;
    std::vector<Byte> frame;
    BOOL failed;
}
- (void)start:(AVCaptureDevice *)device;
- (void)stop;
- (BOOL)drain:(std::vector<Byte> &)data;
- (void)receiveVideo:(CMSampleBufferRef)sample;
@end

@implementation LinkCamera
- (void)start:(AVCaptureDevice *)device {
    queue = dispatch_queue_create("com.furiosystems.fm16.camera", DISPATCH_QUEUE_SERIAL);
    dispatch_async(queue, ^{
      NSError *error = nil;
      AVCaptureDeviceInput *input = [AVCaptureDeviceInput deviceInputWithDevice:device
                                                                          error:&error];
      self->session = [AVCaptureSession new];
      AVCaptureVideoDataOutput *output = [AVCaptureVideoDataOutput new];
      output.alwaysDiscardsLateVideoFrames = YES;
      output.videoSettings = @{(id)kCVPixelBufferPixelFormatTypeKey : @(kCVPixelFormatType_32BGRA)};
      [output setSampleBufferDelegate:self queue:self->queue];
      if (input && [self->session canAddInput:input]) {
          [self->session addInput:input];
          if ([self->session canAddOutput:output]) {
              [self->session addOutput:output];
              [self->session startRunning];
              return;
          }
      }
      @synchronized(self) {
          self->failed = YES;
      }
    });
}
- (void)stop {
    dispatch_async(queue, ^{
      [self->session stopRunning];
      self->session = nil;
    });
}
- (BOOL)drain:(std::vector<Byte> &)data {
    @synchronized(self) {
        data.swap(frame);
        return !failed;
    }
}
- (void)captureOutput:(AVCaptureOutput *)output
    didOutputSampleBuffer:(CMSampleBufferRef)sample
           fromConnection:(AVCaptureConnection *)connection {
    [self receiveVideo:sample];
}
- (void)receiveVideo:(CMSampleBufferRef)sample {
    CVPixelBufferRef pixel = CMSampleBufferGetImageBuffer(sample);
    if (!pixel || CVPixelBufferGetPixelFormatType(pixel) != kCVPixelFormatType_32BGRA ||
        CVPixelBufferLockBaseAddress(pixel, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess)
        return;
    size_t w = CVPixelBufferGetWidth(pixel), h = CVPixelBufferGetHeight(pixel);
    size_t pitch = CVPixelBufferGetBytesPerRow(pixel);
    auto *base = static_cast<const Byte *>(CVPixelBufferGetBaseAddress(pixel));
    size_t cropW = std::min(w, h * 8 / 5), cropH = std::min(h, w * 5 / 8);
    std::vector<Byte> rgb(32000);
    if (base && cropW && cropH) {
        for (size_t y = 0; y < 100; y++)
            for (size_t x = 0; x < 160; x++) {
                auto *p = base + ((h - cropH) / 2 + y * cropH / 100) * pitch +
                          ((w - cropW) / 2 + x * cropW / 160) * 4;
                write(&rgb[(y * 160 + x) * 2], linkRGB(p[2], p[1], p[0]));
            }
        @synchronized(self) {
            frame.swap(rgb);
        }
    }
    CVPixelBufferUnlockBaseAddress(pixel, kCVPixelBufferLock_ReadOnly);
}
@end

static std::vector<Byte> scanImage(NSURL *url) {
    auto source = CGImageSourceCreateWithURL((__bridge CFURLRef)url, nullptr);
    if (!source)
        return {};
    NSDictionary *settings = @{
        (id)kCGImageSourceCreateThumbnailFromImageAlways : @YES,
        (id)kCGImageSourceThumbnailMaxPixelSize : @800,
        (id)kCGImageSourceCreateThumbnailWithTransform : @YES
    };
    auto image = CGImageSourceCreateThumbnailAtIndex(source, 0, (__bridge CFDictionaryRef)settings);
    CFRelease(source);
    if (!image)
        return {};
    std::vector<Byte> rgba(640 * 800 * 4), rgb(640 * 800 * 2);
    auto space = CGColorSpaceCreateDeviceRGB();
    auto ctx = CGBitmapContextCreate(rgba.data(), 640, 800, 8, 640 * 4, space,
                                     CGBitmapInfo(kCGImageAlphaPremultipliedLast) |
                                         kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(space);
    if (!ctx) {
        CGImageRelease(image);
        return {};
    }
    CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
    CGContextFillRect(ctx, CGRectMake(0, 0, 640, 800));
    double w = CGImageGetWidth(image), h = CGImageGetHeight(image),
           scale = std::min(640 / w, 800 / h);
    CGContextDrawImage(
        ctx, CGRectMake((640 - w * scale) / 2, (800 - h * scale) / 2, w * scale, h * scale), image);
    CGContextRelease(ctx);
    CGImageRelease(image);
    for (unsigned i = 0; i < 640 * 800; i++)
        write(&rgb[2 * i], linkRGB(rgba[4 * i], rgba[4 * i + 1], rgba[4 * i + 2]));
    return rgb;
}

// Rasterize once so the preview, PDF, PNG and system dialog share pagination.
static PDFDocument *linkDocument(const Machine::Card &card) {
    PDFDocument *doc = [PDFDocument new];
    NSMutableArray<NSString *> *lines = [NSMutableArray array];
    if (!card.raster) {
        std::string line;
        auto endLine = [&] {
            [lines addObject:[NSString stringWithUTF8String:line.c_str()]];
            line.clear();
        };
        bool cr = false;
        for (Byte b : card.printed) {
            if (lines.count > 32 * 60)
                return nil;
            if (b == 10 && cr) {
                cr = false;
                continue;
            }
            cr = b == 13;
            if (cr || b == 10)
                endLine();
            else if (b == 12) {
                if (!line.empty())
                    endLine();
                while (lines.count % 60)
                    endLine();
            } else {
                if (line.size() == 80)
                    endLine();
                if (b == 9)
                    line.append(8 - line.size() % 8, ' ');
                else
                    line += b >= 32 && b <= 126 ? char(b) : '?';
            }
        }
        if (!line.empty())
            endLine();
    }
    NSUInteger pages = MAX(1, (lines.count + 59) / 60);
    if (pages > 32)
        return nil;
    for (NSUInteger page = 0; page < pages; page++) {
        @autoreleasepool {
            NSImage *sheet = [[NSImage alloc] initWithSize:NSMakeSize(640, 800)];
            [sheet lockFocus];
            [NSColor.whiteColor setFill];
            NSRectFill(NSMakeRect(0, 0, 640, 800));
            if (card.raster && card.printed.size() == 64000) {
                [NSColor.blackColor setFill];
                for (unsigned y = 0; y < 800; y++)
                    for (unsigned x = 0; x < 640; x++)
                        if (card.printed[y * 80 + x / 8] & (128 >> (x % 8)))
                            NSRectFill(NSMakeRect(x, 799 - y, 1, 1));
            } else {
                NSDictionary *style = @{
                    NSFontAttributeName : [NSFont monospacedSystemFontOfSize:11
                                                                      weight:NSFontWeightRegular],
                    NSForegroundColorAttributeName : NSColor.blackColor
                };
                for (unsigned row = 0; row < 60 && page * 60 + row < lines.count; row++)
                    [lines[page * 60 + row] drawAtPoint:NSMakePoint(48, 750 - 12 * int(row))
                                         withAttributes:style];
            }
            [sheet unlockFocus];
            [doc insertPage:[[PDFPage alloc] initWithImage:sheet] atIndex:page];
        }
    }
    return doc;
}
